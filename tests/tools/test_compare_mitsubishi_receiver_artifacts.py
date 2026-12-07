import hashlib
import importlib.util
from pathlib import Path
import tempfile
import unittest
import subprocess
import sys


MODULE = Path(__file__).resolve().parents[2] / 'tools/compare_mitsubishi_receiver_artifacts.py'
spec = importlib.util.spec_from_file_location('comparison', MODULE)
comparison = importlib.util.module_from_spec(spec)
spec.loader.exec_module(comparison)


class ComparisonTests(unittest.TestCase):
    def test_results_hashes_and_order(self):
        with tempfile.TemporaryDirectory() as tmp:
            civic, clarity = Path(tmp) / 'civic', Path(tmp) / 'clarity'
            civic.mkdir(); clarity.mkdir()
            for root in (civic, clarity):
                (root / 'same').write_bytes(b'same')
            (civic / 'different').write_bytes(b'one')
            (clarity / 'different').write_bytes(b'two')
            (civic / 'missing').write_bytes(b'only here')
            paths = ('same', 'different', 'missing')
            first = comparison.compare(civic, clarity, paths)
            self.assertEqual(first, comparison.compare(civic, clarity, paths))
            self.assertEqual([r['result'] for r in first], ['IDENTICAL', 'DIFFERENT', 'UNAVAILABLE'])
            self.assertEqual(first[0]['civic_sha256'], hashlib.sha256(b'same').hexdigest())
            self.assertEqual([r['path'] for r in first], list(paths))

    def test_rejects_unsafe_paths_and_types(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'directory').mkdir()
            for path in ('../escape', '/absolute', 'directory'):
                with self.subTest(path=path), self.assertRaises(ValueError):
                    comparison.compare(root, root, (path,))
            (root / 'link').symlink_to('/etc/hosts')
            with self.assertRaises(ValueError):
                comparison.compare(root, root, ('link',))

    def test_cli_rejects_output_outside_usb(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            result = subprocess.run([sys.executable, str(MODULE), '--civic-root', str(root),
                                     '--clarity-root', str(root), '--output', '/tmp/forbidden-comparison.json'],
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('output must remain', result.stderr)


if __name__ == '__main__':
    unittest.main()
