from pathlib import Path
import sys

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "src" / "claritylink-jmcs"))

from claritylink_jmcs.capabilities import (  # noqa: E402
    CapabilityError,
    SecondaryDisplayCapability,
    negotiate_host_info,
)


def synthetic_profile():
    return SecondaryDisplayCapability.synthetic_lab()


def test_alt_screen_is_accepted_only_when_requested_and_profiled():
    capability = synthetic_profile()
    without_offer = negotiate_host_info(
        capability, ["viewAreas"], implemented_features=["altScreen", "viewAreas"])
    assert without_offer.enabled_features == ("viewAreas",)
    assert [item["type"] for item in without_offer.info["displays"]] == [110]

    accepted = negotiate_host_info(
        capability, ["altScreen", "viewAreas", "cornerMasks"],
        stock_enabled_features=["iAPChannel"],
        implemented_features=["altScreen", "viewAreas"])
    assert accepted.enabled_features == ("iAPChannel", "altScreen", "viewAreas")
    assert accepted.setup_feature_response == {
        "enabledFeatures": ["iAPChannel", "altScreen", "viewAreas"]}
    assert [item["type"] for item in accepted.info["displays"]] == [110, 111]
    assert accepted.info["displays"][0]["uuid"] != accepted.info["displays"][1]["uuid"]


def test_no_implicit_capability_and_no_echo_of_unimplemented_features():
    primary_only = SecondaryDisplayCapability()
    result = negotiate_host_info(
        primary_only, ["altScreen", "viewAreas", "uiContext"],
        implemented_features=["altScreen", "viewAreas"])
    assert result.enabled_features == ("viewAreas",)
    assert [item["type"] for item in result.info["displays"]] == [110]
    assert result.evidence.value == "SYNTHETIC_TEST_VALUE"


def test_stock_response_values_are_preserved_and_candidate_additions_deduplicated():
    result = negotiate_host_info(
        synthetic_profile(), ["altScreen", "viewAreas"],
        stock_enabled_features=["iAPChannel", "viewAreas"],
        implemented_features=["altScreen", "viewAreas"])
    assert result.enabled_features == ("iAPChannel", "viewAreas", "altScreen")
    assert result.setup_feature_response["enabledFeatures"] == [
        "iAPChannel", "viewAreas", "altScreen"]


def test_alt_screen_is_not_accepted_without_explicit_descriptor():
    result = negotiate_host_info(
        SecondaryDisplayCapability(), ["altScreen"], implemented_features=["altScreen"])
    assert result.enabled_features == ()
    assert [item["type"] for item in result.info["displays"]] == [110]

    with pytest.raises(CapabilityError, match="accepted_alt_screen_missing_descriptor"):
        negotiate_host_info(
            SecondaryDisplayCapability(), [], stock_enabled_features=["altScreen"])


def test_duplicate_or_malformed_stock_acceptance_fails_closed():
    with pytest.raises(CapabilityError, match="duplicate_stock_enabled_feature"):
        negotiate_host_info(synthetic_profile(), [], stock_enabled_features=["x", "x"])
    with pytest.raises(CapabilityError, match="invalid_feature_token"):
        negotiate_host_info(synthetic_profile(), ["altScreen", 7])


def test_primary_identity_and_geometry_survive_capability_negotiation():
    profile = SecondaryDisplayCapability.synthetic_lab(
        main_uuid="B7E6C5A0111140008000000000000001",
        width=640, height=360, fps=24, physical_width_mm=128, physical_height_mm=72)
    before = negotiate_host_info(profile, [], implemented_features=["altScreen"])
    after = negotiate_host_info(profile, ["altScreen"], implemented_features=["altScreen"])
    primary, secondary = after.info["displays"]
    assert before.info["displays"] == [primary]
    assert primary["uuid"] == "b7e6c5a0-1111-4000-8000-000000000001"
    assert secondary["uuid"] == profile.secondary_uuid
    assert (secondary["widthPixels"], secondary["heightPixels"], secondary["maxFPS"]) == (640, 360, 24)
    assert (secondary["widthPhysical"], secondary["heightPhysical"]) == (128, 72)
    area, = secondary["viewAreas"]
    assert (area["safeArea"]["widthPixels"], area["safeArea"]["heightPixels"]) == (640, 360)


def test_candidate_rejects_equivalent_display_identifiers():
    primary = synthetic_profile().main_uuid
    with pytest.raises(CapabilityError, match="duplicate_display_uuid"):
        SecondaryDisplayCapability.synthetic_lab(
            main_uuid=primary, secondary_uuid=primary.replace("-", "").upper())
