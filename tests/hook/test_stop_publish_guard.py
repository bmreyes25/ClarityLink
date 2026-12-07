import importlib.util
import subprocess
from pathlib import Path
from unittest.mock import patch


MODULE_PATH = Path(__file__).resolve().parents[2] / ".codex" / "hooks" / "stop_publish_guard.py"
SPEC = importlib.util.spec_from_file_location("stop_publish_guard", MODULE_PATH)
guard = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(guard)


def audit_with(overrides=None, observed_timeouts=None):
    overrides = overrides or {}
    head = "a" * 40

    def fake_run(command, **kwargs):
        args = tuple(command[3:])
        if observed_timeouts is not None:
            observed_timeouts[args] = kwargs.get("timeout")
        values = {
            ("remote", "get-url", "origin"): (0, "https://github.com/bmreyes25/ClarityLink.git", ""),
            ("branch", "--show-current"): (0, "main", ""),
            ("rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}"): (0, "origin/main", ""),
            ("rev-parse", "HEAD"): (0, head, ""),
            ("status", "--porcelain", "--untracked-files=all"): (0, "", ""),
            ("ls-remote", "--heads", "origin", "refs/heads/main"): (0, f"{head}\trefs/heads/main\n", ""),
        }
        returncode, stdout, stderr = overrides.get(args, values.get(args, (1, "", f"unexpected git command: {args}")))
        return subprocess.CompletedProcess(command, returncode, stdout, stderr)

    with patch.object(guard.subprocess, "run", side_effect=fake_run):
        return guard.verify_main_publication("/usb/ClarityLink")



def test_stop_hook_selects_the_workspace_from_the_codex_event():
    calls = []
    responses = []

    def fake_git_output(root, *args, timeout=1):
        calls.append((root, args))
        if args == ("rev-parse", "--show-toplevel"):
            return root, None
        if args == ("branch", "--show-current"):
            return "codex/task", None
        raise AssertionError(args)

    task_postflight = subprocess.CompletedProcess(
        ["task_worktree_guard.py"], 0, '{"result":"NO_ACTIVE_TASK","status":[]}', "")
    with patch.object(guard, "git_output", side_effect=fake_git_output), \
         patch.object(guard.subprocess, "run", return_value=task_postflight), \
         patch.object(guard, "verify_feature_publication",
                      return_value={"result": "REMOTE_VERIFIED"}), \
         patch.object(guard, "respond", side_effect=responses.append), \
         patch.object(guard.os, "getcwd", return_value="/wrong/checkout"):
        guard.main({"cwd": "/usb/worktrees/current-task"})

    assert calls[0] == ("/usb/worktrees/current-task", ("rev-parse", "--show-toplevel"))
    assert responses == [{}]

def test_clean_main_with_live_matching_sha_is_a_verified_checkpoint():
    result = audit_with()
    assert result["result"] == "REMOTE_VERIFIED"
    assert result["head"] == result["remote_sha"] == "a" * 40


def test_dirty_main_is_not_a_verified_checkpoint():
    result = audit_with({("status", "--porcelain", "--untracked-files=all"): (0, " M README.md", "")})
    assert result["result"] == "LOCAL_CHANGES_PENDING"


def test_main_with_different_live_sha_is_not_a_verified_checkpoint():
    result = audit_with({("ls-remote", "--heads", "origin", "refs/heads/main"):
                         (0, f"{'b' * 40}\trefs/heads/main\n", "")})
    assert result["result"] == "REMOTE_SHA_MISMATCH"


def test_main_without_expected_upstream_is_not_a_verified_checkpoint():
    result = audit_with({("rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}"):
                         (0, "origin/other", "")})
    assert result["result"] == "NO_REMOTE_BRANCH"


def test_remote_lookup_failure_is_not_a_verified_checkpoint():
    result = audit_with({("ls-remote", "--heads", "origin", "refs/heads/main"):
                         (128, "", "network unavailable")})
    assert result["result"] == "NO_REMOTE_BRANCH"
    assert "network unavailable" in result["reason"]


def test_live_remote_lookup_has_two_seconds_within_the_hook_budget():
    observed = {}
    result = audit_with(observed_timeouts=observed)
    assert result["result"] == "REMOTE_VERIFIED"
    assert observed[("ls-remote", "--heads", "origin", "refs/heads/main")] == 2
