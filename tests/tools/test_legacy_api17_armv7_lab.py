import importlib.util
from pathlib import Path
import unittest

SCRIPT = Path(__file__).resolve().parents[2] / "tools" / "legacy_api17_armv7_lab.py"
SPEC = importlib.util.spec_from_file_location("legacy_api17_armv7_lab", SCRIPT)
LAB = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(LAB)


class LegacyApi17LabTests(unittest.TestCase):
    def test_adb_rejects_physical_or_non_emulator_serial_before_invocation(self):
        with self.assertRaisesRegex(RuntimeError, "non-emulator"):
            LAB.adb("192.168.86.102:5555", "shell", "getprop")

    def test_required_hashes_are_fixed_and_cover_emulator_and_guest(self):
        self.assertIn(LAB.EMULATOR, LAB.EXPECTED)
        self.assertIn(LAB.IMAGE / "system.img", LAB.EXPECTED)
        self.assertIn(LAB.IMAGE / "kernel-qemu", LAB.EXPECTED)
        self.assertEqual(len(set(LAB.EXPECTED.values())), len(LAB.EXPECTED))

    def test_avd_identity_is_fixed_to_preserved_api17_guest(self):
        self.assertEqual(LAB.AVD_NAME, "ClarityLink-API17-ARMv7")
        self.assertIn("android-17", str(LAB.IMAGE))
        self.assertIn("armeabi-v7a", str(LAB.IMAGE))


if __name__ == "__main__":
    unittest.main()
