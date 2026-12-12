import importlib.util
import json
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]

def load(name, path):
    spec = importlib.util.spec_from_file_location(name, ROOT / path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

publisher = load("publisher", "tools/publish_checkpoint.py")
verifier = load("verifier", "tools/verify_remote_publication.py")

class PublishScopeTests(unittest.TestCase):
    @staticmethod
    def _run_with_valid_base(responses):
        """Keep the literal-branch validation out of mocked GitHub read sequences."""
        def run(command, **kwargs):
            if command[:2] == ["git", "check-ref-format"]:
                return subprocess.CompletedProcess(command, 0, "", "")
            if callable(responses):
                return responses(command, **kwargs)
            response = next(responses)
            if isinstance(response, BaseException):
                raise response
            return response
        return run
    def test_literal_base_rejects_checkout_expressions_and_self_target(self):
        for base in ("@{-1}", "feature/head"):
            with self.subTest(base=base), self.assertRaises(publisher.Failure):
                publisher.validate_pr_base(Path("/synthetic/repo"), base, "feature/head")

    def test_stacked_base_must_be_an_open_pr_head(self):
        import json
        response = subprocess.CompletedProcess([], 0, json.dumps([{"headRefName": "codex/cycle12",
                                                                      "isCrossRepository": False}]), "")
        with patch.object(publisher.subprocess, "run", return_value=response) as run:
            publisher.validate_pr_base(Path("/synthetic/repo"), "codex/cycle12", "codex/stage-a")
        self.assertIn("--head", run.call_args.args[0])
        closed = subprocess.CompletedProcess([], 0, "[]", "")
        with patch.object(publisher.subprocess, "run", return_value=closed):
            with self.assertRaisesRegex(publisher.Failure, "not the head of an open pull request"):
                publisher.validate_pr_base(Path("/synthetic/repo"), "codex/cycle12", "codex/stage-a")
        fork = subprocess.CompletedProcess([], 0,
            json.dumps([{"headRefName": "codex/cycle12", "isCrossRepository": True}]), "")
        with patch.object(publisher.subprocess, "run", return_value=fork):
            with self.assertRaisesRegex(publisher.Failure, "not the head of an open pull request"):
                publisher.validate_pr_base(Path("/synthetic/repo"), "codex/cycle12", "codex/stage-a")

    def test_stacked_base_lookup_timeout_fails_closed(self):
        with patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(
                lambda *args, **kwargs: (_ for _ in ()).throw(subprocess.TimeoutExpired(["gh"], 15)))):
            with self.assertRaisesRegex(publisher.Failure, "timed out.*refusing publication"):
                publisher.validate_pr_base(Path("/synthetic/repo"), "codex/cycle12", "codex/stage-a")

    def test_existing_pr_lookup_fails_closed_instead_of_creating_duplicate(self):
        failed = subprocess.CompletedProcess([], 1, "", "authentication unavailable")
        with patch.object(publisher.subprocess, "run", return_value=failed):
            with self.assertRaisesRegex(publisher.Failure, "could not inspect existing open PRs"):
                publisher.find_open_pr("feature/synthetic")
        multiple = subprocess.CompletedProcess([], 0, json.dumps([
            {"number": 1, "url": "https://github.com/bmreyes25/ClarityLink/pull/1", "isCrossRepository": False},
            {"number": 2, "url": "https://github.com/bmreyes25/ClarityLink/pull/2", "isCrossRepository": False}]), "")
        with patch.object(publisher.subprocess, "run", return_value=multiple):
            with self.assertRaisesRegex(publisher.Failure, "multiple open PRs"):
                publisher.find_open_pr("feature/synthetic")

    def test_existing_pr_lookup_timeout_fails_closed(self):
        with patch.object(publisher.subprocess, "run", side_effect=subprocess.TimeoutExpired(["gh"], 15)):
            with self.assertRaisesRegex(publisher.Failure, "timed out.*refusing publication"):
                publisher.find_open_pr("feature/synthetic")

    def test_canonical_pr_url_produces_integer_for_remote_verifier(self):
        self.assertEqual(publisher.canonical_pr_number(
            "https://github.com/bmreyes25/ClarityLink/pull/140"), 140)
        for url in ("", "https://example.com/pull/140",
                    "https://github.com/bmreyes25/ClarityLink/pull/0"):
            with self.subTest(url=url), self.assertRaises(publisher.Failure):
                publisher.canonical_pr_number(url)

    def test_detached_head_branch_preserves_uncommitted_work(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.name", "Synthetic Test"], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.email", "test@example.invalid"], check=True)
            (root / "note.md").write_text("base\n")
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            subprocess.run(["git", "-C", str(root), "commit", "-qm", "base"], check=True)
            subprocess.run(["git", "-C", str(root), "checkout", "--detach", "-q"], check=True)
            (root / "note.md").write_text("preserved work\n")
            sha = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
            self.assertEqual(publisher.ensure_branch(root, "feature/resume-synthetic"), "feature/resume-synthetic")
            self.assertEqual(subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip(), sha)
            self.assertEqual((root / "note.md").read_text(), "preserved work\n")

    def test_unrelated_pre_staged_file_blocks_publication(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "scope.md").write_text("scoped\n")
            (root / "unrelated.md").write_text("unrelated\n")
            subprocess.run(["git", "-C", str(root), "add", "unrelated.md"], check=True)
            with self.assertRaises(publisher.Failure):
                publisher.reject_staged_outside_scope(root, ["scope.md"])

    def test_explicit_tracked_deletion_is_allowed(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.name", "Synthetic Test"], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.email", "test@example.invalid"], check=True)
            (root / "note.md").write_text("base\n")
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            subprocess.run(["git", "-C", str(root), "commit", "-qm", "base"], check=True)
            (root / "note.md").unlink()
            self.assertEqual(publisher.safe_scope(root, ["note.md"]), ["note.md"])
            subprocess.run(["git", "-C", str(root), "add", "--", "note.md"], check=True)
            publisher.scan_staged(root)

    def test_detached_main_branch_is_rejected_without_moving_head(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.name", "Synthetic Test"], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.email", "test@example.invalid"], check=True)
            (root / "note.md").write_text("base\n")
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            subprocess.run(["git", "-C", str(root), "commit", "-qm", "base"], check=True)
            subprocess.run(["git", "-C", str(root), "checkout", "--detach", "-q"], check=True)
            sha = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
            with self.assertRaises(publisher.Failure):
                publisher.ensure_branch(root, "main")
            self.assertEqual(subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip(), sha)

    def test_unpublished_history_on_existing_branch_is_rejected(self):
        root = Path("/synthetic/repo")
        with patch.object(publisher, "git", side_effect=["", "def456"]), \
             patch.object(publisher, "live_remote_branch_sha", return_value="abc123"):
            with self.assertRaisesRegex(publisher.Failure, "unpublished commits"):
                publisher.ensure_no_unpublished_history(root, "feature/synthetic")

    def test_new_branch_must_start_at_fetched_origin_main(self):
        root = Path("/synthetic/repo")
        with patch.object(publisher, "git", side_effect=["", "def456", "abc123"]), \
             patch.object(publisher, "live_remote_branch_sha", return_value=""):
            with self.assertRaisesRegex(publisher.Failure, "origin/main"):
                publisher.ensure_no_unpublished_history(root, "feature/synthetic")

    def test_new_branch_at_origin_main_has_no_unpublished_history(self):
        root = Path("/synthetic/repo")
        with patch.object(publisher, "git", side_effect=["", "abc123", "abc123"]), \
             patch.object(publisher, "live_remote_branch_sha", return_value=""):
            publisher.ensure_no_unpublished_history(root, "feature/synthetic")

    def test_new_stacked_branch_must_start_at_exact_fetched_pr_base(self):
        root = Path("/synthetic/repo")
        with patch.object(publisher, "git", side_effect=["", "abc123", "abc123"]) as git, \
             patch.object(publisher, "live_remote_branch_sha", return_value=""):
            publisher.ensure_no_unpublished_history(root, "feature/stage-a", "codex/cycle12")
        self.assertEqual(git.call_args_list[0].args[1:], ("fetch", "--quiet", "origin", "codex/cycle12"))
        self.assertEqual(git.call_args_list[2].args[1:], ("rev-parse", "refs/remotes/origin/codex/cycle12"))

    def test_new_stacked_branch_rejects_wrong_start_sha(self):
        root = Path("/synthetic/repo")
        with patch.object(publisher, "git", side_effect=["", "def456", "abc123"]), \
             patch.object(publisher, "live_remote_branch_sha", return_value=""):
            with self.assertRaisesRegex(publisher.Failure, "origin/codex/cycle12"):
                publisher.ensure_no_unpublished_history(root, "feature/stage-a", "codex/cycle12")

    def test_stacked_pr_checkpoint_must_target_the_explicit_base(self):
        import json
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/stage-a", "headRefOid": "abc123",
                   "baseRefName": "codex/cycle12", "state": "OPEN", "isCrossRepository": False}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(publisher.subprocess, "run", return_value=response):
            self.assertEqual(publisher.verify_pr_checkpoint(
                ["gh", "pr", "view", "7"], "feature/stage-a", "abc123",
                label="stacked PR", base="codex/cycle12"), payload)

    def test_pr_checkpoint_rejects_fork_head_even_when_branch_and_sha_match(self):
        import json
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/stage-a", "headRefOid": "abc123",
                   "baseRefName": "main", "state": "OPEN", "isCrossRepository": True}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        run = self._run_with_valid_base(lambda *args, **kwargs: response)
        with patch.object(publisher.subprocess, "run", side_effect=run):
            with self.assertRaisesRegex(publisher.Failure, "must be open and target main"):
                publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/stage-a",
                                                "abc123", label="test PR")

    def test_pr_checkpoint_rejects_a_moved_integration_base(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/stage-a", "headRefOid": "abc123",
                   "baseRefName": "main", "baseRefOid": "d" * 40,
                   "state": "OPEN", "isCrossRepository": False}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        run = self._run_with_valid_base(lambda *args, **kwargs: response)
        with patch.object(publisher.subprocess, "run", side_effect=run):
            with self.assertRaisesRegex(publisher.Failure, "integration base moved"):
                publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/stage-a",
                                                "abc123", label="test PR", expected_base_sha="b" * 40)

    def test_live_remote_lookup_failure_fails_closed(self):
        root = Path("/synthetic/repo")
        failed = subprocess.CompletedProcess([], 128, "", "fatal: Authentication failed")
        with patch.object(publisher.subprocess, "run", return_value=failed):
            with self.assertRaisesRegex(publisher.Failure, "refusing publication"):
                publisher.live_remote_branch_sha(root, "feature/synthetic")

    def test_publish_runs_history_preflight_before_any_publication(self):
        root = Path("/synthetic/repo")
        args = publisher.argparse.Namespace(
            repo=root, task="synthetic", branch="feature/synthetic", file=["note.md"],
            message="docs: smoke", verification="VERIFIED", verify_command="true",
            wip_notes=None, pr=None, public_safe_reviewed=True, maintenance_owner=False, base="main",
        )
        with patch.object(publisher, "git", side_effect=[str(root), publisher.REMOTE]), \
             patch.object(publisher, "ensure_branch", return_value="feature/synthetic"), \
             patch.object(publisher, "ensure_no_unpublished_history", side_effect=publisher.Failure("unsafe history")) as preflight:
            with self.assertRaisesRegex(publisher.Failure, "unsafe history"):
                publisher.publish(args)
            preflight.assert_called_once_with(root.resolve(), "feature/synthetic", "main")

    def test_publish_refuses_a_moved_base_before_staging(self):
        root = Path("/synthetic/repo")
        args = publisher.argparse.Namespace(
            repo=root, task="synthetic", branch="feature/synthetic", file=["note.md"],
            message="docs: smoke", verification="VERIFIED", verify_command="true",
            wip_notes=None, pr=7, public_safe_reviewed=True, maintenance_owner=False,
            base="main", expected_base_sha="b" * 40,
        )
        with patch.object(publisher, "git", side_effect=[str(root), publisher.REMOTE, "d" * 40]), \
             patch.object(publisher, "ensure_branch", return_value="feature/synthetic"), \
             patch.object(publisher, "ensure_no_unpublished_history") as preflight, \
             patch.object(publisher, "safe_scope", return_value=["note.md"]), \
             patch.object(publisher, "active_task_reservation", return_value=None):
            with self.assertRaisesRegex(publisher.Failure, "integration base moved"):
                publisher.publish(args)
            preflight.assert_called_once_with(root.resolve(), "feature/synthetic", "main")

    def test_active_reservation_supplies_checkpoint_and_scope_identity(self):
        state = {"result": "TASK_STATUS", "task_id": "synthetic", "branch": "feature/synthetic",
                 "base": "codex/base", "base_sha": "b" * 40,
                 "starting_sha": "c" * 40, "scope": ["note.md"], "outside_scope": []}
        response = subprocess.CompletedProcess([], 1, json.dumps(state), "")
        with patch.object(publisher.subprocess, "run", return_value=response):
            self.assertEqual(publisher.active_task_reservation(Path("/synthetic/repo")), state)

    def test_published_descendant_is_allowed_when_commits_stay_in_reserved_scope(self):
        root = Path("/synthetic/repo")
        reservation = {"starting_sha": "a" * 40}
        ancestor = subprocess.CompletedProcess([], 0, "", "")
        with patch.object(publisher, "git", side_effect=["b" * 40, "commit-a\ncommit-b\n",
                                                            "tools/a.py\n", "tools/a.py\n"]), \
             patch.object(publisher.subprocess, "run", return_value=ancestor):
            publisher.verify_task_start_checkpoint(root, reservation, ["tools/a.py"])

    def test_published_descendant_rejects_commits_outside_reserved_scope(self):
        root = Path("/synthetic/repo")
        reservation = {"starting_sha": "a" * 40}
        ancestor = subprocess.CompletedProcess([], 0, "", "")
        with patch.object(publisher, "git", side_effect=["b" * 40, "commit-a\n", "other.py\n"]), \
             patch.object(publisher.subprocess, "run", return_value=ancestor):
            with self.assertRaisesRegex(publisher.Failure, "outside the reserved scope"):
                publisher.verify_task_start_checkpoint(root, reservation, ["tools/a.py"])

    def test_published_descendant_rejects_out_of_scope_change_later_reverted(self):
        root = Path("/synthetic/repo")
        reservation = {"starting_sha": "a" * 40}
        ancestor = subprocess.CompletedProcess([], 0, "", "")
        with patch.object(publisher, "git", side_effect=["b" * 40, "commit-a\ncommit-b\n",
                                                            "other.py\n", "other.py\n"]), \
             patch.object(publisher.subprocess, "run", return_value=ancestor):
            with self.assertRaisesRegex(publisher.Failure, "outside the reserved scope"):
                publisher.verify_task_start_checkpoint(root, reservation, ["tools/a.py"])

    def test_pr_checkpoint_retries_stale_head_after_push(self):
        import json
        expected = {"headRefName": "feature/synthetic", "headRefOid": "abc123",
                    "baseRefName": "main", "state": "OPEN", "isCrossRepository": False,
                    "url": "https://github.com/bmreyes25/ClarityLink/pull/7"}
        stale = {**expected, "headRefOid": "previous-sha"}
        responses = [
            subprocess.CompletedProcess([], 0, json.dumps(stale), ""),
            subprocess.CompletedProcess([], 0, json.dumps(expected), ""),
        ]
        with patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(iter(responses))), \
             patch.object(publisher.time, "sleep") as sleep:
            actual = publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/synthetic", "abc123", label="test PR")
        self.assertEqual(actual, expected)
        sleep.assert_called_once_with(1)

    def test_pr_checkpoint_stops_after_bounded_stale_head_reads(self):
        import json
        stale = {"headRefName": "feature/synthetic", "headRefOid": "previous-sha",
                 "baseRefName": "main", "state": "OPEN", "isCrossRepository": False,
                 "url": "https://github.com/bmreyes25/ClarityLink/pull/7"}
        response = subprocess.CompletedProcess([], 0, json.dumps(stale), "")
        with patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(lambda *a, **k: response)) as run, \
             patch.object(publisher.time, "sleep") as sleep:
            with self.assertRaisesRegex(publisher.Failure, "after 5 reads"):
                publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/synthetic", "abc123", label="test PR")
        self.assertEqual(run.call_count, 6)
        self.assertEqual(sleep.call_count, 4)

    def test_pr_checkpoint_retries_cli_timeout(self):
        import json
        expected = {"headRefName": "feature/synthetic", "headRefOid": "abc123",
                    "baseRefName": "main", "state": "OPEN", "isCrossRepository": False,
                    "url": "https://github.com/bmreyes25/ClarityLink/pull/7"}
        response = subprocess.CompletedProcess([], 0, json.dumps(expected), "")
        timeout = subprocess.TimeoutExpired(["gh", "pr", "view", "7"], 10)
        with patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(iter([timeout, response]))) as run, \
             patch.object(publisher.time, "sleep") as sleep:
            actual = publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/synthetic", "abc123", label="test PR")
        self.assertEqual(actual, expected)
        self.assertEqual(run.call_args_list[1].kwargs["timeout"], 10)
        sleep.assert_called_once_with(1)

    def test_pr_checkpoint_retries_malformed_and_non_object_responses(self):
        import json
        expected = {"headRefName": "feature/synthetic", "headRefOid": "abc123",
                    "baseRefName": "main", "state": "OPEN", "isCrossRepository": False,
                    "url": "https://github.com/bmreyes25/ClarityLink/pull/7"}
        responses = [
            subprocess.CompletedProcess([], 0, "", ""),
            subprocess.CompletedProcess([], 0, "[]", ""),
            subprocess.CompletedProcess([], 0, json.dumps(expected), ""),
        ]
        with patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(iter(responses))), \
             patch.object(publisher.time, "sleep") as sleep:
            actual = publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/synthetic", "abc123", label="test PR")
        self.assertEqual(actual, expected)
        self.assertEqual(sleep.call_count, 2)

    def test_pr_checkpoint_rejects_missing_or_null_url_after_bounded_reads(self):
        import json
        valid = {"headRefName": "feature/synthetic", "headRefOid": "abc123",
                 "baseRefName": "main", "state": "OPEN", "isCrossRepository": False,
                 "url": "https://github.com/bmreyes25/ClarityLink/pull/7"}
        malformed = [
            {key: value for key, value in valid.items() if key != "url"},
            {**valid, "url": None},
            {**valid, "url": "https://example.invalid/pull/7"},
        ]
        for payload in malformed:
            response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
            with self.subTest(payload=payload), \
                 patch.object(publisher.subprocess, "run", side_effect=self._run_with_valid_base(lambda *a, **k: response)) as run, \
                 patch.object(publisher.time, "sleep") as sleep:
                with self.assertRaisesRegex(publisher.Failure, "after 5 reads"):
                    publisher.verify_pr_checkpoint(["gh", "pr", "view", "7"], "feature/synthetic", "abc123", label="test PR")
            self.assertEqual(run.call_count, 6)
            self.assertEqual(sleep.call_count, 4)

    def test_empty_scope_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(publisher.Failure):
                publisher.safe_scope(Path(d), [])

    def test_pathspec_patterns_are_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "note.md").write_text("text")
            for value in ("*.md", ":(glob)**"):
                with self.assertRaises(publisher.Failure):
                    publisher.safe_scope(root, [value])

    def test_parent_traversal_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(publisher.Failure):
                publisher.safe_scope(Path(d), ["../secret.md"])

    def test_directories_and_binary_artifacts_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "sub").mkdir()
            (root / "build.apk").write_bytes(b"synthetic")
            (root / "evidence").mkdir()
            (root / "evidence" / "note.md").write_text("restricted evidence")
            (root / "research" / "vehicle").mkdir(parents=True)
            (root / "research" / "vehicle" / "note.md").write_text("restricted vehicle research")
            (root / "research" / "honda").mkdir(parents=True)
            (root / "research" / "honda" / "note.md").write_text("restricted Honda research")
            with self.assertRaises(publisher.Failure):
                publisher.safe_scope(root, ["sub"])
            with self.assertRaises(publisher.Failure):
                publisher.safe_scope(root, ["build.apk"])
            with self.assertRaises(publisher.UnsafeContent):
                publisher.safe_scope(root, ["evidence/note.md"])
            for value in ("research/vehicle/note.md", "research/honda/note.md"):
                with self.assertRaises(publisher.UnsafeContent):
                    publisher.safe_scope(root, [value])

    def test_tracked_file_ignored_by_rule_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.name", "Synthetic Test"], check=True)
            subprocess.run(["git", "-C", str(root), "config", "user.email", "test@example.invalid"], check=True)
            (root / ".gitignore").write_text("ignored.md\n")
            (root / "ignored.md").write_text("tracked but ignored by policy")
            subprocess.run(["git", "-C", str(root), "add", "-f", ".gitignore", "ignored.md"], check=True)
            subprocess.run(["git", "-C", str(root), "commit", "-qm", "fixture"], check=True)
            with self.assertRaises(publisher.UnsafeContent):
                publisher.safe_scope(root, ["ignored.md"])

    def test_explicit_text_file_accepted(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "note.md").write_text("synthetic public note\n")
            self.assertEqual(publisher.safe_scope(root, ["note.md"]), ["note.md"])

    def test_staged_binary_content_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "synthetic.md").write_bytes(b"text\x00binary")
            subprocess.run(["git", "-C", str(root), "add", "synthetic.md"], check=True)
            with self.assertRaises(publisher.UnsafeContent):
                publisher.scan_staged(root)

    def test_staged_token_pattern_is_rejected(self):
        # Exercise the scanner against a temporary index, never repository credentials.
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "note.md").write_text("synthetic token=ghp_" + "A" * 30 + "\n")
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            with self.assertRaises(publisher.Failure):
                publisher.scan_staged(root)

    def test_staged_token_after_two_megabytes_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "note.md").write_text("x" * 2_000_100 + "token=ghp_" + "A" * 30)
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            with self.assertRaises(publisher.Failure):
                publisher.scan_staged(root)

    def test_binary_marker_after_first_eight_kilobytes_is_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            (root / "note.md").write_bytes(b"x" * 9000 + b"\0")
            subprocess.run(["git", "-C", str(root), "add", "note.md"], check=True)
            with self.assertRaises(publisher.UnsafeContent):
                publisher.scan_staged(root)

class VerifyResultTests(unittest.TestCase):
    def setUp(self):
        self.root = Path("/synthetic/repo")
        self.remote_code = 0
        self.remote_out = "abc123\trefs/heads/feature/synthetic\n"
        self.remote_err = ""
        self.status_output = ""
        self.upstream_output = "origin/feature/synthetic"
        self.ancestor_result = 0
        self.merged_ancestor_result = 0
        self.expected_base_ancestor_result = 0
        self.fetched_base_sha = "b" * 40

    def git_result(self, root, *args, **kwargs):
        values = {
            ("rev-parse", "--show-toplevel"): (0, str(self.root)),
            ("rev-parse", "--git-dir"): (0, ".git"),
            ("remote", "get-url", "origin"): (0, "https://github.com/bmreyes25/ClarityLink.git"),
            ("branch", "--show-current"): (0, "feature/synthetic"),
            ("rev-parse", "HEAD"): (0, "abc123"),
            ("rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}"): (0, self.upstream_output),
            ("status", "--porcelain"): (0, self.status_output),
        }
        if args and args[0] == "ls-remote":
            return subprocess.CompletedProcess(args, self.remote_code, self.remote_out, self.remote_err)
        if args and args[0] == "merge-base":
            return subprocess.CompletedProcess(args, self.ancestor_result, "", "not ancestor")
        if args and args[0] == "rev-list":
            return subprocess.CompletedProcess(args, 0, "2", "")
        code, out = values.get(tuple(args), (0, ""))
        return subprocess.CompletedProcess(args, code, out + ("\n" if out else ""), "")

    def test_remote_sha_match_is_required(self):
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "REMOTE_VERIFIED")

    def test_missing_remote_branch_is_not_verified(self):
        self.remote_out = ""
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "NO_REMOTE_BRANCH")

    def test_network_failure_is_not_verified(self):
        self.remote_code, self.remote_err = 128, "fatal: unable to access: network unreachable"
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "NO_REMOTE_BRANCH")

    def test_authentication_failure_is_distinguished(self):
        self.remote_code, self.remote_err = 128, "fatal: Authentication failed"
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "AUTHENTICATION_FAILURE")

    def test_remote_moved_concurrently_is_a_sha_mismatch(self):
        self.remote_out = "def456\trefs/heads/feature/synthetic\n"
        self.ancestor_result = 1
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "REMOTE_SHA_MISMATCH")

    def test_local_changes_remain_pending_even_with_matching_remote(self):
        self.status_output = " M notes.md"
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "LOCAL_CHANGES_PENDING")

    def test_missing_upstream_is_not_a_verified_checkpoint(self):
        self.upstream_output = ""
        with patch.object(verifier, "git", side_effect=self.git_result):
            self.assertEqual(verifier.run(self.root)["result"], "NO_REMOTE_BRANCH")

    def test_pr_must_be_open_on_main_and_match_remote_sha(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7", "headRefName": "feature/synthetic",
                   "headRefOid": "abc123", "baseRefName": "main", "state": "OPEN",
                   "isCrossRepository": False}
        for mutation in ({}, {"headRefOid": "def456"}, {"baseRefName": "release"},
                         {"state": "CLOSED"}, {"isCrossRepository": True}):
            data = {**payload, **mutation}
            result = subprocess.CompletedProcess([], 0, __import__("json").dumps(data), "")
            with patch.object(verifier, "git", side_effect=self.git_result), \
                 patch.object(verifier.subprocess, "run", return_value=result):
                actual = verifier.run(self.root, pr=7)
            if data == payload:
                self.assertEqual(actual["result"], "REMOTE_VERIFIED")
            else:
                self.assertEqual(actual["result"], "REMOTE_SHA_MISMATCH")

    def test_pr_can_be_verified_against_an_explicit_stacked_base(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "codex/cycle12", "state": "OPEN", "isCrossRepository": False}
        response = subprocess.CompletedProcess([], 0, __import__("json").dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            result = verifier.run(self.root, branch="feature/synthetic", pr=7, base="codex/cycle12")
        self.assertEqual(result["result"], "REMOTE_VERIFIED")

    def test_pr_verification_rejects_a_moved_expected_base_sha(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "baseRefOid": "d" * 40,
                   "state": "OPEN", "isCrossRepository": False}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            result = verifier.run(self.root, pr=7, expected_base_sha="b" * 40)
        self.assertEqual(result["result"], "REMOTE_SHA_MISMATCH")
        self.assertIn("base SHA", result["reason"])

    def test_pr_verifier_requests_the_base_ref_oid(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "baseRefOid": "b" * 40,
                   "state": "OPEN", "isCrossRepository": False}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.git_result), \
             patch.object(verifier.subprocess, "run", return_value=response) as run:
            result = verifier.run(self.root, pr=7, expected_base_sha="b" * 40)
        self.assertEqual(result["result"], "REMOTE_VERIFIED")
        args = run.call_args.args[0]
        self.assertIn("baseRefOid", args[args.index("--json") + 1])

    def merged_git_result(self, root, *args, **kwargs):
        if args and args[0] == "ls-remote" and args[-1] == "refs/heads/main":
            return subprocess.CompletedProcess(args, 0, "b" * 40 + "\trefs/heads/main\n", "")
        if args[:1] == ("fetch",):
            return subprocess.CompletedProcess(args, 0, "", "")
        if args == ("rev-parse", "refs/remotes/origin/main"):
            return subprocess.CompletedProcess(args, 0, self.fetched_base_sha + "\n", "")
        if (args[:3] == ("merge-base", "--is-ancestor", getattr(self, "expected_base_sha", None))
                and self.expected_base_sha):
            return subprocess.CompletedProcess(args, self.expected_base_ancestor_result, "", "not ancestor")
        if args and args[0] == "merge-base":
            return subprocess.CompletedProcess(args, self.merged_ancestor_result, "", "not ancestor")
        return self.git_result(root, *args, **kwargs)

    def test_merged_pr_is_verified_when_merge_commit_is_in_live_base(self):
        merge_sha = "c" * 40
        expected_base_sha = "d" * 40
        self.expected_base_sha = expected_base_sha
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "baseRefOid": "e" * 40,
                   "state": "MERGED", "isCrossRepository": False,
                   "mergedAt": "2026-12-06T20:00:00Z", "mergeCommit": {"oid": merge_sha}}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.merged_git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            actual = verifier.run(self.root, pr=7, expected_base_sha=expected_base_sha)
        self.assertEqual(actual["result"], "REMOTE_VERIFIED")
        self.assertEqual(actual["merge_commit_sha"], merge_sha)
        self.assertEqual(actual["merged_base_sha"], "b" * 40)

    def test_merged_pr_is_rejected_when_recorded_base_is_not_in_merge_ancestry(self):
        merge_sha = "c" * 40
        expected_base_sha = "d" * 40
        self.expected_base_sha = expected_base_sha
        self.expected_base_ancestor_result = 1
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "baseRefOid": "e" * 40,
                   "state": "MERGED", "isCrossRepository": False,
                   "mergeCommit": {"oid": merge_sha}}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.merged_git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            actual = verifier.run(self.root, pr=7, expected_base_sha=expected_base_sha)
        self.assertEqual(actual["result"], "REMOTE_SHA_MISMATCH")
        self.assertIn("recorded integration base", actual["reason"])

    def test_merged_pr_is_rejected_when_merge_commit_is_absent_from_live_base(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "state": "MERGED", "isCrossRepository": False,
                   "mergedAt": "2026-12-06T20:00:00Z", "mergeCommit": {"oid": "c" * 40}}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        self.merged_ancestor_result = 1
        with patch.object(verifier, "git", side_effect=self.merged_git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            actual = verifier.run(self.root, pr=7)
        self.assertEqual(actual["result"], "REMOTE_SHA_MISMATCH")
        self.assertIn("not contained", actual["reason"])

    def test_merged_pr_requires_a_valid_merge_commit(self):
        payload = {"url": "https://github.com/bmreyes25/ClarityLink/pull/7",
                   "headRefName": "feature/synthetic", "headRefOid": "abc123",
                   "baseRefName": "main", "state": "MERGED", "isCrossRepository": False,
                   "mergedAt": "2026-12-06T20:00:00Z", "mergeCommit": {"oid": "bad"}}
        response = subprocess.CompletedProcess([], 0, json.dumps(payload), "")
        with patch.object(verifier, "git", side_effect=self.merged_git_result), \
             patch.object(verifier.subprocess, "run", return_value=response):
            actual = verifier.run(self.root, pr=7)
        self.assertEqual(actual["result"], "REMOTE_SHA_MISMATCH")
        self.assertIn("valid merge commit SHA", actual["reason"])

    def test_unpushed_commit_is_detected_even_with_stale_tracking_metadata(self):
        self.remote_out = "def456\trefs/heads/feature/synthetic\n"
        self.ancestor_result = 0
        with patch.object(verifier, "git", side_effect=self.git_result):
            result = verifier.run(self.root)
            self.assertEqual(result["result"], "UNPUSHED_COMMITS")
            self.assertEqual(result["unpushed_commit_count"], 2)

if __name__ == "__main__":
    unittest.main()
