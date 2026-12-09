#!/usr/bin/env python3
"""Explicit-scope, safety-gated GitHub checkpoint publisher for ClarityLink."""
from __future__ import annotations

import argparse
import json
import re
import shlex
import subprocess
import sys
import time
from pathlib import Path

REPO = "bmreyes25/ClarityLink"
REMOTE = "https://github.com/bmreyes25/ClarityLink.git"
FORBIDDEN_SUFFIXES = {".apk", ".dex", ".odex", ".so", ".img", ".bin", ".tar", ".gz", ".zip", ".pcap", ".pcapng", ".dump", ".raw", ".keystore", ".jks", ".p12", ".pem", ".key", ".mp4", ".mov"}
RESTRICTED_PATH_PARTS = {"captures", "private-captures", "acquisition", "extracted", "decompiled", "decompiled-clean", "deodexed", "firmware", "vendor-dumps", "raw-evidence", "evidence"}
RESTRICTED_PATH_ROOTS = {("research", "vehicle"), ("research", "honda"), ("research", "private")}
SHARED_STATUS_PATHS = {"NEXT_ACTION.md", "docs/status/current.md", "docs/status/milestones.json", "docs/status/blockers.md", "docs/status/capabilities.md"}
SECRET_PATTERNS = [re.compile(x, re.I) for x in (
    r"gh[pousr]_[A-Za-z0-9_]{20,}", r"github_pat_[A-Za-z0-9_]{20,}",
    r"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----", r"AKIA[0-9A-Z]{16}",
    r"(?:password|passwd|secret|token)\s*[:=]\s*['\"]?[^\s'\"]{8,}",
)]


class Failure(RuntimeError):
    pass


class UnsafeContent(Failure):
    pass


class PushRejected(Failure):
    pass


class AuthenticationFailure(Failure):
    pass


def restricted_path(path: str | Path) -> bool:
    parts = tuple(part.lower() for part in Path(path).parts)
    return any(part in RESTRICTED_PATH_PARTS for part in parts) or any(
        parts[index:index + len(root)] == root
        for root in RESTRICTED_PATH_ROOTS
        for index in range(len(parts) - len(root) + 1)
    )


def git(root: Path, *args: str, check: bool = True, timeout: int = 30) -> str:
    p = subprocess.run(["git", "-C", str(root), *args], text=True, capture_output=True, timeout=timeout)
    if check and p.returncode:
        raise Failure((p.stderr or p.stdout).strip() or f"git {args[0]} failed")
    return p.stdout.strip()


def safe_scope(root: Path, files: list[str]) -> list[str]:
    if not files:
        raise Failure("at least one explicit --file is required; repository-wide staging is disabled")
    normalized = []
    for value in files:
        path = Path(value)
        if path.is_absolute() or ".." in path.parts or not value.strip() or value.startswith(":") or any(char in value for char in "*?[]"):
            raise Failure(f"invalid scoped path: {value}")
        full = (root / path).resolve()
        if root.resolve() not in full.parents:
            raise Failure(f"path escapes repository: {value}")
        tracked_missing = subprocess.run(["git", "-C", str(root), "ls-files", "--error-unmatch", "--", value], capture_output=True).returncode == 0
        if not full.exists() and not tracked_missing:
            raise Failure(f"scoped file does not exist: {value}")
        if full.exists() and full.is_dir():
            raise Failure(f"directories are not accepted; enumerate files explicitly: {value}")
        if full.suffix.lower() in FORBIDDEN_SUFFIXES or restricted_path(path):
            raise UnsafeContent(f"blocked artifact or restricted path: {value}")
        ignored = subprocess.run(["git", "-C", str(root), "check-ignore", "--no-index", "-q", "--", value]).returncode == 0
        if ignored:
            raise UnsafeContent(f"scoped file is ignored by Git: {value}")
        normalized.append(path.as_posix())
    if len(set(normalized)) != len(normalized):
        raise Failure("duplicate scoped paths are not allowed")
    return normalized


def scan_staged(root: Path) -> None:
    names = git(root, "diff", "--cached", "--name-only").splitlines()
    deleted = set(git(root, "diff", "--cached", "--diff-filter=D", "--name-only").splitlines())
    if not names:
        raise Failure("no staged changes")
    for name in names:
        if Path(name).suffix.lower() in FORBIDDEN_SUFFIXES:
            raise UnsafeContent(f"blocked binary or sensitive artifact: {name}")
        if restricted_path(name):
            raise UnsafeContent(f"restricted path blocked: {name}")
        if name in deleted:
            continue
        blob = subprocess.run(["git", "-C", str(root), "show", f":{name}"], capture_output=True)
        if blob.returncode:
            raise Failure(f"cannot inspect staged content: {name}")
        if b"\0" in blob.stdout:
            raise UnsafeContent(f"binary content is blocked by default: {name}")
        content = blob.stdout.decode("utf-8", "replace")
        if any(rx.search(content) for rx in SECRET_PATTERNS):
            raise UnsafeContent(f"credential-like content blocked: {name}")


def ensure_branch(root: Path, intended: str) -> str:
    check = subprocess.run(["git", "-C", str(root), "check-ref-format", "--branch", intended], capture_output=True, text=True)
    if check.returncode:
        raise Failure(f"invalid feature branch name: {intended}")
    current = git(root, "branch", "--show-current", check=False)
    if not current:
        if intended == "main" or intended.startswith("main/"):
            raise Failure("protected main cannot be used as a checkpoint branch")
        git(root, "switch", "-c", intended)
        return intended
    if current != intended:
        raise Failure(f"current branch {current} differs from requested branch {intended}; refusing branch switching")
    return current


def live_remote_branch_sha(root: Path, branch: str) -> str:
    result = subprocess.run(
        ["git", "-C", str(root), "ls-remote", "--heads", "origin", f"refs/heads/{branch}"],
        text=True, capture_output=True, timeout=30,
    )
    if result.returncode:
        detail = (result.stderr or result.stdout).strip()
        raise Failure(f"could not verify live origin/{branch}; refusing publication: {detail}")
    lines = result.stdout.strip().splitlines()
    if not lines:
        return ""
    return lines[0].split()[0]


def ensure_no_unpublished_history(root: Path, branch: str, base: str = "main") -> None:
    """Refuse to push commits other than the scoped checkpoint created below."""
    git(root, "fetch", "--quiet", "origin", base, timeout=60)
    remote_sha = live_remote_branch_sha(root, branch)
    head = git(root, "rev-parse", "HEAD")
    if remote_sha:
        if head != remote_sha:
            raise Failure(
                f"branch has unpublished commits or is not synchronized with origin/{branch}; "
                "publish only from a clean checkpoint branch"
            )
        return
    base_sha = git(root, "rev-parse", f"refs/remotes/origin/{base}", check=False)
    if not base_sha or head != base_sha:
        raise Failure(
            f"new checkpoint branches must start exactly at the fetched origin/{base}; "
            "unpublished historical commits are blocked"
        )


def reject_staged_outside_scope(root: Path, scope: list[str]) -> None:
    staged = set(git(root, "diff", "--cached", "--name-only").splitlines())
    outside = sorted(staged - set(scope))
    if outside:
        raise Failure("unrelated files were already staged; preserve them and publish only after resolving the index: " + ", ".join(outside))


def verify_pr_checkpoint(command: list[str], branch: str, local_sha: str, *, label: str,
                         base: str = "main", expected_base_sha: str | None = None) -> dict:
    """Read back a just-pushed PR head, tolerating brief GitHub API propagation delay."""
    if (base.startswith("-") or "@{" in base or base == branch
            or subprocess.run(["git", "check-ref-format", f"refs/heads/{base}"],
                              capture_output=True).returncode):
        raise Failure(f"{label}: invalid or self-referential PR base branch")
    attempts = 5
    last_error = ""
    for attempt in range(attempts):
        try:
            result = subprocess.run(command, text=True, capture_output=True, timeout=10)
        except subprocess.TimeoutExpired:
            last_error = "GitHub CLI read timed out after 10 seconds"
        else:
            if result.returncode:
                last_error = (result.stderr or result.stdout).strip()
            else:
                import json
                try:
                    data = json.loads(result.stdout)
                except (TypeError, ValueError) as exc:
                    last_error = f"GitHub CLI returned invalid JSON: {exc}"
                else:
                    if not isinstance(data, dict):
                        last_error = "GitHub CLI returned a non-object PR response"
                    elif data.get("headRefName") != branch:
                        raise Failure(f"{label}: pull request head branch does not match the published checkpoint")
                    elif (data.get("baseRefName") != base or data.get("state") != "OPEN"
                          or data.get("isCrossRepository") is not False):
                        raise Failure(f"{label}: pull request must be open and target {base}")
                    elif expected_base_sha is not None and data.get("baseRefOid") != expected_base_sha:
                        raise Failure(f"{label}: pull request integration base moved from {expected_base_sha}")
                    elif not isinstance(data.get("url"), str) or not re.fullmatch(
                            r"https://github\.com/bmreyes25/ClarityLink/pull/[1-9][0-9]*", data["url"]):
                        last_error = "GitHub CLI returned a missing or invalid canonical PR URL"
                    elif data.get("headRefOid") == local_sha:
                        return data
                    else:
                        last_error = f"GitHub reports head {data.get('headRefOid')!r}; expected {local_sha}"
        if attempt + 1 < attempts:
            time.sleep(attempt + 1)
    raise Failure(f"{label}: PR head did not match published checkpoint after {attempts} reads: {last_error}")


def canonical_pr_number(url: str) -> int:
    match = re.fullmatch(r"https://github\.com/bmreyes25/ClarityLink/pull/([1-9][0-9]*)", url)
    if not match:
        raise Failure("PR creation returned a missing or invalid canonical PR URL")
    return int(match.group(1))


def validate_pr_base(root: Path, base: str, head_branch: str) -> None:
    """Accept literal branch refs; a stacked base must be an open PR head."""
    if (not isinstance(base, str) or base.startswith("-") or "@{" in base or base == head_branch
            or subprocess.run(["git", "check-ref-format", f"refs/heads/{base}"],
                              capture_output=True).returncode):
        raise Failure(f"invalid or self-referential PR base branch: {base}")
    if base == "main":
        return
    try:
        result = subprocess.run(["gh", "pr", "list", "-R", REPO, "--head", base,
                                 "--state", "open", "--json", "headRefName,isCrossRepository"],
                                text=True, capture_output=True, timeout=15)
    except subprocess.TimeoutExpired as exc:
        raise Failure("timed out while verifying the stacked PR base; refusing publication") from exc
    if result.returncode:
        raise Failure(f"could not verify that stacked base {base} is an open PR head: "
                      + (result.stderr or result.stdout).strip())
    import json
    try:
        rows = json.loads(result.stdout)
    except (TypeError, ValueError) as exc:
        raise Failure("GitHub returned invalid data while checking the stacked PR base") from exc
    if not isinstance(rows, list) or not any(
            isinstance(row, dict) and row.get("headRefName") == base
            and row.get("isCrossRepository") is False for row in rows):
        raise Failure(f"stacked PR base {base} is not the head of an open pull request")


def find_open_pr(branch: str) -> tuple[int, str] | None:
    try:
        result = subprocess.run(["gh", "pr", "list", "-R", REPO, "--head", branch,
                                 "--state", "open", "--json", "number,url,isCrossRepository"],
                                text=True, capture_output=True, timeout=15)
    except subprocess.TimeoutExpired as exc:
        raise Failure("timed out while checking for an existing open PR; refusing publication") from exc
    if result.returncode:
        raise Failure("could not inspect existing open PRs for the published branch: "
                       + (result.stderr or result.stdout).strip())
    import json
    try:
        rows = json.loads(result.stdout)
    except (TypeError, ValueError) as exc:
        raise Failure("GitHub returned invalid existing-PR data for the published branch") from exc
    if not isinstance(rows, list):
        raise Failure("GitHub returned a non-list existing-PR response")
    if len(rows) > 1:
        raise Failure("multiple open PRs already exist for the published branch; refusing to choose one")
    if not rows:
        return None
    number, url = rows[0].get("number"), rows[0].get("url")
    if not isinstance(number, int) or not isinstance(url, str) or rows[0].get("isCrossRepository") is not False:
        raise Failure("existing PR response is missing its number or URL")
    return number, url


def active_task_reservation(root: Path) -> dict | None:
    guard = root / "tools" / "task_worktree_guard.py"
    try:
        result = subprocess.run([sys.executable, str(guard), "postflight", "--repo", str(root), "--json"],
                                text=True, capture_output=True, timeout=15)
    except subprocess.TimeoutExpired as exc:
        raise Failure("task reservation lookup timed out; refusing publication") from exc
    try:
        state = json.loads(result.stdout)
    except (TypeError, ValueError) as exc:
        raise Failure("task reservation lookup returned invalid data; refusing publication") from exc
    if not isinstance(state, dict):
        raise Failure("task reservation lookup returned a non-object; refusing publication")
    if state.get("result") == "NO_ACTIVE_TASK":
        return None
    if state.get("result") != "TASK_STATUS":
        raise Failure("task reservation lookup failed: " + str(state.get("reason", state)))
    if state.get("outside_scope"):
        raise Failure("active task contains changes outside its reserved publication scope")
    return state


def verify_task_start_checkpoint(root: Path, reservation: dict, scope: list[str]) -> None:
    start = reservation.get("starting_sha")
    head = git(root, "rev-parse", "HEAD")
    if head == start:
        return
    if not isinstance(start, str) or not re.fullmatch(r"[0-9a-fA-F]{40}", start):
        raise Failure("active task has an invalid starting checkpoint")
    ancestor = subprocess.run(["git", "-C", str(root), "merge-base", "--is-ancestor", start, head],
                              text=True, capture_output=True, timeout=10)
    if ancestor.returncode:
        raise Failure("active task starting checkpoint is not an ancestor of the published branch head")
    commits = git(root, "rev-list", "--reverse", f"{start}..{head}").splitlines()
    if not commits:
        raise Failure("active task checkpoint range is empty despite a different HEAD")
    changed: set[str] = set()
    for commit in commits:
        paths = git(root, "diff-tree", "--root", "--no-commit-id", "--name-only", "-r", "-m", commit)
        changed.update(paths.splitlines())
    outside = sorted(changed - set(scope))
    if outside:
        raise Failure("published commits since task start changed paths outside the reserved scope: "
                       + ", ".join(outside))


def publish(args: argparse.Namespace) -> dict:
    root = Path(git(args.repo, "rev-parse", "--show-toplevel")).resolve()
    if git(root, "remote", "get-url", "origin") not in (REMOTE, "git@github.com:bmreyes25/ClarityLink.git", "ssh://git@github.com/bmreyes25/ClarityLink.git"):
        raise Failure("origin does not identify the canonical GitHub repository")
    base = getattr(args, "base", "main")
    validate_pr_base(root, base, args.branch)
    branch = ensure_branch(root, args.branch)
    if branch == "main" or branch.startswith("main/"):
        raise Failure("direct publication to protected main is forbidden")
    ensure_no_unpublished_history(root, branch, base)
    expected_base_sha = getattr(args, "expected_base_sha", None)
    reservation = None
    scope = safe_scope(root, args.file)
    reservation = active_task_reservation(root)
    if reservation is not None:
        if (reservation.get("task_id") != args.task or reservation.get("branch") != branch
                or reservation.get("base") != base):
            raise Failure("active task reservation identity differs from this publication")
        if set(scope) != set(reservation.get("scope", [])):
            raise Failure("publication files must exactly match the active task reservation")
        verify_task_start_checkpoint(root, reservation, scope)
        recorded_base_sha = reservation.get("base_sha")
        if recorded_base_sha:
            if expected_base_sha is not None and expected_base_sha != recorded_base_sha:
                raise Failure("provided integration-base SHA differs from the active task reservation")
            expected_base_sha = recorded_base_sha
    if expected_base_sha is not None:
        if not re.fullmatch(r"[0-9a-fA-F]{40}", expected_base_sha):
            raise Failure("expected integration-base SHA must be a full 40-character Git SHA")
        fetched_base_sha = git(root, "rev-parse", f"refs/remotes/origin/{base}")
        if fetched_base_sha != expected_base_sha:
            raise Failure(f"integration base moved from {expected_base_sha} to {fetched_base_sha}; refusing publication")
        if args.pr:
            import json
            result = subprocess.run(["gh", "pr", "view", str(args.pr), "-R", REPO,
                                    "--json", "headRefName,headRefOid,baseRefName,baseRefOid,state,isCrossRepository"],
                                   text=True, capture_output=True, timeout=15)
            if result.returncode:
                raise Failure("could not verify existing PR integration base before publication: "
                               + (result.stderr or result.stdout).strip())
            try:
                current_pr = json.loads(result.stdout)
            except (TypeError, ValueError) as exc:
                raise Failure("GitHub returned invalid existing PR data before publication") from exc
            if (not isinstance(current_pr, dict) or current_pr.get("headRefName") != branch
                    or current_pr.get("baseRefName") != base
                    or current_pr.get("baseRefOid") != expected_base_sha
                    or current_pr.get("state") != "OPEN"
                    or current_pr.get("isCrossRepository") is not False):
                raise Failure("existing PR identity or integration-base SHA changed before publication")
    if args.verification == "VERIFIED" and not args.verify_command:
        raise Failure("VERIFIED requires an explicit --verify-command")
    shared = set(scope) & SHARED_STATUS_PATHS
    shared |= {path for path in scope if path.startswith("docs/status/")}
    if shared and not args.maintenance_owner:
        raise Failure("shared roadmap/status files require the designated maintenance workflow: " + ", ".join(sorted(shared)))
    if not args.public_safe_reviewed:
        raise Failure("publication requires --public-safe-reviewed after reviewing the exact explicit scope")
    dirty = git(root, "status", "--porcelain", "--", *scope)
    if not dirty:
        raise Failure("explicit scope has no changes")
    reject_staged_outside_scope(root, scope)
    git(root, "add", "--", *scope)
    staged = set(git(root, "diff", "--cached", "--name-only").splitlines())
    if staged - set(scope):
        raise Failure("staging changed paths outside explicit scope")
    scan_staged(root)
    git(root, "diff", "--cached", "--check")
    if args.verify_command:
        command = shlex.split(args.verify_command)
        if not command:
            raise Failure("--verify-command must contain an executable and arguments")
        p = subprocess.run(command, cwd=root, text=True)
        if p.returncode and args.verification == "VERIFIED":
            raise Failure(f"verification command failed with exit {p.returncode}")
        if p.returncode:
            print(f"WIP verification command failed with exit {p.returncode}; preserving status honestly", file=sys.stderr)
    if args.verification == "WIP_UNVERIFIED" and not args.wip_notes:
        raise Failure("WIP_UNVERIFIED requires --wip-notes describing incomplete work and known failing checks")
    commit_title = ("WIP_UNVERIFIED: " if args.verification == "WIP_UNVERIFIED" else "") + args.message
    commit_body = f"Task: {args.task}\nVerification level: {args.verification}"
    if args.verification == "WIP_UNVERIFIED":
        commit_body += f"\nIncomplete work / known failures: {args.wip_notes}"
    elif args.verify_command:
        commit_body += f"\nVerification command: {args.verify_command}"
    git(root, "commit", "-m", commit_title, "-m", commit_body)
    local_sha = git(root, "rev-parse", "HEAD")
    for attempt in range(3):
        p = subprocess.run(["git", "-C", str(root), "push", "--set-upstream", "origin", f"HEAD:refs/heads/{branch}"], text=True, capture_output=True)
        if not p.returncode:
            break
        reason = (p.stderr or p.stdout).strip()
        if "authentication failed" in reason.lower() or "permission denied" in reason.lower():
            raise AuthenticationFailure(f"GitHub authentication/authorization failed; local commit {local_sha} preserved: {reason}")
        if any(word in reason.lower() for word in ("protected branch", "non-fast-forward", "rejected")):
            raise PushRejected(f"push rejected; local commit {local_sha} preserved: {reason}")
        if attempt == 2:
            raise PushRejected(f"push failed after 3 attempts; local commit {local_sha} preserved: {reason}")
        time.sleep(attempt + 1)
    remote_sha = git(root, "ls-remote", "--heads", "origin", f"refs/heads/{branch}").split()[0]
    if remote_sha != local_sha:
        raise Failure(f"REMOTE_SHA_MISMATCH local={local_sha} remote={remote_sha}")
    pr_url = None
    pr_number = args.pr
    if not pr_number:
        existing = find_open_pr(branch)
        if existing:
            pr_number, pr_url = existing
    if pr_number:
        data = verify_pr_checkpoint(
            ["gh", "pr", "view", str(pr_number), "-R", REPO, "--json",
             "headRefName,headRefOid,baseRefName,baseRefOid,state,url,isCrossRepository"],
            branch, local_sha, label=f"existing PR #{pr_number}", base=base,
            expected_base_sha=expected_base_sha,
        )
        pr_url = data["url"]
    elif args.verification == "VERIFIED":
        p = subprocess.run(["gh", "pr", "create", "-R", REPO, "--base", base, "--head", branch,
                            "--title", args.message, "--body", f"Task: {args.task}\n\nVerification: VERIFIED.\nRemote SHA verified: {remote_sha}."],
                           text=True, capture_output=True)
        if p.returncode:
            raise Failure(f"push verified, but PR creation failed: {p.stderr.strip()}")
        pr_url = p.stdout.strip().splitlines()[-1]
        pr_number = canonical_pr_number(pr_url)
    if pr_url:
        pr_data = verify_pr_checkpoint(
            ["gh", "pr", "view", pr_url, "-R", REPO, "--json",
             "headRefName,headRefOid,baseRefName,baseRefOid,state,url,isCrossRepository"],
            branch, local_sha, label="published PR", base=base,
            expected_base_sha=expected_base_sha,
        )
        pr_url = pr_data["url"]
    verify_args = [sys.executable, str(root / "tools/verify_remote_publication.py"),
                   "--repo", str(root), "--branch", branch]
    if pr_url:
        verify_args.extend(("--pr", str(pr_number), "--base", base))
        if expected_base_sha is not None:
            verify_args.extend(("--expected-base-sha", expected_base_sha))
    result = subprocess.run(verify_args, text=True, capture_output=True)
    if result.returncode:
        raise Failure(f"post-publication verification failed: {result.stdout.strip()} {result.stderr.strip()}")
    print(f"REMOTE_VERIFIED task={args.task} branch={branch} local_sha={local_sha} remote_sha={remote_sha}")
    print(f"commit=https://github.com/{REPO}/commit/{remote_sha}")
    print(f"pr={pr_url or 'none (WIP checkpoints do not open a PR)'}")
    print(f"remaining_status={git(root, 'status', '--short').replace(chr(10), ';') or 'clean'}")
    return {"sha": remote_sha, "pr": pr_url}


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", type=Path, default=Path.cwd())
    p.add_argument("--task", required=True)
    p.add_argument("--branch", required=True)
    p.add_argument("--base", default="main",
                   help="exact origin branch to target; use a reviewed open PR branch for a stacked checkpoint")
    p.add_argument("--expected-base-sha", help="pin publication to the exact integration-base SHA recorded at task start")
    p.add_argument("--file", action="append", default=[], help="explicit file path; repeat per file")
    p.add_argument("--message", required=True)
    p.add_argument("--verification", choices=("VERIFIED", "WIP_UNVERIFIED"), required=True)
    p.add_argument("--verify-command", help="executable and arguments (parsed without a shell) to run before a VERIFIED commit")
    p.add_argument("--wip-notes", help="required WIP record of incomplete work and known failures")
    p.add_argument("--pr", type=int, help="existing PR to reuse")
    p.add_argument("--public-safe-reviewed", action="store_true", required=True,
                   help="attest that every explicit scoped file is approved for this public repository")
    p.add_argument("--maintenance-owner", action="store_true",
                   help="attest this task is the designated workflow for shared status/roadmap reconciliation")
    args = p.parse_args()
    try:
        publish(args)
        return 0
    except (Failure, subprocess.TimeoutExpired, OSError) as e:
        code = "UNSAFE_CONTENT_BLOCKED" if isinstance(e, UnsafeContent) else "PUSH_REJECTED" if isinstance(e, PushRejected) else "AUTHENTICATION_FAILURE" if isinstance(e, AuthenticationFailure) else "LOCAL_CHANGES_PENDING"
        print(f"{code}: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
