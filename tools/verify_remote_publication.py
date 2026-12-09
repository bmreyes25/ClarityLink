#!/usr/bin/env python3
"""Verify a branch against its live GitHub ref; local tracking refs are not proof."""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

REPO = "bmreyes25/ClarityLink"
CANONICAL = {f"https://github.com/{REPO}.git", f"git@github.com:{REPO}.git", f"ssh://git@github.com/{REPO}.git"}


def git(root: Path, *args: str, timeout: float = 5) -> subprocess.CompletedProcess[str]:
    return subprocess.run(["git", "-C", str(root), *args], text=True, capture_output=True, timeout=timeout)


def verify_merged_pr_base(root: Path, base: str, data: dict, timeout: float,
                          expected_base_sha: str | None = None) -> dict:
    merge_commit = data.get("mergeCommit")
    merge_sha = merge_commit.get("oid") if isinstance(merge_commit, dict) else None
    if not isinstance(merge_sha, str) or len(merge_sha) != 40 or any(
            char not in "0123456789abcdefABCDEF" for char in merge_sha):
        return {"result": "REMOTE_SHA_MISMATCH",
                "reason": "merged PR has no valid merge commit SHA"}

    if expected_base_sha is not None:
        base_ancestor = git(root, "merge-base", "--is-ancestor", expected_base_sha,
                            merge_sha, timeout=timeout)
        if base_ancestor.returncode:
            return {"result": "REMOTE_SHA_MISMATCH",
                    "reason": "the task's recorded integration base is not an ancestor of the PR merge commit"}

    base_ref = f"refs/heads/{base}"
    live_base = git(root, "ls-remote", "--heads", "origin", base_ref, timeout=timeout)
    if live_base.returncode:
        return {"result": "NO_REMOTE_BRANCH",
                "reason": (live_base.stderr or "could not read the live PR base").strip()[:500]}
    rows = live_base.stdout.strip().splitlines()
    if not rows:
        return {"result": "NO_REMOTE_BRANCH", "reason": "the PR base branch is missing remotely"}
    live_sha = rows[0].split()[0]

    fetched = git(root, "fetch", "--quiet", "origin", base, timeout=max(timeout, 15))
    if fetched.returncode:
        return {"result": "NO_REMOTE_BRANCH",
                "reason": (fetched.stderr or "could not fetch the PR base").strip()[:500]}
    tracking_ref = f"refs/remotes/origin/{base}"
    tracked_base = git(root, "rev-parse", tracking_ref, timeout=timeout)
    if tracked_base.returncode or tracked_base.stdout.strip() != live_sha:
        return {"result": "REMOTE_SHA_MISMATCH",
                "reason": "the PR base moved while its merged state was being verified"}
    ancestor = git(root, "merge-base", "--is-ancestor", merge_sha, tracking_ref, timeout=timeout)
    if ancestor.returncode:
        return {"result": "REMOTE_SHA_MISMATCH",
                "reason": "the PR merge commit is not contained in the current base branch"}
    return {"result": "REMOTE_VERIFIED", "merge_commit_sha": merge_sha,
            "merged_base_sha": live_sha}


def run(root: Path, branch: str | None = None, pr: int | None = None,
        timeout: float = 5, base: str = "main",
        expected_base_sha: str | None = None) -> dict:
    root = Path(git(root, "rev-parse", "--show-toplevel", timeout=timeout).stdout.strip() or root)
    if git(root, "rev-parse", "--git-dir", timeout=timeout).returncode != 0:
        return {"result": "NO_REMOTE_BRANCH", "reason": "not a Git repository"}
    url = git(root, "remote", "get-url", "origin", timeout=timeout)
    if url.returncode or url.stdout.strip() not in CANONICAL:
        return {"result": "NO_REMOTE_BRANCH", "reason": "origin is absent or not canonical ClarityLink"}
    current = git(root, "branch", "--show-current", timeout=timeout).stdout.strip()
    branch = branch or current
    if not branch:
        return {"result": "NO_REMOTE_BRANCH", "reason": "detached HEAD"}
    if (not isinstance(base, str) or base.startswith("-") or "@{" in base or base == branch
            or git(root, "check-ref-format", f"refs/heads/{base}", timeout=timeout).returncode != 0):
        return {"result": "NO_REMOTE_BRANCH", "branch": branch,
                "reason": "expected PR base must be a literal branch distinct from the head"}
    if current and current != branch:
        return {"result": "REMOTE_SHA_MISMATCH", "branch": branch, "current_branch": current,
                "reason": "requested branch is not the checked out branch"}
    head = git(root, "rev-parse", "HEAD", timeout=timeout).stdout.strip()
    upstream = git(root, "rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}", timeout=timeout)
    if upstream.returncode or upstream.stdout.strip() != f"origin/{branch}":
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "head": head,
                "reason": "configured upstream is missing or does not match origin/branch"}
    status = git(root, "status", "--porcelain", timeout=timeout).stdout.splitlines()
    source_pending = [line for line in status if not line[3:].startswith(("build/", ".pytest_cache/", "__pycache__/"))]
    remote = git(root, "ls-remote", "--heads", "origin", f"refs/heads/{branch}", timeout=timeout)
    if remote.returncode:
        error = (remote.stderr or "").lower()
        result = "AUTHENTICATION_FAILURE" if "auth" in error or "permission denied" in error else "NO_REMOTE_BRANCH"
        return {"result": result, "branch": branch, "head": head, "reason": remote.stderr.strip()[:500]}
    line = remote.stdout.strip().split()
    if not line:
        return {"result": "NO_REMOTE_BRANCH", "branch": branch, "head": head, "uncommitted_source_count": len(source_pending)}
    remote_sha = line[0]
    if remote_sha != head:
        ancestry = git(root, "merge-base", "--is-ancestor", remote_sha, head, timeout=timeout)
        result = "UNPUSHED_COMMITS" if ancestry.returncode == 0 else "REMOTE_SHA_MISMATCH"
        count = git(root, "rev-list", "--count", f"{remote_sha}..HEAD", timeout=timeout)
        return {"result": result, "branch": branch, "head": head, "remote_sha": remote_sha,
                "unpushed_commit_count": int(count.stdout.strip() or "0"),
                "uncommitted_source_count": len(source_pending)}
    if source_pending:
        return {"result": "LOCAL_CHANGES_PENDING", "branch": branch, "head": head, "remote_sha": remote_sha,
                "uncommitted_source_count": len(source_pending)}
    output = {"result": "REMOTE_VERIFIED", "repository": REPO, "branch": branch, "head": head,
              "remote_sha": remote_sha, "upstream": upstream.stdout.strip() if upstream.returncode == 0 else None,
              "unpushed_commit_count": 0, "uncommitted_source_count": 0, "pr": None}
    if pr:
        gh = subprocess.run(["gh", "pr", "view", str(pr), "-R", REPO, "--json",
                             "url,headRefName,headRefOid,baseRefName,baseRefOid,state,isCrossRepository,mergedAt,mergeCommit"],
                            text=True, capture_output=True, timeout=timeout)
        if gh.returncode:
            output["result"] = "NO_REMOTE_BRANCH"
            output["reason"] = (gh.stderr or "PR lookup failed").strip()[:500]
        else:
            try:
                data = json.loads(gh.stdout)
            except (TypeError, ValueError):
                output["result"] = "NO_REMOTE_BRANCH"
                output["reason"] = "GitHub returned invalid JSON for the pull request"
                return output
            output["pr"] = data
            if (data.get("headRefName") != branch or data.get("headRefOid") != remote_sha
                    or data.get("baseRefName") != base
                    or (expected_base_sha is not None and data.get("state") != "MERGED"
                        and data.get("baseRefOid") != expected_base_sha)
                    or data.get("isCrossRepository") is not False):
                output["result"] = "REMOTE_SHA_MISMATCH"
                output["reason"] = (f"PR must target {base} and match the verified branch name and SHA"
                                    + (f" and base SHA {expected_base_sha}" if expected_base_sha else ""))
            elif data.get("state") == "MERGED":
                merged = verify_merged_pr_base(root, base, data, timeout, expected_base_sha)
                if merged["result"] != "REMOTE_VERIFIED":
                    output["result"] = merged["result"]
                    output["reason"] = merged["reason"]
                else:
                    output.update(merged)
            elif data.get("state") != "OPEN":
                output["result"] = "REMOTE_SHA_MISMATCH"
                output["reason"] = f"PR must be open or merged into {base}"
    return output


def main() -> int:
    p = argparse.ArgumentParser()
    p.add_argument("--repo", type=Path, default=Path.cwd())
    p.add_argument("--branch")
    p.add_argument("--pr", type=int)
    p.add_argument("--base", default="main", help="expected PR base branch; defaults to main")
    p.add_argument("--expected-base-sha", help="require the PR to retain this exact integration-base SHA")
    p.add_argument("--timeout", type=float, default=5)
    p.add_argument("--push-rejected", action="store_true", help="report a failed push attempt")
    p.add_argument("--unsafe-content-blocked", action="store_true", help="report a content safety rejection")
    args = p.parse_args()
    if args.push_rejected:
        result = {"result": "PUSH_REJECTED", "reason": "push was rejected; local state must be preserved"}
        print(json.dumps(result, sort_keys=True))
        return 1
    if args.unsafe_content_blocked:
        result = {"result": "UNSAFE_CONTENT_BLOCKED", "reason": "publication scope failed safety scanning"}
        print(json.dumps(result, sort_keys=True))
        return 1
    try:
        result = run(args.repo, args.branch, args.pr, args.timeout, args.base,
                     args.expected_base_sha)
    except subprocess.TimeoutExpired:
        result = {"result": "NO_REMOTE_BRANCH", "reason": "remote inspection timed out"}
    except OSError as e:
        result = {"result": "NO_REMOTE_BRANCH", "reason": str(e)}
    print(json.dumps(result, sort_keys=True))
    return 0 if result["result"] == "REMOTE_VERIFIED" else 1


if __name__ == "__main__":
    sys.exit(main())
