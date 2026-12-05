#!/usr/bin/env python3
"""Bounded read-only publication audit; never commits or pushes."""
import json
import os
import subprocess
import sys

def decision_for(task_state, audit, event, root, branch):
    if task_state.get("result") == "TASK_STATUS":
        detail = (f"task={task_state.get('task_id')} status={task_state.get('status')} "
                  f"outside_scope={task_state.get('outside_scope')}")
        return ({"systemMessage": f"Task-owned changes remain in {root} ({branch}); preserve scope and finish its task transaction. {detail}"}
                if event.get("stop_hook_active") is True else
                {"decision": "block", "reason": f"Task-owned changes remain in {root} ({branch}). {detail}"})
    if audit.get("result") == "REMOTE_VERIFIED":
        return {}
    outcome = audit.get("result", "VERIFICATION_UNAVAILABLE")
    detail = audit.get("reason") or "no verifier detail"
    if outcome == "LOCAL_CHANGES_PENDING":
        status = task_state.get("status", [])
        reason = (f"Uncommitted changes exist in audited worktree {root} on {branch}; "
                  f"no task reservation owns them. Preserve and inspect these paths: {status}. "
                  "Do not retry publication for an already-published campaign from another worktree.")
    elif outcome == "UNPUSHED_COMMITS":
        reason = f"Unpublished commits exist in audited worktree {root} on {branch}; verify task ownership before publishing. {audit}"
    elif outcome == "REMOTE_SHA_MISMATCH":
        reason = f"Remote SHA or requested worktree identity mismatch for {root} on {branch}. {audit}"
    elif outcome == "NO_REMOTE_BRANCH":
        reason = f"Remote branch or PR verification unavailable for {root} on {branch}; publication is unverified. {detail}"
    elif outcome == "AUTHENTICATION_FAILURE":
        reason = f"Remote verification authentication failed for {root} on {branch}; publication is unverified. {detail}"
    else:
        reason = f"Publication verification returned {outcome} for {root} on {branch}; publication is unverified. {detail}"
    if event.get("stop_hook_active") is True:
        return {"systemMessage": reason}
    return {"decision": "block", "reason": reason}

def respond(value):
    print(json.dumps(value))

try:
    try:
        event = json.loads(sys.stdin.read() or "{}")
    except Exception:
        event = {}
    root = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True, timeout=1).stdout.strip()
    if not root:
        respond({})
        raise SystemExit(0)
    task_guard = subprocess.run([sys.executable, os.path.join(root, "tools/task_worktree_guard.py"),
                                 "postflight", "--repo", root, "--json"],
                                capture_output=True, text=True, timeout=2)
    try:
        task_state = json.loads(task_guard.stdout or task_guard.stderr)
    except Exception:
        task_state = {"result": "PREFLIGHT_UNAVAILABLE", "reason": "task postflight could not be read"}
    if task_state.get("result") not in {"NO_ACTIVE_TASK", "TASK_STATUS"}:
        reason = f"Task worktree postflight unavailable or blocked: {task_state.get('reason', task_state.get('result'))}"
        if event.get("stop_hook_active") is True:
            respond({"systemMessage": reason})
        else:
            respond({"decision": "block", "reason": reason})
        raise SystemExit(0)
    audit = subprocess.run([sys.executable, os.path.join(root, "tools/verify_remote_publication.py"),
                            "--repo", root, "--timeout", "1"], capture_output=True, text=True, timeout=2)
    try:
        result = json.loads(audit.stdout)
    except Exception:
        result = {"result": "NO_REMOTE_BRANCH", "reason": "publication audit unavailable"}
    respond(decision_for(task_state, result, event, root, subprocess.run(
        ["git", "-C", root, "branch", "--show-current"], capture_output=True,
        text=True, timeout=1).stdout.strip()))
except Exception as exc:
    reason = f"ClarityLink publication/task audit could not complete safely: {exc}. Preserve local state and inspect publication manually."
    try:
        event
    except NameError:
        event = {}
    if event.get("stop_hook_active") is True:
        respond({"systemMessage": reason})
    else:
        respond({"decision": "block", "reason": reason})
