"""Complete-shape host /info assembly with explicit evidence boundaries."""
from __future__ import annotations

from dataclasses import dataclass, replace
import plistlib
from typing import Any, Mapping

from .capabilities import SecondaryDisplayCapability, host_info, valid_lab_geometry
from .identity import LabIdentity, canonical_display_uuid


class InfoError(RuntimeError):
    def __init__(self, code: str) -> None:
        self.code = code
        super().__init__(code)


@dataclass(frozen=True)
class InfoProfile:
    identity: LabIdentity
    name: str
    model: str
    manufacturer: str
    source_version: str
    feature_bits: int
    audio_formats: tuple[Mapping[str, Any], ...]
    audio_latencies: tuple[Mapping[str, Any], ...]
    hid_devices: tuple[Mapping[str, Any], ...]
    displays: SecondaryDisplayCapability = SecondaryDisplayCapability()


def build_info(profile: InfoProfile) -> dict[str, Any]:
    """Require caller-supplied audio/HID facts; never invent host capabilities."""
    if any(not isinstance(value, str) or not 1 <= len(value) <= 128
           for value in (profile.name, profile.model, profile.manufacturer, profile.source_version)):
        raise InfoError("invalid_info_identity")
    if isinstance(profile.feature_bits, bool) or not 0 <= profile.feature_bits < 2**64:
        raise InfoError("invalid_info_features")
    if not profile.audio_formats or not profile.audio_latencies or not profile.hid_devices:
        raise InfoError("audio_hid_capabilities_required")
    if len(profile.audio_formats) > 32 or len(profile.audio_latencies) > 32 or len(profile.hid_devices) > 32:
        raise InfoError("info_capability_count_exceeded")
    for item in profile.audio_formats:
        if not isinstance(item, Mapping) or not all(key in item for key in
                ("type", "audioType", "audioOutputFormats")) or not isinstance(item["audioOutputFormats"], int):
            raise InfoError("invalid_audio_format")
    for item in profile.audio_latencies:
        if not isinstance(item, Mapping) or not all(key in item for key in
                ("type", "inputLatencyMicros", "outputLatencyMicros")):
            raise InfoError("invalid_audio_latency")
    hid_devices = []
    for item in profile.hid_devices:
        if not isinstance(item, Mapping) or not all(key in item for key in
                ("uuid", "name", "displayUUID", "hidDescriptor", "hidProductID", "hidVendorID", "hidCountryCode")):
            raise InfoError("invalid_hid_capability")
        try:
            display_uuid = canonical_display_uuid(item["displayUUID"])
        except ValueError as exc:
            raise InfoError("invalid_hid_capability") from exc
        if (display_uuid != profile.identity.main_uuid or
                not isinstance(item["hidDescriptor"], bytes) or
                not 1 <= len(item["hidDescriptor"]) <= 4096):
            raise InfoError("invalid_hid_capability")
        hid_devices.append({**item, "displayUUID": display_uuid})
    capability = replace(profile.displays, main_uuid=profile.identity.main_uuid,
                         secondary_uuid=profile.identity.secondary_uuid)
    info = host_info(capability)
    info.update({"sourceVersion": profile.source_version, "features": profile.feature_bits,
                 "model": profile.model, "manufacturer": profile.manufacturer,
                 "deviceID": profile.identity.device_id,
                 "bluetoothIDs": [profile.identity.device_id], "name": profile.name,
                 "rightHandDrive": False, "keepAliveLowPower": False,
                 "keepAliveSendStatsAsBody": False,
                 "audioFormats": list(profile.audio_formats),
                 "audioLatencies": list(profile.audio_latencies),
                 "hidDevices": hid_devices})
    try:
        wire = plistlib.dumps(info, fmt=plistlib.FMT_BINARY)
    except (TypeError, ValueError, OverflowError) as exc:
        raise InfoError("info_not_serializable") from exc
    if len(wire) > 1_000_000:
        raise InfoError("info_too_large")
    return info


def _fits(area: Any, parent: Mapping[str, Any]) -> bool:
    if not isinstance(area, Mapping):
        return False
    for origin, dimension in (("originXPixels", "widthPixels"), ("originYPixels", "heightPixels")):
        offset, size = area.get(origin), area.get(dimension)
        if type(offset) is not int or type(size) is not int or offset < 0 or size < 1:
            return False
        if offset + size > parent[dimension]:
            return False
    return True


def validate_info_shape(info: Mapping[str, Any], *, require_secondary: bool = False) -> tuple[str, ...]:
    """Check the project's bounded host profile. This is not an OEM schema."""
    required = ("sourceVersion", "features", "statusFlags", "model", "manufacturer", "deviceID",
                "bluetoothIDs", "name", "modes", "audioFormats", "audioLatencies", "hidDevices", "displays")
    missing = [key for key in required if key not in info]
    displays = info.get("displays")
    if not isinstance(displays, list) or not displays:
        missing.append("displays[primary]")
    elif len(displays) > 2:
        missing.append("displays[count]")
    else:
        kinds: list[int] = []
        identities: set[str] = set()
        for entry in displays:
            if not isinstance(entry, Mapping):
                missing.append("displays[entry]")
                continue
            for key in ("uuid", "widthPixels", "heightPixels", "widthPhysical", "heightPhysical", "maxFPS", "viewAreas"):
                if key not in entry:
                    missing.append(f"displays[].{key}")
            geometry = valid_lab_geometry(
                entry.get("widthPixels"), entry.get("heightPixels"), entry.get("maxFPS"),
                entry.get("widthPhysical"), entry.get("heightPhysical"))
            if not geometry:
                missing.append("displays[].geometry")
            areas = entry.get("viewAreas")
            index = entry.get("initialViewArea")
            if not isinstance(areas, list) or not areas:
                missing.append("displays[].viewAreas")
            else:
                if type(index) is not int or not 0 <= index < len(areas):
                    missing.append("displays[].initialViewArea")
                if geometry and any(not _fits(area, entry) or not _fits(area.get("safeArea"), area)
                                    for area in areas):
                    missing.append("displays[].viewAreas")
            kind = entry.get("type")
            if type(kind) is not int or kind not in (110, 111):
                missing.append("displays[].type")
            else:
                kinds.append(kind)
            try:
                identity = canonical_display_uuid(entry.get("uuid"))
            except ValueError:
                missing.append("displays[].uuid")
            else:
                if identity in identities:
                    missing.append("displays[duplicate_uuid]")
                identities.add(identity)
        if 110 not in kinds:
            missing.append("displays[110]")
        if require_secondary and 111 not in kinds:
            missing.append("displays[111]")
        if len(set(kinds)) != len(kinds):
            missing.append("displays[duplicate_type]")
    return tuple(sorted(set(missing)))
