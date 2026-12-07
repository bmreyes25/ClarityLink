import hashlib
import json
from pathlib import Path
import subprocess
import sys

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "honda-readonly-preflight"))

import verify_comprehensive_source_lock as verifier
import comprehensive_controller as controller
import comprehensive_replay as replay


def make_lock(tmp_path: Path, *, schema: str = verifier.SCHEMA_V2) -> tuple[Path, Path]:
    sources = {}
    for relative in verifier.REQUIRED_SOURCE_PATHS:
        source = tmp_path / relative
        source.parent.mkdir(parents=True, exist_ok=True)
        if relative == "AGENTS.md":
            policy_prefix = (ROOT / "AGENTS.md").read_bytes()[:verifier.AGENTS_POLICY_PREFIX_BYTES]
            suffix = (verifier.AGENTS_WORKFLOW_APPENDIX_MARKER + b"\nFixture workflow note.\n"
                      if schema == verifier.SCHEMA_V2 else b"")
            source.write_bytes(policy_prefix + suffix)
        else:
            source.write_text("pass\n")
        sources[relative] = (verifier.AGENTS_POLICY_PREFIX_SHA256
                             if relative == "AGENTS.md" and schema == verifier.SCHEMA_V2
                             else hashlib.sha256(source.read_bytes()).hexdigest())
    profile = tmp_path / verifier.PROFILE_PATH
    profile.parent.mkdir(parents=True, exist_ok=True)
    profile.write_bytes((ROOT / verifier.PROFILE_PATH).read_bytes())
    lock = tmp_path / "lock.json"
    payload = {
        "schema": schema,
        "campaign_id": "CL-HONDA-RUNTIME-EVIDENCE-FOLLOWUP-20261031",
        "base_main_commit": "0136ac241d94e1ebb1cc4403c07fd480728b47d6",
        "requirements_baseline": verifier.REQUIREMENTS_BASELINE,
        "live_execution_enabled": False,
        "profile": {"path": verifier.PROFILE_PATH, "sha256": hashlib.sha256(profile.read_bytes()).hexdigest()},
        "command_manifest_sha256": verifier.command_manifest_sha256(json.loads(profile.read_text())),
        "sources": sources,
    }
    if schema == verifier.SCHEMA_V2:
        payload["supersedes"] = {
            "schema": verifier.SCHEMA_V1,
            "source_lock_sha256": verifier.SUPERSEDED_LOCK_SHA256,
        }
        payload["agents_policy_prefix"] = {
            "path": "AGENTS.md",
            "byte_length": verifier.AGENTS_POLICY_PREFIX_BYTES,
            "sha256": verifier.AGENTS_POLICY_PREFIX_SHA256,
            "appendix_marker": verifier.AGENTS_WORKFLOW_APPENDIX_MARKER.decode("ascii").lstrip("\n").rstrip("\n"),
        }
    lock.write_text(json.dumps(payload))
    return lock, tmp_path / "AGENTS.md"


def test_source_and_profile_hashes_are_verified(tmp_path):
    lock, _ = make_lock(tmp_path)
    result = verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)
    assert result["verified_source_count"] == len(verifier.REQUIRED_SOURCE_PATHS)
    assert result["live_execution_enabled"] is False


def test_routine_workflow_appendix_does_not_change_the_historical_policy_pin(tmp_path):
    lock, agents = make_lock(tmp_path)
    policy_prefix = agents.read_bytes()[:verifier.AGENTS_POLICY_PREFIX_BYTES]
    agents.write_bytes(policy_prefix + verifier.AGENTS_WORKFLOW_APPENDIX_MARKER +
                       b"\nRoutine engineering workflow update.\n")
    result = verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)
    assert result["source_hashes"]["AGENTS.md"] == verifier.AGENTS_POLICY_PREFIX_SHA256
    assert result["live_execution_enabled"] is False
    assert "not a vehicle authorization input" in result["source_hash_semantics"]


def test_controller_authorization_pins_use_the_frozen_policy_prefix():
    pins = controller.pins()
    assert pins["source_file_count"] == str(len(verifier.REQUIRED_SOURCE_PATHS))
    assert controller.PROPOSAL_LIVE_EXECUTION_ENABLED is False


def test_vehicle_policy_prefix_change_is_rejected(tmp_path):
    lock, agents = make_lock(tmp_path)
    content = bytearray(agents.read_bytes())
    content[100] ^= 1
    agents.write_bytes(bytes(content) + verifier.AGENTS_WORKFLOW_APPENDIX_MARKER + b"\nWorkflow.\n")
    with pytest.raises(ValueError, match="SHA-256 mismatch: AGENTS.md"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_historical_v1_lock_remains_an_exact_full_file_pin(tmp_path):
    lock, agents = make_lock(tmp_path, schema=verifier.SCHEMA_V1)
    agents.write_bytes(agents.read_bytes() + verifier.AGENTS_WORKFLOW_APPENDIX_MARKER + b"\nWorkflow.\n")
    with pytest.raises(ValueError, match="SHA-256 mismatch: AGENTS.md"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_v2_lock_must_name_the_unchanged_historical_lock(tmp_path):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    data["supersedes"]["source_lock_sha256"] = "0" * 64
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="does not preserve the exact historical v1 lock"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_replay_accepts_only_workflow_text_after_the_pinned_policy_prefix(tmp_path, monkeypatch):
    agents = ((ROOT / "AGENTS.md").read_bytes()[:verifier.AGENTS_POLICY_PREFIX_BYTES]
              + verifier.AGENTS_WORKFLOW_APPENDIX_MARKER + b"\nOffline workflow note.\n")
    sources = {}
    for relative in verifier.REQUIRED_SOURCE_PATHS:
        content = agents if relative == "AGENTS.md" else b"pass\n"
        source = tmp_path / relative
        source.parent.mkdir(parents=True, exist_ok=True)
        source.write_bytes(content)
        sources[relative] = (verifier.AGENTS_POLICY_PREFIX_SHA256 if relative == "AGENTS.md"
                             else hashlib.sha256(content).hexdigest())
    lock = {
        "schema": verifier.SCHEMA_V2,
        "campaign_id": verifier.CAMPAIGN_ID,
        "command_manifest_sha256": "a" * 64,
        "sources": sources,
        "supersedes": {"schema": verifier.SCHEMA_V1,
                       "source_lock_sha256": verifier.SUPERSEDED_LOCK_SHA256},
        "agents_policy_prefix": {
            "path": "AGENTS.md",
            "byte_length": verifier.AGENTS_POLICY_PREFIX_BYTES,
            "sha256": verifier.AGENTS_POLICY_PREFIX_SHA256,
            "appendix_marker": verifier.AGENTS_WORKFLOW_APPENDIX_MARKER.decode("ascii").lstrip("\n").rstrip("\n"),
        },
    }
    monkeypatch.setattr(replay, "ROOT", tmp_path)
    subprocess.run(["git", "init", "-q", str(tmp_path)], check=True)
    subprocess.run(["git", "-C", str(tmp_path), "config", "user.name", "Source Lock Test"], check=True)
    subprocess.run(["git", "-C", str(tmp_path), "config", "user.email", "source-lock-test@example.invalid"], check=True)
    subprocess.run(["git", "-C", str(tmp_path), "add", "-A"], check=True)
    subprocess.run(["git", "-C", str(tmp_path), "commit", "-qm", "capture source lock test fixture"], check=True)
    capture_commit = subprocess.check_output(["git", "-C", str(tmp_path), "rev-parse", "HEAD"], text=True).strip()
    replay._verify_source_revision(
        tmp_path, lock, {"command_manifest_sha256": "a" * 64}, capture_commit)


def test_repository_comprehensive_profile_and_sources_match_pins():
    lock = ROOT / "docs/diagnostics/comprehensive-source-lock.json"
    result = verifier.verify_lock(ROOT, lock)
    assert result["campaign_id"] == "CL-HONDA-RUNTIME-EVIDENCE-FOLLOWUP-20261031"
    assert result["verified_source_count"] == len(verifier.REQUIRED_SOURCE_PATHS)
    assert result["live_execution_enabled"] is False


def test_lock_cannot_drop_a_required_policy_file(tmp_path):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    data["sources"].pop("AGENTS.md")
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="fixed reviewed scope"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_source_change_fails_hash_lock(tmp_path):
    lock, source = make_lock(tmp_path)
    source.write_text("changed\n")
    with pytest.raises(ValueError, match="SHA-256 mismatch"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_profile_path_traversal_is_rejected_before_file_access(tmp_path):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    data["profile"]["path"] = "../outside"
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="unsafe source path"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_live_enabled_lock_is_rejected(tmp_path):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    data["live_execution_enabled"] = True
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="must not enable live execution"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


@pytest.mark.parametrize("key, value, expected", [
    ("campaign_id", "OTHER_CAMPAIGN", "campaign id does not match"),
    ("requirements_baseline", "OTHER_BASELINE", "requirements baseline does not match"),
    ("base_main_commit", "0" * 40, "base main commit does not match"),
])
def test_scope_and_exact_main_base_are_pinned(tmp_path, key, value, expected):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    data[key] = value
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match=expected):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_profile_content_must_keep_live_execution_disabled(tmp_path):
    lock, _ = make_lock(tmp_path)
    data = json.loads(lock.read_text())
    profile = tmp_path / data["profile"]["path"]
    payload = json.loads(profile.read_text())
    payload["live_execution_enabled"] = True
    profile.write_text(json.dumps(payload) + "\n")
    data["profile"]["sha256"] = hashlib.sha256(profile.read_bytes()).hexdigest()
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="profile content does not match"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)


def test_source_symlink_is_rejected(tmp_path):
    lock, source = make_lock(tmp_path)
    alias_target = tmp_path / "alias-target.py"
    alias_target.write_text(source.read_text())
    source.unlink()
    source.symlink_to(alias_target)
    data = json.loads(lock.read_text())
    lock.write_text(json.dumps(data))
    with pytest.raises(ValueError, match="must not be a symlink"):
        verifier.verify_lock(tmp_path, lock, verify_git_ancestry=False)
