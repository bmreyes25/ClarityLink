from __future__ import annotations

from dataclasses import replace
import json
from pathlib import Path
import plistlib
import sys
import types
import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "src" / "claritylink-jmcs"))
sys.path.insert(0, str(ROOT / "tools"))
from claritylink_jmcs.authentication import (AuthenticationError, HondaAuthenticationProviderStub,
    LabAuthenticationProvider, ReplayAuthenticationProvider, SessionHandoff, SessionOrigin, AuthorityType)
from claritylink_jmcs.capabilities import SecondaryDisplayCapability
from claritylink_jmcs.identity import IdentityError, load_or_create_identity
from claritylink_jmcs.info import InfoError, InfoProfile, build_info, validate_info_shape
from claritylink_jmcs.receiver import FaultInjector, Receiver
from claritylink_jmcs.session import ReceiverSession, SessionError
from claritylink_jmcs.session_transport import (ControlRequest, ControlResponse, LabSessionTransport,
    ReplaySessionTransport, TransportError)
from claritylink_jmcs.trace import SanitizedTrace, TraceError, TraceEvent
from r6b_info_diff import compare


def profile(tmp_path: Path) -> InfoProfile:
    identity = load_or_create_identity(tmp_path / "private" / "identity.json")
    return InfoProfile(identity, "ClarityLink Lab", "HostLab", "ClarityLink", "366.0", 42,
        ({"type": 100, "audioType": "default", "audioOutputFormats": 1024},),
        ({"type": 100, "inputLatencyMicros": 0, "outputLatencyMicros": 0},),
        ({"uuid": "synthetic-touch", "name": "Synthetic Touch", "displayUUID": identity.main_uuid,
          "hidDescriptor": b"\x05\x0D", "hidProductID": 1, "hidVendorID": 2, "hidCountryCode": 0},),
        SecondaryDisplayCapability.synthetic_lab())


def replay_handoff(generation: int, identifier: str = "fixture-session") -> SessionHandoff:
    return SessionHandoff(identifier, generation, SessionOrigin.SANITIZED_REPLAY, "sanitized fixture", object())


def test_lab_auth_refuses_without_lawful_handoff_and_honda_stub():
    lab = LabAuthenticationProvider()
    lab.initialize()
    with pytest.raises(AuthenticationError, match="lawful_auth_substrate_required"):
        lab.authenticate()
    assert not lab.session_ready()
    lab.close()
    with pytest.raises(AuthenticationError, match="provider_closed"):
        lab.initialize()
    with pytest.raises(AuthenticationError, match="EVIDENCE_REQUIRED_HONDA_AUTH"):
        HondaAuthenticationProviderStub().initialize()


def test_identity_stable_private_and_outside_repo(tmp_path: Path):
    path = tmp_path / "identity.json"
    first = load_or_create_identity(path)
    assert first == load_or_create_identity(path)
    assert path.stat().st_mode & 0o077 == 0
    assert int(first.device_id[:2], 16) & 3 == 2
    with pytest.raises(IdentityError, match="identity_path_inside_repository"):
        load_or_create_identity(ROOT / "tmp-identity.json")


def test_existing_identity_file_aliases_preserve_stable_identity(tmp_path: Path):
    path = tmp_path / "identity.json"
    first = load_or_create_identity(path)
    aliases = {**first.__dict__, "main_uuid": first.main_uuid.upper(),
               "secondary_uuid": first.secondary_uuid.replace("-", "")}
    serialized = json.dumps(aliases)
    path.write_text(serialized)
    assert load_or_create_identity(path) == first
    assert path.read_text() == serialized
    path.write_text(json.dumps({**aliases, "secondary_uuid": first.main_uuid}))
    with pytest.raises(IdentityError, match="invalid_identity_file"):
        load_or_create_identity(path)


def test_info_round_trip_keeps_hid_bound_to_primary_display(tmp_path: Path):
    lab = profile(tmp_path)
    old_hid = {**lab.hid_devices[0], "displayUUID": lab.identity.main_uuid.upper()}
    info = build_info(replace(lab, hid_devices=(old_hid,)))
    wire = plistlib.dumps(info, fmt=plistlib.FMT_BINARY)
    decoded = plistlib.loads(wire)
    assert validate_info_shape(decoded, require_secondary=True) == ()
    assert decoded["hidDevices"][0]["displayUUID"] == decoded["displays"][0]["uuid"]
    assert old_hid["displayUUID"] == lab.identity.main_uuid.upper()
    assert plistlib.dumps(build_info(lab), fmt=plistlib.FMT_BINARY) == wire
    invalid_audio = {**lab.audio_formats[0], "unsupported_value": object()}
    with pytest.raises(InfoError, match="info_not_serializable"):
        build_info(replace(lab, audio_formats=(invalid_audio,)))


def test_host_info_shape_rejects_duplicate_displays(tmp_path: Path):
    info = build_info(profile(tmp_path))
    primary, secondary = info["displays"]
    secondary["uuid"] = primary["uuid"].upper()
    assert validate_info_shape(info) == ("displays[duplicate_uuid]",)
    secondary.update(type=110, uuid=profile(tmp_path).identity.secondary_uuid)
    assert validate_info_shape(info) == ("displays[duplicate_type]",)
    info["displays"].append(secondary)
    assert validate_info_shape(info) == ("displays[count]",)


def test_complete_shape_info_requires_injected_audio_hid(tmp_path: Path):
    info = build_info(profile(tmp_path))
    assert validate_info_shape(info) == ()
    assert [x["type"] for x in info["displays"]] == [110, 111]
    from dataclasses import replace
    with pytest.raises(InfoError, match="audio_hid_capabilities_required"):
        build_info(replace(profile(tmp_path), hid_devices=()))
    with pytest.raises(InfoError, match="invalid_hid_capability"):
        build_info(replace(profile(tmp_path), hid_devices=({"uuid": "stub"},)))


def test_info_without_explicit_lab_profile_advertises_primary_only(tmp_path: Path):
    from dataclasses import replace
    disabled = replace(profile(tmp_path), displays=SecondaryDisplayCapability())
    info = build_info(disabled)
    assert validate_info_shape(info) == ()
    assert [display["type"] for display in info["displays"]] == [110]


def test_session_rejects_type111_when_secondary_capability_is_disabled(tmp_path: Path):
    from dataclasses import replace
    disabled_profile = replace(profile(tmp_path), displays=SecondaryDisplayCapability())
    handoff = replay_handoff(1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("GET", "/info", {}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 110, "streamConnectionID": 1100},
            {"type": 111, "streamConnectionID": 1110},
        ]}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 110, "streamConnectionID": 1100},
            {"type": 111, "streamConnectionID": 1110},
        ]}, 1),
    ])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver,
                              disabled_profile, allow_replay=True)
    session.open(transport)
    info = session.handle_one()
    setup = session.handle_one()
    retry = session.handle_one()
    assert [entry["type"] for entry in info.body["displays"]] == [110]
    assert [entry["type"] for entry in setup.body["streams"]] == [110]
    assert retry.status == 200 and retry.body == setup.body
    assert receiver.primary is not None
    assert receiver.snapshot().sessions == 1
    assert receiver.snapshot().secondary_listeners == 0
    session.close()


def test_info_diff_never_emits_identity_values(tmp_path: Path):
    reference = build_info(profile(tmp_path))
    candidate = dict(reference)
    candidate["deviceID"] = "synthetic-private-identifier"
    candidate["features"] = 43
    candidate["some_private_token"] = "do-not-print-me"
    candidate.pop("audioFormats")
    result = compare(reference, candidate)
    rendered = json.dumps(result)
    assert "audioFormats" in result["missing_fields"]
    assert "features" in result["feature_mismatch"]
    assert "unknown_field" in result and result["unknown_field"]
    assert "synthetic-private-identifier" not in rendered and "do-not-print-me" not in rendered


def test_trace_rejects_private_metadata_and_values():
    trace = SanitizedTrace(limit=2)
    trace.emit(TraceEvent.AUTH_START, status="begin")
    with pytest.raises(TraceError, match="unsafe_trace_event"):
        trace.emit(TraceEvent.AUTH_SUCCESS, certificate="private")
    with pytest.raises(TraceError, match="invalid_trace_status"):
        trace.emit(TraceEvent.AUTH_FAILURE, status="serial-123")
    trace.emit(TraceEvent.AUTH_FAILURE, status="failed")
    assert "serial" not in json.dumps(trace.events)
    with pytest.raises(TraceError, match="trace_limit"):
        trace.emit(TraceEvent.SESSION_OPEN)


def test_replay_session_info_type110_type111_and_teardown(tmp_path: Path):
    handoff = replay_handoff(1)
    requests = [ControlRequest("SETUP", "/session", {"features": [
                    "altScreen", "viewAreas", "uiContext"]}, 1),
                ControlRequest("GET", "/info", {}, 1),
                ControlRequest("SETUP", "/session", {"streams": [
                    {"type": 111, "streamConnectionID": 1111},
                    {"type": 110, "streamConnectionID": 1100}]}, 1)]
    transport = ReplaySessionTransport(handoff, requests)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), Receiver(clear_lab=True),
                              profile(tmp_path), allow_replay=True,
                              implemented_features=("altScreen", "viewAreas"),
                              stock_enabled_features=("iAPChannel",))
    session.open(transport)
    features = session.handle_one()
    info = session.handle_one()
    setup = session.handle_one()
    assert features.body == {"enabledFeatures": ["iAPChannel", "altScreen", "viewAreas"]}
    assert info.status == 200 and validate_info_shape(info.body) == ()
    assert [x["type"] for x in info.body["displays"]] == [110, 111]
    assert [x["type"] for x in setup.body["streams"]] == [110, 111]
    assert session.receiver.primary_id == 1100 and session.receiver.secondary_id == 1111
    assert not transport.authenticated
    session.close()
    assert session.receiver.snapshot().sessions == 0
    assert "SETUP_TYPE111" in [event["event"] for event in session.trace.events]
    trace_payload = [{key: value for key, value in event.items() if key != "timestamp"}
                     for event in session.trace.events]
    assert "1111" not in json.dumps(trace_payload)


def test_replay_never_promoted_to_live(tmp_path: Path):
    handoff = replay_handoff(1)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), Receiver(), profile(tmp_path))
    with pytest.raises(SessionError, match="replay_not_enabled"):
        session.open(ReplaySessionTransport(handoff, []))
    assert session.receiver.snapshot().sessions == 0


def test_live_handoff_contract_with_external_channel(tmp_path: Path):
    class Channel:
        def __init__(self):
            self.closed = False
            self.authenticated = True
            self.session_identifier = "opaque"
            self.generation = 1
            self.requests = [ControlRequest("GET", "/info", {}, 1)]
            self.responses = []
        def read_request(self, timeout): return self.requests.pop(0)
        def write_response(self, response): self.responses.append(response)
        def close(self): self.closed = True
    channel = Channel()
    class ContractAuthority:
        identity = "test-contract-only"
        authority_type = AuthorityType.GENUINE_HARDWARE
        explicitly_authorized = True
        def open(self, generation):
            return SessionHandoff("opaque", generation, SessionOrigin.AUTHENTICATED_LAB,
                                  self.identity, channel, authority_type=self.authority_type,
                                  authenticated=True)
        def close(self): pass
    session = ReceiverSession(LabAuthenticationProvider(authority=ContractAuthority()), Receiver(), profile(tmp_path))
    session.open()
    assert session.transport.authenticated
    assert session.handle_one().status == 200
    session.close()
    assert channel.closed
    # This proves only the adapter contract; the channel above is a test double.


@pytest.mark.parametrize("stock_features", [("iAPChannel",), ("iAPChannel", "altScreen")])
def test_authenticated_lab_channel_cannot_receive_synthetic_alt_screen_authority(
    tmp_path: Path, stock_features: tuple[str, ...],
):
    class Channel:
        def __init__(self):
            self.authenticated = True
            self.session_identifier = "opaque-lab-session"
            self.generation = 1
            self.requests = [
                ControlRequest("SETUP", "/session", {"features": ["altScreen", "viewAreas"]}, 1),
                ControlRequest("GET", "/info", {}, 1),
                ControlRequest("SETUP", "/session", {"streams": [
                    {"type": 110, "streamConnectionID": 4100},
                    {"type": 111, "streamConnectionID": 4111}]}, 1),
            ]
            self.responses = []
        def read_request(self, timeout): return self.requests.pop(0)
        def write_response(self, response): self.responses.append(response)
        def close(self): pass

    channel = Channel()
    class ContractAuthority:
        identity = "test-contract-only"
        authority_type = AuthorityType.GENUINE_HARDWARE
        explicitly_authorized = True
        def open(self, generation):
            return SessionHandoff("opaque-lab-session", generation, SessionOrigin.AUTHENTICATED_LAB,
                                  self.identity, channel, authority_type=self.authority_type,
                                  authenticated=True)
        def close(self): pass

    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(
        LabAuthenticationProvider(authority=ContractAuthority()), receiver, profile(tmp_path),
        implemented_features=("altScreen", "viewAreas"),
        stock_enabled_features=stock_features)
    session.open()
    feature_response = session.handle_one()
    info = session.handle_one()
    setup = session.handle_one()
    assert feature_response.body == {"enabledFeatures": ["iAPChannel", "viewAreas"]}
    assert [entry["type"] for entry in info.body["displays"]] == [110]
    assert [entry["type"] for entry in setup.body["streams"]] == [110]
    assert receiver.secondary is None
    session.close()


def test_inconsistent_secondary_identity_falls_back_to_stock_primary(tmp_path: Path):
    handoff = replay_handoff(1)
    malformed = ControlRequest("SETUP", "/session", {"streams": [
        {"type": 110, "streamConnectionID": 1},
        {"type": 111, "streamConnectionID": 1}]}, 1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("SETUP", "/session", {"features": ["altScreen"]}, 1),
        ControlRequest("GET", "/info", {}, 1), malformed])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver,
                              profile(tmp_path), allow_replay=True,
                              implemented_features=("altScreen",))
    session.open(transport)
    session.handle_one()
    session.handle_one()
    fallback = session.handle_one()
    assert fallback.status == 200
    assert [entry["type"] for entry in fallback.body["streams"]] == [110]
    assert receiver.primary is not None and receiver.secondary is None
    assert receiver.snapshot().sessions == 1
    session.close()
    assert session.receiver.snapshot().secondary_listeners == 0
    with pytest.raises(TransportError, match="transport_closed"):
        transport.read_request(1)


def test_feature_negotiation_retry_and_stream_retry_are_idempotent(tmp_path: Path):
    handoff = replay_handoff(1)
    feature_request = ControlRequest("SETUP", "/session", {
        "features": ["altScreen", "viewAreas"]}, 1)
    streams = [{"type": 111, "streamConnectionID": 2111},
               {"type": 110, "streamConnectionID": 2110}]
    stream_request = ControlRequest("SETUP", "/session", {"streams": streams}, 1)
    transport = ReplaySessionTransport(handoff, [
        feature_request, feature_request, ControlRequest("GET", "/info", {}, 1),
        stream_request, stream_request])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver,
                              profile(tmp_path), allow_replay=True,
                              implemented_features=("altScreen", "viewAreas"))
    session.open(transport)
    first_features = session.handle_one()
    second_features = session.handle_one()
    info = session.handle_one()
    first_setup = session.handle_one()
    retry_setup = session.handle_one()
    assert first_features.body == second_features.body
    assert [entry["type"] for entry in info.body["displays"]] == [110, 111]
    assert first_setup.body == retry_setup.body
    assert receiver.snapshot().primary_listeners == 1
    assert receiver.snapshot().secondary_listeners == 1
    session.close()


def test_secondary_admission_fails_closed_without_accepted_alt_screen(tmp_path: Path):
    handoff = replay_handoff(1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("SETUP", "/session", {"features": ["altScreen", "viewAreas"]}, 1),
        ControlRequest("GET", "/info", {}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 111, "streamConnectionID": 2511}]}, 1),
    ])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(
        ReplayAuthenticationProvider(handoff), receiver, profile(tmp_path),
        allow_replay=True, implemented_features=("viewAreas",))
    session.open(transport)
    features = session.handle_one()
    info = session.handle_one()
    denied = session.handle_one()
    assert features.body == {"enabledFeatures": ["viewAreas"]}
    assert [entry["type"] for entry in info.body["displays"]] == [110]
    assert denied.status == 409 and denied.body == {"streams": []}
    assert receiver.snapshot().sessions == 1
    assert receiver.snapshot().primary_listeners == 0
    assert receiver.secondary is None
    session.close()


def test_conflicting_feature_retry_fails_closed(tmp_path: Path):
    handoff = replay_handoff(1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("SETUP", "/session", {"features": ["altScreen"]}, 1),
        ControlRequest("SETUP", "/session", {"features": ["viewAreas"]}, 1),
    ])
    session = ReceiverSession(
        ReplayAuthenticationProvider(handoff), Receiver(clear_lab=True), profile(tmp_path),
        allow_replay=True, implemented_features=("altScreen", "viewAreas"))
    session.open(transport)
    accepted = session.handle_one()
    with pytest.raises(SessionError, match="feature_negotiation_conflict"):
        session.handle_one()
    assert accepted.body == {"enabledFeatures": ["altScreen"]}
    assert session.transport is None
    assert session.receiver.snapshot().sessions == 0
    session.close()


def test_secondary_prepare_failure_rolls_back_child_and_keeps_primary(tmp_path: Path):
    handoff = replay_handoff(1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("SETUP", "/session", {"features": ["altScreen"]}, 1),
        ControlRequest("GET", "/info", {}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 110, "streamConnectionID": 3100},
            {"type": 111, "streamConnectionID": 3111}]}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 111, "streamConnectionID": 3111}]}, 1),
    ])
    receiver = Receiver(clear_lab=True, faults=FaultInjector("security"))
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver,
                              profile(tmp_path), allow_replay=True,
                              implemented_features=("altScreen",))
    session.open(transport)
    session.handle_one()
    session.handle_one()
    fallback = session.handle_one()
    assert [entry["type"] for entry in fallback.body["streams"]] == [110]
    assert receiver.primary is not None and receiver.secondary is None
    retry = session.handle_one()
    assert [entry["type"] for entry in retry.body["streams"]] == [110, 111]
    assert receiver.primary is not None and receiver.secondary is not None
    session.close()
    assert receiver.snapshot().sessions == 0
    assert receiver.snapshot().primary_listeners == receiver.snapshot().secondary_listeners == 0


def test_100_replay_auth_session_cycles(tmp_path: Path):
    for _ in range(100):
        handoff = replay_handoff(1)
        transport = ReplaySessionTransport(handoff, [ControlRequest("GET", "/info", {}, 1)])
        session = ReceiverSession(ReplayAuthenticationProvider(handoff), Receiver(),
                                  profile(tmp_path), allow_replay=True)
        session.open(transport)
        session.handle_one()
        session.close()
        assert session.receiver.snapshot().sessions == 0
        assert session.receiver.snapshot().secondary_listeners == 0


@pytest.mark.parametrize("field,value", [
    ("widthPixels", False), ("heightPixels", 0), ("maxFPS", 121),
    ("widthPhysical", -1), ("heightPhysical", 1.5), ("initialViewArea", 1),
    ("viewAreas", []),
])
def test_host_shape_validates_lab_geometry(tmp_path: Path, field, value):
    info = build_info(profile(tmp_path))
    info["displays"][1][field] = value
    assert validate_info_shape(info, require_secondary=True)


def test_lab_safe_area_must_fit_view_after_serialization(tmp_path: Path):
    info = build_info(profile(tmp_path))
    safe = info["displays"][1]["viewAreas"][0]["safeArea"]
    safe["originXPixels"] = 1
    decoded = plistlib.loads(plistlib.dumps(info, fmt=plistlib.FMT_BINARY))
    assert validate_info_shape(decoded) == ("displays[].viewAreas",)
    safe["widthPixels"] -= 1
    assert validate_info_shape(info) == ()


def test_secondary_conflicts_preserve_active_primary_and_allow_recovery(tmp_path: Path):
    handoff = replay_handoff(1)
    primary = {"type": 110, "streamConnectionID": 41}
    secondary = {"type": 111, "streamConnectionID": 42}
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("SETUP", "/session", {"features": ["altScreen"]}, 1),
        ControlRequest("GET", "/info", {}, 1),
        ControlRequest("SETUP", "/session", {"streams": [primary]}, 1),
        ControlRequest("SETUP", "/session", {"streams": [dict(secondary, streamConnectionID=41)]}, 1),
        ControlRequest("SETUP", "/session", {"streams": [dict(primary, streamConnectionID=43), secondary]}, 1),
        ControlRequest("SETUP", "/session", {"streams": [secondary]}, 1),
    ])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver, profile(tmp_path),
                              allow_replay=True, implemented_features=("altScreen",))
    session.open(transport)
    try:
        session.handle_one()
        session.handle_one()
        first = session.handle_one()
        listener = receiver.primary
        for _ in range(2):
            assert session.handle_one().status == 409
            assert receiver.primary is listener and receiver.secondary is None
        recovered = session.handle_one()
        assert recovered.body["streams"][0] == first.body["streams"][0]
        assert receiver.primary is listener and receiver.secondary is not None
    finally:
        session.close()
    assert receiver.snapshot().sessions == 0


def test_mapping_stream_descriptors_follow_primary_only_negotiation(tmp_path: Path):
    handoff = replay_handoff(1)
    transport = ReplaySessionTransport(handoff, [
        ControlRequest("GET", "/info", {}, 1),
        ControlRequest("SETUP", "/session", {"streams": [
            {"type": 110, "streamConnectionID": 41},
            types.MappingProxyType({"type": 111, "streamConnectionID": 42})]}, 1),
    ])
    receiver = Receiver(clear_lab=True)
    session = ReceiverSession(ReplayAuthenticationProvider(handoff), receiver, profile(tmp_path),
                              allow_replay=True)
    session.open(transport)
    try:
        session.handle_one()
        result = session.handle_one()
        assert [s["type"] for s in result.body["streams"]] == [110]
        assert receiver.primary is not None and receiver.secondary is None
    finally:
        session.close()
