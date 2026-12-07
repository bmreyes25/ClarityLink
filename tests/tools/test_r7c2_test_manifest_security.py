#!/usr/bin/env python3
"""Keep the offline R7C2 test APK non-debuggable by default."""

import unittest
import xml.etree.ElementTree as ET
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
ANDROID_NS = "{http://schemas.android.com/apk/res/android}"
MANIFEST = ROOT / "android/r7c2-test/AndroidManifest.xml"


class R7C2ManifestSecurityTest(unittest.TestCase):
    def test_offline_test_application_does_not_enable_debugging(self) -> None:
        application = ET.parse(MANIFEST).getroot().find("application")
        self.assertIsNotNone(application)
        self.assertIn(application.get(ANDROID_NS + "debuggable"), (None, "false"))


if __name__ == "__main__":
    unittest.main()
