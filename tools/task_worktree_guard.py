#!/usr/bin/env python3
"""Explicit-scope task transaction guard for ClarityLink Git worktrees.

The guard stores its manifest and reservations in Git's administrative area,
not the source tree. It never stages, commits, pushes, or deletes source files.
"""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import stat

REPO_URLS = {
    "https://github.com/bmreyes25/ClarityLink.git",
    "git@github.com:bmreyes25/ClarityLink.git",
    "ssh://git@github.com/bmreyes25/ClarityLink.git",
}
PRIVATE_PARTS = {
    "captures", "private-captures", "acquisition", "extracted", "decompiled",
    "decompiled-clean", "deodexed", "firmware", "vendor-dumps", "raw-evidence",
    "evidence", "handoff", "private", "private-research", "restricted",
    ".local-backups", ".local-artifacts", "raw-data", "vehicle-data",
}
PRIVATE_SUFFIXES = {
    ".apk", ".dex", ".odex", ".so", ".img", ".bin", ".tar", ".gz", ".zip",
    ".pcap", ".pcapng", ".dump", ".raw", ".keystore", ".jks", ".p12", ".pem",
    ".key", ".mp4", ".mov", ".elf",
}


class GuardError(RuntimeError):
    pass


def guard_run(command: list[str], *, timeout: int = 15) -> subprocess.CompletedProcess:
    try:
        return subprocess.run(command, text=True, capture_output=True, timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        raise GuardError(f"command timed out after {timeout} seconds: {command[0]}") from exc


def git(root: Path, *args: str, check: bool = True) -> str:
    try:
        proc = subprocess.run(["git", "-C", str(root), *args], text=True,
                              capture_output=True, timeout=10)
    except subprocess.TimeoutExpired as exc:
        raise GuardError(f"git {args[0]} timed out after 10 seconds") from exc
    if check and proc.returncode:
        raise GuardError((proc.stderr or proc.stdout).strip() or f"git {args[0]} failed")
    return proc.stdout.strip()


def layout(root: Path) -> tuple[Path, Path]:
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    git_dir = Path(git(root, "rev-parse", "--git-dir"))
    if not git_dir.is_absolute():
        git_dir = (root / git_dir).resolve()
    common = Path(git(root, "rev-parse", "--git-common-dir"))
    if not common.is_absolute():
        common = (root / common).resolve()
    return git_dir / "claritylink-task.json", common / "claritylink-task-scopes"


def porcelain(root: Path) -> list[str]:
    return git(root, "status", "--porcelain=v2", "--untracked-files=all").splitlines()


def changed_paths(root: Path) -> set[str]:
    proc = subprocess.run(["git", "-C", str(root), "status", "--porcelain=v2", "-z",
                           "--untracked-files=all"], capture_output=True, timeout=10)
    if proc.returncode:
        raise GuardError((proc.stderr.decode(errors="replace")).strip())
    records = proc.stdout.decode(errors="surrogateescape").split("\0")
    found: set[str] = set()
    index = 0
    while index < len(records):
        record = records[index]
        index += 1
        if not record:
            continue
        if record.startswith("1 "):
            fields = record.split(" ", 8)
            if len(fields) == 9:
                found.add(fields[8])
        elif record.startswith("u "):
            fields = record.split(" ", 10)
            if len(fields) == 11:
                found.add(fields[10])
        elif record.startswith("2 "):
            fields = record.split(" ", 9)
            if len(fields) == 10:
                found.add(fields[9])
            if index < len(records) and records[index]:
                found.add(records[index])
                index += 1
        elif record.startswith("? "):
            found.add(record[2:])
    return found


def branch_and_owner(root: Path) -> str:
    branch = git(root, "branch", "--show-current")
    if not branch or branch in {"main", "master"}:
        raise GuardError("task work must use an owned feature branch")
    records = git(root, "worktree", "list", "--porcelain").split("\n\n")
    owners = []
    for record in records:
        lines = record.splitlines()
        path = next((line[9:] for line in lines if line.startswith("worktree ")), "")
        ref = next((line[7:] for line in lines if line.startswith("branch ")), "")
        if ref == f"refs/heads/{branch}":
            owners.append(Path(path).resolve())
    if owners != [root.resolve()]:
        raise GuardError("branch ownership is ambiguous; another worktree may own this branch")
    return branch


def canonical_origin(root: Path) -> None:
    if git(root, "remote", "get-url", "origin") not in REPO_URLS:
        raise GuardError("origin is absent or not canonical bmreyes25/ClarityLink")


def validate_paths(root: Path, values: list[str]) -> list[str]:
    if not values:
        raise GuardError("provide one or more exact --file paths")
    result = []
    for value in values:
        rel = Path(value)
        if rel.is_absolute() or ".." in rel.parts or not value or any(x in value for x in "*?[]"):
            raise GuardError(f"invalid scoped path: {value}")
        candidate = root / rel
        cursor = root
        for part in rel.parts:
            cursor = cursor / part
            if cursor.is_symlink():
                raise GuardError(f"symlink paths cannot be reserved for publication: {value}")
        resolved = candidate.resolve()
        if root.resolve() not in resolved.parents:
            raise GuardError(f"path escapes the worktree: {value}")
        if any(part.lower() in PRIVATE_PARTS for part in rel.parts) or rel.suffix.lower() in PRIVATE_SUFFIXES:
            raise GuardError(f"restricted path cannot be reserved for a task: {value}")
        ignored = subprocess.run(["git", "-C", str(root), "check-ignore", "-q", "--", value]).returncode == 0
        if ignored:
            raise GuardError(f"ignored path cannot be reserved for a task: {value}")
        if resolved.exists() and resolved.is_dir():
            raise GuardError(f"scope must name files, not directories: {value}")
        if resolved.is_file() and b"\0" in resolved.read_bytes()[:8192]:
            raise GuardError(f"binary files are not accepted in a source task scope: {value}")
        result.append(rel.as_posix())
    if len(set(result)) != len(result):
        raise GuardError("duplicate scope paths are not allowed")
    return result


def verify_publishable_base(root: Path, branch: str, base: str, base_sha: str) -> None:
    """Require a task base that the approved publisher can publish against.

    Main is the canonical starting point. A stacked task must start from the
    exact head of an open, same-repository PR; a local branch name alone is not
    sufficient evidence that the publisher supports it.
    """
    if base == branch:
        raise GuardError("task base is the task branch itself; choose main or an open PR head")
    if base == "main":
        return
    result = guard_run(["gh", "pr", "list", "-R", "bmreyes25/ClarityLink",
                        "--head", base, "--state", "open", "--json",
                        "headRefName,headRefOid,isCrossRepository"])
    if result.returncode:
        raise GuardError("publication preflight could not verify stacked PR base: " +
                         (result.stderr or result.stdout).strip())
    try:
        rows = json.loads(result.stdout)
    except (TypeError, ValueError) as exc:
        raise GuardError("publication preflight received invalid stacked PR base data") from exc
    if (not isinstance(rows, list) or not any(
            isinstance(row, dict) and row.get("headRefName") == base and
            row.get("headRefOid") == base_sha and row.get("isCrossRepository") is False
            for row in rows)):
        raise GuardError("stacked task base must be the exact head of an open same-repository PR")


def publication_preflight(root: Path, base: str = "main") -> dict:
    """Fail before reservation if this clean branch cannot be published safely."""
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    canonical_origin(root)
    branch = branch_and_owner(root)
    if (not isinstance(base, str) or base.startswith("-") or "@{" in base or
            subprocess.run(["git", "check-ref-format", f"refs/heads/{base}"],
                           capture_output=True).returncode):
        raise GuardError(f"invalid task base branch: {base}")
    if porcelain(root):
        raise GuardError("publication preflight requires a clean worktree; preserve and reconcile changes first")
    git(root, "fetch", "--quiet", "origin", base)
    head = git(root, "rev-parse", "HEAD")
    base_sha = git(root, "rev-parse", f"refs/remotes/origin/{base}")
    if head != base_sha:
        raise GuardError(
            f"publication preflight failed: HEAD {head} is not the fetched origin/{base} {base_sha}; "
            "create a clean continuation from the declared base or use audited legacy recovery"
        )
    verify_publishable_base(root, branch, base, base_sha)
    return {"result": "PUBLICATION_READY", "branch": branch, "base": base,
            "base_sha": base_sha, "starting_sha": head, "status": []}


def published_pr_preflight(root: Path, pr: int) -> dict:
    """Validate a clean, already-published PR head as the next task checkpoint."""
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    canonical_origin(root)
    branch = branch_and_owner(root)
    if not isinstance(pr, int) or pr <= 0:
        raise GuardError("continuation requires a positive existing PR number")
    if porcelain(root):
        raise GuardError("PR continuation requires a clean worktree; preserve and reconcile changes first")

    head = git(root, "rev-parse", "HEAD")
    remote = guard_run(["git", "-C", str(root), "ls-remote", "--heads", "origin",
                        f"refs/heads/{branch}"], timeout=30)
    remote_fields = remote.stdout.strip().split()
    if remote.returncode or len(remote_fields) != 2 or remote_fields[1] != f"refs/heads/{branch}":
        raise GuardError("PR continuation could not verify the live task branch")
    if remote_fields[0] != head:
        raise GuardError("PR continuation requires HEAD to equal the live published branch checkpoint")

    result = guard_run(["gh", "pr", "view", str(pr), "-R", "bmreyes25/ClarityLink",
                        "--json", "headRefName,headRefOid,baseRefName,baseRefOid,state,isCrossRepository"])
    if result.returncode:
        raise GuardError("PR continuation could not read the existing PR: " +
                         (result.stderr or result.stdout).strip())
    try:
        receipt = json.loads(result.stdout)
    except (TypeError, ValueError) as exc:
        raise GuardError("PR continuation received invalid existing PR data") from exc
    if not isinstance(receipt, dict):
        raise GuardError("PR continuation received a non-object existing PR response")
    base = receipt.get("baseRefName")
    base_sha = receipt.get("baseRefOid")
    if (receipt.get("headRefName") != branch or receipt.get("headRefOid") != head or
            receipt.get("state") != "OPEN" or receipt.get("isCrossRepository") is not False):
        raise GuardError("PR continuation requires an open same-repository PR at the exact local branch head")
    if (not isinstance(base, str) or base.startswith("-") or "@{" in base or base == branch or
            subprocess.run(["git", "check-ref-format", f"refs/heads/{base}"],
                           capture_output=True).returncode):
        raise GuardError("PR continuation found an invalid or self-referential integration base")
    if not isinstance(base_sha, str) or not base_sha:
        raise GuardError("PR continuation requires the PR's exact integration-base SHA")

    git(root, "fetch", "--quiet", "origin", base)
    fetched_base_sha = git(root, "rev-parse", f"refs/remotes/origin/{base}")
    if fetched_base_sha != base_sha:
        raise GuardError("PR continuation base SHA differs from the fetched integration-base branch")
    verify_publishable_base(root, branch, base, fetched_base_sha)
    ancestry = guard_run(["git", "-C", str(root), "merge-base", "--is-ancestor",
                          f"refs/remotes/origin/{base}", head], timeout=10)
    if ancestry.returncode:
        raise GuardError("the existing PR integration base is not an ancestor of its published head")
    return {"result": "PUBLISHED_PR_READY", "branch": branch, "base": base,
            "base_sha": fetched_base_sha, "starting_sha": head,
            "published_checkpoint_sha": head, "pull_request": pr, "status": []}


def path_key(value: str) -> str:
    return hashlib.sha256(value.encode()).hexdigest()


@contextmanager
def scope_transaction(lock_dir: Path):
    lock_dir.mkdir(parents=True, exist_ok=True)
    lock_dir.chmod(0o700)
    fd = os.open(lock_dir / ".transaction.lock", os.O_RDWR | os.O_CREAT, 0o600)
    with os.fdopen(fd, "r+") as stream:
        fcntl.flock(stream.fileno(), fcntl.LOCK_EX)
        try:
            yield
        finally:
            fcntl.flock(stream.fileno(), fcntl.LOCK_UN)


@contextmanager
def manifest_transaction(root: Path):
    manifest_file, _lock_dir = layout(root)
    path = manifest_file.with_suffix(".transaction.lock")
    path.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(path, os.O_RDWR | os.O_CREAT, 0o600)
    with os.fdopen(fd, "r+") as stream:
        fcntl.flock(stream.fileno(), fcntl.LOCK_EX)
        try:
            yield
        finally:
            fcntl.flock(stream.fileno(), fcntl.LOCK_UN)


def atomic_manifest_write(file: Path, data: dict) -> None:
    temp = file.with_name(file.name + f".{os.getpid()}.tmp")
    fd = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w") as stream:
        json.dump(data, stream, indent=2, sort_keys=True)
        stream.write("\n")
    temp.replace(file)


def reserve(lock_dir: Path, paths: list[str], owner: dict) -> None:
    with scope_transaction(lock_dir):
        created: list[Path] = []
        try:
            for value in paths:
                lock = lock_dir / path_key(value)
                fd = os.open(lock, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
                with os.fdopen(fd, "w") as stream:
                    json.dump({**owner, "path": value}, stream, sort_keys=True)
                    stream.write("\n")
                created.append(lock)
        except FileExistsError as exc:
            for lock in created:
                lock.unlink(missing_ok=True)
            try:
                holder = json.loads(exc.filename and Path(exc.filename).read_text())
            except Exception:
                holder = {"owner": "unknown; inspect Git metadata before resolving"}
            raise GuardError(f"scope reservation is already held ({holder})") from exc
        except Exception:
            for lock in created:
                lock.unlink(missing_ok=True)
            raise


def manifest(root: Path) -> tuple[Path, Path, dict]:
    file, lock_dir = layout(root)
    if not file.is_file():
        raise GuardError("no active task scope; begin a task with explicit --file paths")
    data = json.loads(file.read_text())
    if not isinstance(data, dict) or not isinstance(data.get("files"), list) or not data["files"]:
        raise GuardError("task manifest is malformed; preserve its reservations for manual inspection")
    if (not isinstance(data.get("worktree"), str) or not isinstance(data.get("branch"), str)
            or not isinstance(data.get("task_id"), str) or not isinstance(data.get("starting_sha"), str)
            or any(not isinstance(path, str) for path in data["files"])):
        raise GuardError("task manifest identity is malformed; preserve its reservations")
    if data["worktree"] != str(Path(git(root, "rev-parse", "--show-toplevel")).resolve()):
        raise GuardError("task manifest belongs to a different worktree; preserve its reservations")
    if data["branch"] != branch_and_owner(Path(data["worktree"])):
        raise GuardError("task manifest belongs to a different branch; preserve its reservations")
    if len(set(data["files"])) != len(data["files"]):
        raise GuardError("task manifest contains duplicate paths; preserve its reservations")
    return file, lock_dir, data


def require_active_task(data: dict) -> None:
    transfer = data.get("transferred_to")
    if data.get("transfer_status") == "TRANSFERRED" and isinstance(transfer, dict):
        raise GuardError(
            "task reservations were transferred by audited recovery "
            f"{transfer.get('transaction_id', 'unknown')} to {transfer.get('task_id', 'unknown')}; "
            "continue in the recorded target worktree"
        )


def task_base_sha(data: dict) -> str | None:
    recorded = data.get("base_sha")
    if isinstance(recorded, str) and recorded:
        return recorded
    # Older begin() manifests were created only when HEAD equaled origin/<base>.
    if data.get("transaction_kind", "initial") == "initial":
        starting = data.get("starting_sha")
        return starting if isinstance(starting, str) and starting else None
    return None


def release_reservations(lock_dir: Path, data: dict, *, allow_missing: bool = False) -> None:
    expected = {"task_id": data["task_id"], "branch": data["branch"],
                "worktree": data["worktree"]}
    with scope_transaction(lock_dir):
        locks: list[Path] = []
        for path in data["files"]:
            lock = lock_dir / path_key(path)
            if not lock.is_file():
                if allow_missing:
                    continue
                raise GuardError(f"scope reservation is missing for {path}; preserve remaining state")
            owner = json.loads(lock.read_text())
            if any(owner.get(key) != value for key, value in expected.items()) or owner.get("path") != path:
                raise GuardError(f"scope reservation ownership mismatch for {path}; preserve remaining state")
            locks.append(lock)
        for lock in locks:
            lock.unlink()



def recover_task(root: Path, task_id: str, archive: str, reason: str) -> dict:
    """Retire an abandoned task reservation only after its work is archived.

    The source worktree and files are never changed. A private Git metadata
    receipt records the archived task manifest, archive hash, observed status,
    operator task, and reason before reservations are released.
    """
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    _operator_file, lock_dir, operator = manifest(root)
    if not task_id or task_id == operator["task_id"]:
        raise GuardError("recovery must name a different task from the active operator task")
    if not reason or not reason.strip():
        raise GuardError("recovery requires a concise reason")
    common = Path(git(root, "rev-parse", "--git-common-dir"))
    if not common.is_absolute():
        common = (root / common).resolve()
    common = common.resolve()
    manifest_files = [common / "claritylink-task.json",
                      *sorted((common / "worktrees").glob("*/claritylink-task.json"))]
    matches = []
    for candidate in manifest_files:
        if candidate.is_symlink() or not candidate.is_file():
            continue
        try:
            data = json.loads(candidate.read_text())
        except (OSError, ValueError):
            continue
        if isinstance(data, dict) and data.get("task_id") == task_id:
            matches.append((candidate, data))
    if len(matches) != 1:
        raise GuardError("recovery requires exactly one matching task manifest")
    task_file, data = matches[0]
    required = ("task_id", "branch", "worktree", "starting_sha", "files")
    if (any(not isinstance(data.get(key), str if key != "files" else list) for key in required)
            or not data["files"] or len(data["files"]) != len(set(data["files"]))
            or any(not isinstance(path, str) for path in data["files"])):
        raise GuardError("recovery task manifest is malformed; preserve its reservations")
    if data.get("transfer_status") == "TRANSFERRED":
        raise GuardError("task reservations are already transferred; use the recorded target")
    target = Path(data["worktree"]).resolve()
    if target == root or not target.is_dir():
        raise GuardError("recovery source must be a different existing worktree")
    if str(target) != data["worktree"] or branch_and_owner(target) != data["branch"]:
        raise GuardError("recovery source worktree or branch ownership is ambiguous")
    target_common = Path(git(target, "rev-parse", "--git-common-dir"))
    if not target_common.is_absolute():
        target_common = (target / target_common).resolve()
    if target_common.resolve() != common:
        raise GuardError("recovery source belongs to a different Git repository")
    archive_input = Path(archive).expanduser()
    if archive_input.is_symlink():
        raise GuardError("recovery archive must not be a symlink")
    archive_path = archive_input.resolve()
    repository_root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    if (not archive_path.is_file() or archive_path.is_symlink()
            or repository_root == archive_path or repository_root in archive_path.parents):
        raise GuardError("recovery archive must be an existing file outside the repository")
    digest = hashlib.sha256()
    with archive_path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    observed_status = porcelain(target)
    receipt_dir = common / "claritylink-task-recovery"
    if receipt_dir.is_symlink():
        raise GuardError("private recovery receipt directory is a symlink")
    receipt_dir.mkdir(mode=0o700, exist_ok=True)
    receipt_dir.chmod(0o700)
    receipt_path = receipt_dir / f"{time.time_ns()}-{hashlib.sha256(task_id.encode()).hexdigest()[:12]}.json"
    receipt = {
        "result": "RECOVERY_PREPARED",
        "task_id": task_id,
        "source_manifest": data,
        "observed_status": observed_status,
        "archive": str(archive_path),
        "archive_sha256": digest.hexdigest(),
        "reason": reason.strip(),
        "operator": {key: operator.get(key) for key in ("task_id", "branch", "worktree")},
        "prepared_at": int(time.time()),
    }
    atomic_manifest_write(receipt_path, receipt)
    try:
        with manifest_transaction(target):
            if json.loads(task_file.read_text()) != data:
                raise GuardError("source task manifest changed during recovery; preserve its reservations")
            release_reservations(lock_dir, data)
            task_file.unlink()
        receipt["result"] = "TASK_RECOVERED"
        receipt["recovered_at"] = int(time.time())
        atomic_manifest_write(receipt_path, receipt)
    except Exception as exc:
        receipt["result"] = "RECOVERY_INCOMPLETE"
        receipt["failure"] = str(exc)
        atomic_manifest_write(receipt_path, receipt)
        raise
    return {"result": "TASK_RECOVERED", "task_id": task_id,
            "archive": str(archive_path), "archive_sha256": digest.hexdigest(),
            "receipt": str(receipt_path), "released_files": data["files"]}

def register_task_scope(root: Path, task: str, files: list[str], *, base: str,
                        starting_sha: str, base_sha: str,
                        continuation_pr: int | None = None,
                        published_checkpoint_sha: str | None = None) -> dict:
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    branch = branch_and_owner(root)
    if git(root, "rev-parse", "HEAD") != starting_sha or porcelain(root):
        raise GuardError("task scope registration requires the verified clean starting checkpoint")
    paths = validate_paths(root, files)
    file, lock_dir = layout(root)
    owner = {"task_id": task, "branch": branch, "worktree": str(root),
             "started_at": int(time.time())}
    data = {**owner, "starting_sha": starting_sha, "base": base,
            "base_sha": base_sha, "transaction_kind": "continuation" if continuation_pr else "initial",
            "files": paths}
    if continuation_pr is not None:
        if published_checkpoint_sha != starting_sha:
            raise GuardError("continuation checkpoint must equal the task's starting SHA")
        data["published_checkpoint_sha"] = published_checkpoint_sha
        data["pull_request"] = continuation_pr
    with manifest_transaction(root):
        temp = file.with_name(file.name + f".{os.getpid()}.tmp")
        fd = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        try:
            with os.fdopen(fd, "w") as stream:
                json.dump(data, stream, indent=2, sort_keys=True)
                stream.write("\n")
            try:
                os.link(temp, file)
            except FileExistsError as exc:
                raise GuardError("this worktree already has an active task manifest") from exc
            reserve(lock_dir, paths, owner)
        except Exception:
            try:
                if file.is_file() and json.loads(file.read_text()) == data:
                    file.unlink()
            except Exception:
                pass
            raise
        finally:
            temp.unlink(missing_ok=True)
    return data


def begin(root: Path, task: str, files: list[str], base: str = "main") -> dict:
    root = Path(git(root, "rev-parse", "--show-toplevel")).resolve()
    if base.startswith("-") or "@{" in base or subprocess.run(
            ["git", "check-ref-format", f"refs/heads/{base}"], capture_output=True).returncode:
        raise GuardError(f"invalid task base branch: {base}")
    readiness = publication_preflight(root, base)
    return register_task_scope(root, task, files, base=base,
                               starting_sha=readiness["starting_sha"],
                               base_sha=readiness.get("base_sha", readiness["starting_sha"]))


def continue_published_pr(root: Path, task: str, files: list[str], pr: int) -> dict:
    """Reserve the next scope from a PR's exact already-published head."""
    readiness = published_pr_preflight(root, pr)
    return register_task_scope(
        root, task, files, base=readiness["base"],
        starting_sha=readiness["starting_sha"], base_sha=readiness["base_sha"],
        continuation_pr=pr,
        published_checkpoint_sha=readiness["published_checkpoint_sha"])


def extend(root: Path, files: list[str]) -> dict:
    with manifest_transaction(root):
        file, lock_dir, data = manifest(root)
        require_active_task(data)
        paths = validate_paths(Path(data["worktree"]), files)
        additions = [path for path in paths if path not in data["files"]]
        if not additions:
            raise GuardError("no new scope paths were provided")
        reserve(lock_dir, additions, {k: data[k] for k in ("task_id", "branch", "worktree", "started_at")})
        data["files"].extend(additions)
        atomic_manifest_write(file, data)
        return data


def bind_pull_request(root: Path, pr: int, base: str) -> dict:
    """Bind a continuation task to its published starting SHA's open stacked PR."""
    with manifest_transaction(root):
        file, _lock_dir, data = manifest(root)
        require_active_task(data)
        root = Path(data["worktree"])
        branch = data["branch"]
        changed = changed_paths(root)
        outside_scope = sorted(changed - set(data["files"]))
        if outside_scope:
            raise GuardError("PR binding found changes outside the task scope: " + ", ".join(outside_scope))
        if (not isinstance(base, str) or base.startswith("-") or "@{" in base or base == branch
                or subprocess.run(["git", "check-ref-format", f"refs/heads/{base}"],
                                  capture_output=True).returncode):
            raise GuardError("PR target base must be a literal branch distinct from the task branch")
        if data.get("base") is not None and data.get("base") != base:
            raise GuardError("PR base differs from the integration base recorded at task start")
        head = git(root, "rev-parse", "HEAD")
        if head != data["starting_sha"]:
            raise GuardError("PR binding must happen before task edits at the recorded starting SHA")
        remote = guard_run(["git", "-C", str(root), "ls-remote", "--heads", "origin",
                            f"refs/heads/{branch}"])
        remote_sha = remote.stdout.split()[0] if remote.returncode == 0 and remote.stdout.split() else ""
        if remote.returncode or remote_sha != head:
            raise GuardError("PR binding requires the recorded starting SHA to match the live branch")
        result = guard_run(["gh", "pr", "view", str(pr), "-R", "bmreyes25/ClarityLink",
                            "--json", "headRefName,headRefOid,baseRefName,state,isCrossRepository"])
        if result.returncode:
            raise GuardError("PR binding could not read the remote publication receipt: "
                             + (result.stderr or result.stdout).strip())
        try:
            receipt = json.loads(result.stdout)
        except (TypeError, ValueError) as exc:
            raise GuardError("PR binding could not parse the remote publication receipt") from exc
        if (result.returncode or not isinstance(receipt, dict)
                or receipt.get("headRefName") != branch
                or receipt.get("headRefOid") != head or receipt.get("baseRefName") != base
                or receipt.get("state") != "OPEN" or receipt.get("isCrossRepository") is not False):
            raise GuardError("PR binding requires an open PR matching the exact live task head and base")
        if base != "main":
            base_pr = guard_run(["gh", "pr", "list", "-R", "bmreyes25/ClarityLink",
                                 "--head", base, "--state", "open", "--json",
                                 "headRefName,isCrossRepository"])
            if base_pr.returncode:
                raise GuardError("PR binding could not inspect the stacked base PR: "
                                 + (base_pr.stderr or base_pr.stdout).strip())
            try:
                base_rows = json.loads(base_pr.stdout)
            except (TypeError, ValueError) as exc:
                raise GuardError("PR binding could not inspect the stacked base PR") from exc
            if (base_pr.returncode or not isinstance(base_rows, list)
                    or not any(isinstance(row, dict) and row.get("headRefName") == base
                               and row.get("isCrossRepository") is False
                               for row in base_rows)):
                raise GuardError("a stacked task base must itself be the head of an open PR")
        try:
            git(root, "fetch", "--quiet", "origin", base)
            base_sha = git(root, "rev-parse", f"refs/remotes/origin/{base}")
            recorded_base_sha = data.get("base_sha")
            if recorded_base_sha and base_sha != recorded_base_sha:
                raise GuardError("PR integration-base SHA changed after task reservation")
            ancestry = guard_run(["git", "-C", str(root), "merge-base", "--is-ancestor",
                                  f"refs/remotes/origin/{base}", head], timeout=10)
        except subprocess.TimeoutExpired as exc:
            raise GuardError("base fetch or ancestry verification timed out") from exc
        if ancestry.returncode:
            raise GuardError("the live PR base is not an ancestor of the task branch")
        updated = {**data, "base": base, "base_sha": base_sha, "pull_request": pr}
        atomic_manifest_write(file, updated)
        return updated


def classify(root: Path) -> dict:
    file, _lock_dir, data = manifest(root)
    if data.get("transfer_status") == "TRANSFERRED":
        transfer = data.get("transferred_to", {})
        return {"result": "TASK_TRANSFERRED", "manifest": str(file),
                "task_id": data["task_id"], "branch": data["branch"],
                "worktree": data["worktree"], "scope": data["files"],
                "transferred_to": transfer, "status": [], "scoped_pending": [],
                "outside_scope": []}
    status = porcelain(root)
    owned = set(data["files"])
    changed = changed_paths(Path(data["worktree"]))
    return {"manifest": str(file), "task_id": data["task_id"], "branch": data["branch"],
            "transaction_kind": data.get("transaction_kind", "initial"),
            "base": data.get("base"), "base_sha": task_base_sha(data),
            "published_checkpoint_sha": data.get("published_checkpoint_sha"),
            "starting_sha": data.get("starting_sha"),
            "pull_request": data.get("pull_request"),
            "worktree": data["worktree"], "status": status,
            "scoped_pending": sorted(changed & owned), "outside_scope": sorted(changed - owned),
            "scope": data["files"]}


def finish(root: Path, pr: int, base: str | None = None) -> dict:
    with manifest_transaction(root):
        file, lock_dir, data = manifest(root)
        require_active_task(data)
        expected_base = data.get("base", "main")
        if (not isinstance(expected_base, str) or expected_base.startswith("-") or "@{" in expected_base
                or expected_base == data["branch"]
                or subprocess.run(["git", "check-ref-format", f"refs/heads/{expected_base}"],
                                  capture_output=True).returncode):
            raise GuardError("task manifest base branch is invalid; preserve its scope reservation")
        if base is not None and base != expected_base:
            raise GuardError(f"finish base {base} differs from task manifest base {expected_base}")
        base = expected_base
        state = classify(root)
        if state["status"]:
            raise GuardError("task completion requires a clean worktree; status=" + json.dumps(state["status"]))
        verify_command = [sys.executable, str(Path(__file__).with_name("verify_remote_publication.py")),
                          "--repo", str(root), "--pr", str(pr), "--base", base]
        expected_base_sha = task_base_sha(data)
        if expected_base_sha:
            verify_command.extend(("--expected-base-sha", expected_base_sha))
        try:
            result = subprocess.run(verify_command,
                                    text=True, capture_output=True, timeout=15)
        except subprocess.TimeoutExpired as exc:
            raise GuardError("remote verification timed out; preserve task scope reservations") from exc
        try:
            receipt = json.loads(result.stdout)
        except ValueError:
            receipt = {"result": "VERIFY_FAILED", "reason": result.stderr[-500:]}
        if result.returncode or receipt.get("result") != "REMOTE_VERIFIED":
            raise GuardError("remote branch/PR is not verified; scope remains reserved: " + json.dumps(receipt))
        recovered = data.get("recovered_from")
        if recovered:
            finalize_recovery(root, data, recovered, receipt, pr)
        release_reservations(lock_dir, data, allow_missing=bool(data.get("recovered_from")))
        file.unlink()
        return {"result": "TASK_COMPLETE", "task_id": data["task_id"], "branch": data["branch"],
                "head": receipt.get("head"), "pr": receipt.get("pr")}


def finalize_recovery(root: Path, manifest_data: dict, recovered: dict,
                      publication: dict, pr_number: int) -> None:
    """Record exact remote publication before releasing a recovered task's scope."""
    transaction_id = recovered.get("transaction_id")
    try:
        import uuid
        if str(uuid.UUID(transaction_id)) != transaction_id:
            raise ValueError("non-canonical transaction ID")
    except (ValueError, TypeError, AttributeError) as exc:
        raise GuardError("recovered task has an invalid transaction ID; scope remains reserved") from exc
    common = Path(git(root, "rev-parse", "--git-common-dir"))
    if not common.is_absolute():
        common = (root / common).resolve()
    store = common / "claritylink-legacy-recovery"
    transaction = store / transaction_id
    try:
        store_info = store.lstat()
    except OSError as exc:
        raise GuardError("recovery publication store is missing or unsafe; scope remains reserved") from exc
    if (stat.S_ISLNK(store_info.st_mode) or not stat.S_ISDIR(store_info.st_mode)
            or store_info.st_uid != os.getuid() or stat.S_IMODE(store_info.st_mode) & 0o077):
        raise GuardError("recovery publication store must be a private owned directory; scope remains reserved")
    state_path = transaction / "state.json"
    receipt_path = transaction / "receipt.json"
    for path in (transaction, state_path, receipt_path):
        if path.is_symlink() or not path.exists():
            raise GuardError("recovery publication receipt is missing or unsafe; scope remains reserved")
    if transaction.resolve(strict=True).parent != store.resolve(strict=True):
        raise GuardError("recovery transaction escaped its private store; scope remains reserved")
    info = transaction.stat()
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o077:
        raise GuardError("recovery publication store is not private and owned; scope remains reserved")
    def read_private_file(path: Path) -> bytes:
        flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0)
        fd = os.open(path, flags)
        with os.fdopen(fd, "rb") as stream:
            file_info = os.fstat(stream.fileno())
            if (not stat.S_ISREG(file_info.st_mode) or file_info.st_uid != os.getuid()
                    or stat.S_IMODE(file_info.st_mode) & 0o077 or file_info.st_nlink != 1):
                raise GuardError("recovery publication files must be private, singly linked regular files; "
                                 "scope remains reserved")
            return stream.read()

    receipt_bytes = read_private_file(receipt_path)
    receipt_hash = hashlib.sha256(receipt_bytes).hexdigest()
    try:
        provenance = json.loads(receipt_bytes)
        state = json.loads(read_private_file(state_path))
    except (OSError, ValueError) as exc:
        raise GuardError("recovery publication receipt is unreadable; scope remains reserved") from exc
    prior_state = state.get("state")
    already_published = prior_state == "PUBLICATION_VERIFIED"
    if (state.get("receipt_sha256") != receipt_hash or prior_state not in {"TRANSFERRED", "PUBLICATION_VERIFIED"}
            or provenance.get("transaction_id") != transaction_id
            or provenance.get("target_task_id") != manifest_data.get("task_id")
            or provenance.get("target_branch") != manifest_data.get("branch")
            or provenance.get("target_worktree") != str(root.resolve())
            or publication.get("head") != publication.get("remote_sha")
            or publication.get("branch") != manifest_data.get("branch")
            or publication.get("pr", {}).get("baseRefName") != manifest_data.get("base")
            or publication.get("pr", {}).get("url") is None
            or publication.get("pr", {}).get("number") not in (None, pr_number)):
        raise GuardError("recovery publication does not match its exact prepared transaction; scope remains reserved")
    expected_publication = {"published_head": publication["head"], "remote_sha": publication["remote_sha"],
                            "pull_request": publication["pr"]["url"], "pull_request_number": pr_number,
                            "pull_request_base": manifest_data["base"]}
    if already_published and any(state.get(key) != value for key, value in expected_publication.items()):
        raise GuardError("recorded recovery publication differs from the reverified remote result; "
                         "scope remains reserved")
    state.update({"state": "PUBLICATION_VERIFIED", "published_at": int(time.time()),
                  **expected_publication})
    temp = state_path.with_name(f"state.json.finish.{os.getpid()}.{uuid.uuid4().hex}.tmp")
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
    fd = os.open(temp, flags, 0o600)
    try:
        with os.fdopen(fd, "w") as stream:
            json.dump(state, stream, sort_keys=True)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temp, state_path)
        directory_fd = os.open(transaction, os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
        try:
            os.fsync(directory_fd)
        finally:
            os.close(directory_fd)
    except Exception:
        try:
            temp.unlink()
        except FileNotFoundError:
            pass
        raise


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("begin", "continue-pr", "extend", "bind-pr", "status", "finish", "recover", "preflight", "postflight"))
    parser.add_argument("--repo", type=Path, default=Path.cwd())
    parser.add_argument("--task")
    parser.add_argument("--file", action="append", default=[])
    parser.add_argument("--pr", type=int)
    parser.add_argument("--base", help="integration base; defaults to main on begin and task manifest on finish; continue-pr derives it from the existing PR")
    parser.add_argument("--archive", help="verified private archive file required by recover")
    parser.add_argument("--reason", help="owner-authorized reason required by recover")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        root = Path(git(args.repo, "rev-parse", "--show-toplevel")).resolve()
        if args.command == "begin":
            if not args.task:
                raise GuardError("begin requires --task")
            data = begin(root, args.task, args.file, args.base or "main")
            result = {"result": "TASK_STARTED", **data}
        elif args.command == "continue-pr":
            if not args.task or not args.pr:
                raise GuardError("continue-pr requires --task and --pr")
            if args.base is not None:
                raise GuardError("continue-pr derives the integration base from the verified PR; do not pass --base")
            data = continue_published_pr(root, args.task, args.file, args.pr)
            result = {"result": "TASK_CONTINUED", **data}
        elif args.command == "extend":
            result = {"result": "SCOPE_EXTENDED", **extend(root, args.file)}
        elif args.command == "bind-pr":
            if not args.pr or not args.base:
                raise GuardError("bind-pr requires --pr and --base")
            result = {"result": "TASK_BOUND_TO_PR", **bind_pull_request(root, args.pr, args.base)}
        elif args.command == "recover":
            if not args.task or not args.archive or not args.reason:
                raise GuardError("recover requires --task, --archive, and --reason")
            result = recover_task(root, args.task, str(args.archive), args.reason)
        elif args.command in ("status", "postflight"):
            try:
                result = {"result": "TASK_STATUS", **classify(root)}
            except GuardError as exc:
                if args.command == "postflight" and "no active task scope" in str(exc):
                    result = {"result": "NO_ACTIVE_TASK", "status": porcelain(root)}
                else:
                    raise
        elif args.command == "preflight":
            result = publication_preflight(root, args.base or "main")
        else:
            if not args.pr:
                raise GuardError("finish requires --pr for live remote and PR verification")
            result = finish(root, args.pr, args.base)
        if args.command == "postflight" and result.get("result") == "TASK_STATUS":
            if not result.get("status"):
                result["next_step"] = "run tools/task_worktree_guard.py finish --pr <open-pr-number> after the published branch and PR SHA verify"
            else:
                result["next_step"] = "review every listed path; publish the explicit reviewed scope or preserve and resolve it"
        print(json.dumps(result, sort_keys=True) if args.json else json.dumps(result, indent=2, sort_keys=True))
        if args.command == "postflight" and result.get("result") == "TASK_STATUS":
            return 1
        return 0
    except (GuardError, OSError, subprocess.SubprocessError, ValueError) as exc:
        error = {"result": "BLOCKED", "reason": str(exc)}
        print(json.dumps(error, sort_keys=True) if args.json else json.dumps(error, indent=2), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
