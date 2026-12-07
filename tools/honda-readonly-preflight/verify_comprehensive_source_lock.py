"""Verify the proposal-only comprehensive campaign profile and source pins."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from typing import Any

from validate_comprehensive_proposal import validate_proposal

CAMPAIGN_ID = "CL-HONDA-RUNTIME-EVIDENCE-FOLLOWUP-20261031"
BASE_MAIN_COMMIT = "0136ac241d94e1ebb1cc4403c07fd480728b47d6"
REQUIREMENTS_BASELINE = "CL-HONDA-RUNTIME-EVIDENCE-20261030"
SCHEMA_V1 = "claritylink-comprehensive-source-lock-v1"
SCHEMA_V2 = "claritylink-comprehensive-source-lock-v2"
SUPERSEDED_LOCK_SHA256 = "0faa685a5b84734876a873f1a6ad6693647c500288b4d24c84fe638ae5d240b6"
AGENTS_POLICY_PREFIX_BYTES = 4621
AGENTS_POLICY_PREFIX_SHA256 = "3bdbedfee1fe9c46022d272f54f8f40a7e4b5879c03dc12ea9b1342994cc3040"
AGENTS_WORKFLOW_APPENDIX_MARKER = b"\n## Engineering direction and GitHub task lifecycle\n"
PROFILE_PATH = "docs/diagnostics/comprehensive-campaign-proposal.json"
REQUIRED_SOURCE_PATHS = frozenset({
    "AGENTS.md", "docs/safety/vehicle-testing.md",
    "docs/safety/experiment-risk-levels.md",
    "docs/security/vehicle-safety-gates.md", "docs/security/single-owner-cp-review-policy.md",
    "docs/development/cl-honda-comprehensive-readiness.json",
    "docs/development/cl-honda-comprehensive-runbook.md",
    "tools/honda-readonly-preflight/README.md",
    "tools/honda-readonly-preflight/campaign_source_hashes.json",
    "docs/diagnostics/comprehensive-runtime-campaign.md",
    "docs/diagnostics/evidence-coverage.json",
    "tools/honda-readonly-preflight/display_compare.py",
    "tools/honda-readonly-preflight/evidence_coverage.py",
    "tools/honda-readonly-preflight/verify_comprehensive_source_lock.py",
    "tools/honda-readonly-preflight/comprehensive_controller.py",
    "tools/honda-readonly-preflight/comprehensive_replay.py",
    "tools/honda-readonly-preflight/validate_review_artifacts.py",
    "docs/diagnostics/comprehensive-authorization-template.json",
    "tools/honda-readonly-preflight/validate_comprehensive_proposal.py",
    "tests/honda/test_campaign_runner.py", "tests/honda/test_display_compare.py",
    "tests/honda/test_evidence_coverage.py", "tests/honda/test_comprehensive_source_lock.py",
    "tests/honda/test_comprehensive_proposal.py",
    "tests/honda/test_validate_comprehensive_proposal.py",
    "tests/honda/test_comprehensive_controller.py",
    "tests/honda/test_validate_review_artifacts.py",
    "tools/honda-readonly-preflight/campaign_runner.py",
    "tools/honda-readonly-preflight/collector.py", "tools/honda-readonly-preflight/parsers.py",
    "tools/honda-readonly-preflight/analyze.py", "tools/honda-readonly-preflight/session.py",
    "tools/honda-readonly-preflight/privileged.py",
})


def verify_lock(root: Path, lock_path: Path, *, verify_git_ancestry: bool = True) -> dict[str, Any]:
    root = root.resolve(strict=True)
    lock = json.loads(lock_path.read_text(encoding="utf-8"))
    validate_source_lock_generation(lock)
    if not isinstance(lock, dict):
        raise ValueError("unsupported comprehensive source-lock schema")
    if lock.get("live_execution_enabled") is not False:
        raise ValueError("proposal source lock must not enable live execution")
    if lock.get("campaign_id") != CAMPAIGN_ID:
        raise ValueError("campaign id does not match the reviewed follow-up scope")
    if lock.get("requirements_baseline") != REQUIREMENTS_BASELINE:
        raise ValueError("requirements baseline does not match the approved source")
    if lock.get("base_main_commit") != BASE_MAIN_COMMIT:
        raise ValueError("base main commit does not match the approved source baseline")
    if verify_git_ancestry:
        try:
            result = subprocess.run(
                ["git", "-C", str(root), "merge-base", "--is-ancestor", BASE_MAIN_COMMIT, "HEAD"],
                capture_output=True, text=True, check=False, timeout=5,
            )
        except (OSError, subprocess.TimeoutExpired) as error:
            raise ValueError("cannot verify approved base ancestry") from error
        if result.returncode != 0:
            raise ValueError("approved main commit is not an ancestor of this checkout")
    profile = lock.get("profile")
    if not isinstance(profile, dict):
        raise ValueError("profile pin must be an object")
    profile_path = _safe_file(root, profile.get("path"))
    if profile.get("path") != PROFILE_PATH:
        raise ValueError("profile path does not match the fixed proposal path")
    profile_hash = profile.get("sha256")
    _verify_digest(profile_path, profile_hash)
    profile_data = json.loads(profile_path.read_text(encoding="utf-8"))
    try:
        validate_proposal(profile_data)
    except (ValueError, TypeError, AttributeError, KeyError) as error:
        raise ValueError("profile content does not match the validated non-executable campaign scope") from error
    manifest_hash = command_manifest_sha256(profile_data)
    if lock.get("command_manifest_sha256") != manifest_hash:
        raise ValueError("fixed command manifest digest does not match the reviewed proposal")
    sources = lock.get("sources")
    if not isinstance(sources, dict) or not sources:
        raise ValueError("source pins must be a non-empty object")
    if set(sources) != REQUIRED_SOURCE_PATHS:
        raise ValueError("source lock path set differs from the fixed reviewed scope")
    verified = verify_current_sources(root, lock)
    return {
        "campaign_id": lock.get("campaign_id"),
        "profile_sha256": profile_hash,
        "command_manifest_sha256": manifest_hash,
        "verified_source_count": len(verified),
        "source_hashes": verified,
        "source_hash_semantics": ("AGENTS.md is pinned through its historical policy prefix; "
                                  "workflow appendix is not a vehicle authorization input"
                                  if lock["schema"] == SCHEMA_V2 else "all sources are exact-content pins"),
        "live_execution_enabled": False,
    }


def validate_source_lock_generation(lock: Any) -> None:
    """Validate versioned provenance without reinterpreting historical v1 locks."""
    if not isinstance(lock, dict):
        raise ValueError("unsupported comprehensive source-lock schema")
    schema = lock.get("schema")
    if schema == SCHEMA_V1:
        if "supersedes" in lock or "agents_policy_prefix" in lock:
            raise ValueError("historical v1 source lock cannot contain v2 semantics")
        return
    if schema != SCHEMA_V2:
        raise ValueError("unsupported comprehensive source-lock schema")
    if lock.get("supersedes") != {
        "schema": SCHEMA_V1,
        "source_lock_sha256": SUPERSEDED_LOCK_SHA256,
    }:
        raise ValueError("v2 source lock does not preserve the exact historical v1 lock")
    if lock.get("agents_policy_prefix") != {
        "path": "AGENTS.md",
        "byte_length": AGENTS_POLICY_PREFIX_BYTES,
        "sha256": AGENTS_POLICY_PREFIX_SHA256,
        "appendix_marker": AGENTS_WORKFLOW_APPENDIX_MARKER.decode("ascii").lstrip("\n").rstrip("\n"),
    }:
        raise ValueError("AGENTS policy-prefix boundary differs from the reviewed historical source")


def verify_source_bytes(relative: str, content: bytes, expected: Any,
                        lock: dict[str, Any]) -> str:
    """Verify one pinned source, allowing only the v2 workflow appendix after the frozen policy."""
    validate_source_lock_generation(lock)
    if lock["schema"] == SCHEMA_V2 and relative == "AGENTS.md":
        if expected != AGENTS_POLICY_PREFIX_SHA256:
            raise ValueError("AGENTS policy prefix digest differs from historical evidence")
        if len(content) < AGENTS_POLICY_PREFIX_BYTES:
            raise ValueError("SHA-256 mismatch: AGENTS.md")
        prefix = content[:AGENTS_POLICY_PREFIX_BYTES]
        if hashlib.sha256(prefix).hexdigest() != AGENTS_POLICY_PREFIX_SHA256:
            raise ValueError("SHA-256 mismatch: AGENTS.md")
        if not content[AGENTS_POLICY_PREFIX_BYTES:].startswith(AGENTS_WORKFLOW_APPENDIX_MARKER):
            raise ValueError("AGENTS workflow appendix marker mismatch")
        # Keep the historical policy digest in authorization receipts. Routine
        # workflow text appended after the explicit boundary is not an input to
        # this vehicle experiment and cannot change the locked safety policy.
        return AGENTS_POLICY_PREFIX_SHA256
    _verify_digest_bytes(relative, content, expected)
    return str(expected)


def verify_current_sources(root: Path, lock: dict[str, Any]) -> dict[str, str]:
    """Verify the exact source set using the semantics of its recorded schema."""
    validate_source_lock_generation(lock)
    sources = lock.get("sources")
    if not isinstance(sources, dict) or not sources:
        raise ValueError("source pins must be a non-empty object")
    if set(sources) != REQUIRED_SOURCE_PATHS:
        raise ValueError("source lock path set differs from the fixed reviewed scope")
    verified: dict[str, str] = {}
    for relative, digest in sorted(sources.items()):
        source_path = _safe_file(root, relative)
        verified[relative] = verify_source_bytes(relative, source_path.read_bytes(), digest, lock)
    return verified


def command_manifest_sha256(profile: dict[str, Any]) -> str:
    fields = {
        "phase0_baseline_safety_identity": "commands",
        "phase1_ordinary_adb_capability": "commands",
        "phase2_existing_root_supersu_review": "live_argv",
        "phase3_jmcs_maps_libraries_fd_socket_ownership": "live_argv",
        "phase4_three_state_carplay": "commands",
        "phase7_recovery_restoration": "commands",
    }
    rows = []
    for phase in profile.get("phases", []):
        field = fields.get(phase.get("id"))
        if field is None:
            raise ValueError("campaign phase has no fixed command-manifest field")
        for command in phase.get(field, []):
            argv = [str(item).replace("<private-approved-serial>", "EXACT_APPROVED_SERIAL")
                    .replace("<verified-jmcs-pid>", "1234") for item in command]
            rows.append([phase.get("id"), argv, phase.get("per_command_timeout_seconds"),
                         phase.get("per_command_output_limit_bytes")])
    return hashlib.sha256(json.dumps(rows, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def _safe_file(root: Path, relative: Any) -> Path:
    if not isinstance(relative, str) or not relative:
        raise ValueError("source path must be a non-empty relative string")
    path = Path(relative)
    if path.is_absolute() or ".." in path.parts or path.as_posix() != relative:
        raise ValueError(f"unsafe source path: {relative}")
    candidate = root / path
    if candidate.is_symlink():
        raise ValueError(f"source path must not be a symlink: {relative}")
    resolved = candidate.resolve(strict=True)
    if root not in resolved.parents or not resolved.is_file():
        raise ValueError(f"source path is not a regular repository file: {relative}")
    return resolved


def _verify_digest(path: Path, expected: Any) -> None:
    if not isinstance(expected, str) or not re.fullmatch(r"[0-9a-f]{64}", expected):
        raise ValueError(f"invalid SHA-256 pin for {path.name}")
    _verify_digest_bytes(path.as_posix(), path.read_bytes(), expected)


def _verify_digest_bytes(label: str, content: bytes, expected: Any) -> None:
    if not isinstance(expected, str) or not re.fullmatch(r"[0-9a-f]{64}", expected):
        raise ValueError(f"invalid SHA-256 pin for {Path(label).name}")
    actual = hashlib.sha256(content).hexdigest()
    if actual != expected:
        raise ValueError(f"SHA-256 mismatch: {Path(label).name}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lock", type=Path)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    args = parser.parse_args()
    try:
        result = verify_lock(args.root, args.lock)
    except (OSError, json.JSONDecodeError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
