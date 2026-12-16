import pathlib
import xml.etree.ElementTree as ET


ROOT = pathlib.Path(__file__).resolve().parents[2]
MODULE = ROOT / "android" / "cl-t111-nav-app"
ANDROID = "{http://schemas.android.com/apk/res/android}"


def test_candidate_manifest_is_api17_disabled_and_permission_free():
    manifest = ET.parse(MODULE / "AndroidManifest.xml").getroot()
    sdk = manifest.find("uses-sdk")
    app = manifest.find("application")
    activity = app.find("activity")
    assert sdk.get(ANDROID + "minSdkVersion") == "17"
    assert sdk.get(ANDROID + "targetSdkVersion") == "17"
    assert app.get(ANDROID + "enabled") == "false"
    assert activity.get(ANDROID + "enabled") == "false"
    assert activity.get(ANDROID + "exported") == "false"
    assert manifest.findall("uses-permission") == []


def test_standalone_source_set_reuses_shared_decoder_without_lab_or_music_sources():
    build = (ROOT / "tools" / "build_cl_t111_nav_app.sh").read_text()
    assert "Api17SurfaceH264Decoder.java" in build
    assert "NavigationDisplayProfile.java" in build
    sources = [line for line in build.splitlines() if ".java" in line]
    assert not any("labactivity" in line.lower() for line in sources)
    assert not any("simulator" in line.lower() or "music" in line.lower() for line in sources)


def test_provisional_profile_and_startup_gate_are_bounded_and_fail_closed():
    profile = (ROOT / "src/claritylink-renderer/android-api17/NavigationDisplayProfile.java").read_text()
    assert "new NavigationDisplayProfile(0, 20, 584, 192, 60)" in profile
    gate = (MODULE / "java/org/claritylink/android/nav/H264StartupQueue.java").read_text()
    for contract in ("MAX_ACCESS_UNIT_BYTES", "MAX_CODEC_CONFIG_BYTES", "DEFAULT_MAX_FRAMES",
                     "DEFAULT_MAX_BYTES", "WAITING_FOR_IDR", "GOP_DROPPED_NEED_IDR",
                     "resetForSurface", "beginStream", "close"):
        assert contract in gate
