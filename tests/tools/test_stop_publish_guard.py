import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("stop_guard", ROOT / ".codex/hooks/stop_publish_guard.py")
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)


class StopPublicationGuardTests(unittest.TestCase):
    def decision(self, result_name, *, task="NO_ACTIVE_TASK", event=None, reason="evidence", pending_paths=None):
        return guard.decision_for({"result": task, "status": pending_paths or []},
                                  {"result": result_name, "reason": reason},
                                  event or {}, "/usb/worktree", "feature/test")

    def test_verified_published_work_is_allowed(self):
        self.assertEqual(self.decision("REMOTE_VERIFIED"), {})

    def test_task_owned_edits_are_not_misclassified(self):
        result = self.decision("LOCAL_CHANGES_PENDING", task="TASK_STATUS")
        self.assertEqual(result["decision"], "block")
        self.assertIn("Task-owned", result["reason"])

    def test_unowned_dirty_other_worktree_does_not_repeat_publish_instruction(self):
        result = self.decision("LOCAL_CHANGES_PENDING", pending_paths=["? unrelated.md"])
        self.assertIn("no task reservation owns", result["reason"])
        self.assertIn("unrelated.md", result["reason"])
        self.assertNotIn("publish_checkpoint", result["reason"])

    def test_unpublished_history_is_distinguished(self):
        self.assertIn("Unpublished commits", self.decision("UNPUSHED_COMMITS")["reason"])

    def test_worktree_or_sha_mismatch_is_distinguished(self):
        self.assertIn("mismatch", self.decision("REMOTE_SHA_MISMATCH")["reason"])

    def test_missing_branch_pr_and_unavailable_verification_fail_closed(self):
        result = self.decision("NO_REMOTE_BRANCH", reason="PR base differs")
        self.assertIn("publication is unverified", result["reason"])
        self.assertIn("PR base differs", result["reason"])
        self.assertIn("VERIFICATION_UNAVAILABLE", self.decision("VERIFICATION_UNAVAILABLE")["reason"])

    def test_auth_failure_fails_closed(self):
        self.assertIn("authentication failed", self.decision("AUTHENTICATION_FAILURE")["reason"])

    def test_second_stop_reports_status_without_retry_instruction(self):
        result = self.decision("LOCAL_CHANGES_PENDING", pending_paths=["? private.md"],
                              event={"stop_hook_active": True})
        self.assertIn("systemMessage", result)
        self.assertNotIn("publish_checkpoint", result["systemMessage"])


if __name__ == "__main__":
    unittest.main()
