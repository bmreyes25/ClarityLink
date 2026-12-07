#!/usr/bin/env python3
"""Bounded read-only publication audit; never commits or pushes."""
import json
import os
import subprocess
import sys

CANONICAL_ORIGINS = {
    "https://github.com/bmreyes25/ClarityLink.git",
    "git@github.com:bmreyes25/ClarityLink.git",
    "ssh://git@github.com/bmreyes25/ClarityLink.git",
}


def respond(value):
    print(json.dumps(value))


def decision_for(task_state, audit, event, root, branch):
    """Describe the audited worktree state without retrying a mismatched publish."""
    if task_state.get("result") == "TASK_STATUS":
        detail = (f"task={task_state.get('task_id')} status={task_state.get('status')} "
                  f"outside_scope={task_state.get('outside_scope')}")
        reason = f"Task-owned changes remain in {root} ({branch}); preserve scope and finish its task transaction. {detail}"
    elif audit.get("result") == "REMOTE_VERIFIED":
        return {}
    else:
        outcome = audit.get("result", "VERIFICATION_UNAVAILABLE")
        detail = audit.get("reason") or "no verifier detail"
        if outcome == "LOCAL_CHANGES_PENDING":
            status = task_state.get("status", [])
            reason = (f"Uncommitted changes exist in audited worktree {root} on {branch}; "
                      f"no task reservation owns them. Preserve and inspect these paths: {status}. "
                      "Do not retry publication for an already-published campaign from another worktree.")
        elif outcome == "UNPUSHED_COMMITS":
            reason = (f"Unpublished commits exist in audited worktree {root} on {branch}; "
                      f"verify task ownership before publishing. {audit}")
        elif outcome == "REMOTE_SHA_MISMATCH":
            reason = f"Remote SHA or requested worktree identity mismatch for {root} on {branch}. {audit}"
        elif outcome == "NO_REMOTE_BRANCH":
            reason = f"Remote branch or PR verification unavailable for {root} on {branch}; publication is unverified. {detail}"
        elif outcome == "AUTHENTICATION_FAILURE":
            reason = f"Remote verification authentication failed for {root} on {branch}; publication is unverified. {detail}"
        else:
            reason = f"Publication verification returned {outcome} for {root} on {branch}; publication is unverified. {detail}"
    if event.get("stop_hook_active") is True:
        return {"systemMessage": f"Publication remains incomplete. The Stop hook already continued once; {reason}"}
    return {"decision": "block", "reason": reason}


def git_output(root, *args, timeout=1):
    try:
        proc = subprocess.run(["git", "-C", root, *args], capture_output=True,
                              text=True, timeout=timeout)
    except subprocess.TimeoutExpired:
        return None, f"git {args[0]} timed out"
    except OSError as exc:
        return None, str(exc)
    if proc.returncode:
        return None, (proc.stderr or proc.stdout or f"git {args[0]} failed").strip()[:500]
    return proc.stdout.strip(), None


def verify_main_publication(root):
    """Verify the canonical main checkout without treating it as a PR head."""
    origin, error = git_output(root, "remote", "get-url", "origin")
    if error or origin not in CANONICAL_ORIGINS:
        return {"result": "NO_REMOTE_BRANCH",
                "reason": error or "origin is absent or not canonical ClarityLink"}

    branch, error = git_output(root, "branch", "--show-current")
    if error or branch != "main":
        return {"result": "NO_REMOTE_BRANCH", "reason": error or "current branch is not main"}

    upstream, error = git_output(root, "rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}")
    if error or upstream != "origin/main":
        return {"result": "NO_REMOTE_BRANCH", "branch": branch,
                "reason": error or "main upstream is missing or does not match origin/main"}

    head, error = git_output(root, "rev-parse", "HEAD")
    if error:
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "reason": error}

    status, error = git_output(root, "status", "--porcelain", "--untracked-files=all")
    if error:
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "head": head, "reason": error}
    if status:
        return {"result": "LOCAL_CHANGES_PENDING", "branch": branch, "head": head,
                "reason": "canonical main has uncommitted or untracked files"}

    live, error = git_output(root, "ls-remote", "--heads", "origin", "refs/heads/main", timeout=2)
    if error:
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "head": head, "reason": error}
    rows = [line.split() for line in live.splitlines() if line.strip()]
    row = next((fields for fields in rows if len(fields) == 2 and fields[1] == "refs/heads/main"), None)
    if row is None:
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "head": head,
                "reason": "the live origin/main branch is missing"}
    remote_sha = row[0]
    if remote_sha != head:
        return {"result": "REMOTE_SHA_MISMATCH", "branch": branch, "head": head,
                "remote_sha": remote_sha, "reason": "local main does not match live origin/main"}
    return {"result": "REMOTE_VERIFIED", "branch": branch, "head": head,
            "remote_sha": remote_sha, "upstream": upstream,
            "unpushed_commit_count": 0, "uncommitted_source_count": 0}


def verify_feature_publication(root):
    audit = subprocess.run([sys.executable, os.path.join(root, "tools/verify_remote_publication.py"),
                            "--repo", root, "--timeout", "1"], capture_output=True,
                           text=True, timeout=2)
    try:
        return json.loads(audit.stdout)
    except Exception:
        return {"result": "NO_REMOTE_BRANCH", "reason": "publication audit unavailable"}


def main(event=None):
    if event is None:
        try:
            event = json.loads(sys.stdin.read() or "{}")
        except Exception:
            event = {}
    task_cwd = event.get("cwd")
    if not isinstance(task_cwd, str) or not task_cwd.strip() or not os.path.isabs(task_cwd):
        task_cwd = os.getcwd()
    root, error = git_output(task_cwd, "rev-parse", "--show-toplevel")
    if error or not root:
        respond({})
        return 0

    try:
        task_guard = subprocess.run([sys.executable, os.path.join(root, "tools/task_worktree_guard.py"),
                                     "postflight", "--repo", root, "--json"],
                                    capture_output=True, text=True, timeout=2)
        try:
            task_state = json.loads(task_guard.stdout or task_guard.stderr)
        except Exception:
            task_state = {"result": "PREFLIGHT_UNAVAILABLE", "reason": "task postflight could not be read"}
        if task_state.get("result") == "TASK_STATUS":
            respond(decision_for(task_state, {}, event, root, "unknown"))
            return 0
        if task_state.get("result") not in {"NO_ACTIVE_TASK", "TASK_STATUS"}:
            reason = f"Task worktree postflight unavailable or blocked: {task_state.get('reason', task_state.get('result'))}"
            if event.get("stop_hook_active") is True:
                respond({"systemMessage": reason})
            else:
                respond({"decision": "block", "reason": reason})
            return 0

        branch, branch_error = git_output(root, "branch", "--show-current")
        if branch_error:
            result = {"result": "NO_REMOTE_BRANCH", "reason": branch_error}
        elif branch == "main":
            result = verify_main_publication(root)
        else:
            result = verify_feature_publication(root)
        respond(decision_for(task_state, result, event, root, branch or "unknown"))
        return 0
    except Exception as exc:
        reason = f"ClarityLink publication/task audit could not complete safely: {exc}. Preserve local state and inspect publication manually."
        if event.get("stop_hook_active") is True:
            respond({"systemMessage": reason})
        else:
            respond({"decision": "block", "reason": reason})
        return 0


if __name__ == "__main__":
    sys.exit(main())
