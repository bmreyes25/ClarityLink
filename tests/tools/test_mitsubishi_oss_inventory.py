from __future__ import annotations

import io
from pathlib import Path
import stat
import tarfile
import tempfile
import unittest
import zipfile

from tools.mitsubishi_oss_inventory import InventoryError, inventory


def _zip_bytes(name: str = "src/readme.txt", content: bytes = b"source") -> bytes:
    target = io.BytesIO()
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr(name, content)
    return target.getvalue()


def _tar(path: Path, name: str, payload: bytes, kind: bytes = tarfile.REGTYPE,
         linkname: str = "") -> None:
    info = tarfile.TarInfo(name)
    info.type = kind
    info.linkname = linkname
    info.size = len(payload) if kind in (tarfile.REGTYPE, tarfile.AREGTYPE) else 0
    with tarfile.open(path, "w") as archive:
        archive.addfile(info, io.BytesIO(payload) if info.size else None)


class VendorArchiveInventoryTests(unittest.TestCase):
    def test_inventories_nested_zip_without_extracting(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "vendor.tar"
            _tar(path, "component.zip", _zip_bytes())
            result = inventory(str(path))
            self.assertEqual(result["validation"], "PASS_NO_EXTRACTION_NO_EXECUTION")
            nested = result["archive"]["nested_zip_archives"][0]
            self.assertEqual(nested["members"][0]["name"], "src/readme.txt")
            self.assertTrue(nested["members"][0]["crc_validated"])
            self.assertEqual(list(root.iterdir()), [path])

    def test_rejects_traversal_and_link_members(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "vendor.tar"
            _tar(path, "../escape.txt", b"x")
            with self.assertRaisesRegex(InventoryError, "unsafe_tar_path"):
                inventory(str(path))
            _tar(path, "link", b"", kind=tarfile.SYMTYPE, linkname="../../outside")
            with self.assertRaisesRegex(InventoryError, "unsafe_tar_path|unsupported_tar_member_type"):
                inventory(str(path))

    def test_rejects_nested_zip_traversal(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "vendor.tar"
            _tar(path, "component.zip", _zip_bytes("../escape.c"))
            with self.assertRaisesRegex(InventoryError, "unsafe_zip_path"):
                inventory(str(path))

    def test_rejects_zip_symlink_entries(self):
        target = io.BytesIO()
        with zipfile.ZipFile(target, "w") as archive:
            info = zipfile.ZipInfo("link")
            info.create_system = 3
            info.external_attr = (stat.S_IFLNK | 0o777) << 16
            archive.writestr(info, "../../outside")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "vendor.tar"
            _tar(path, "component.zip", target.getvalue())
            with self.assertRaisesRegex(InventoryError, "unsafe_zip_link_target"):
                inventory(str(path))

    def test_records_case_insensitive_extraction_collisions(self):
        target = io.BytesIO()
        with zipfile.ZipFile(target, "w") as archive:
            archive.writestr("include/Thing.h", b"upper")
            archive.writestr("include/thing.h", b"lower")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "vendor.tar"
            _tar(path, "component.zip", target.getvalue())
            result = inventory(str(path))
            nested = result["archive"]["nested_zip_archives"][0]
            self.assertEqual(nested["casefold_collisions"], [["include/Thing.h", "include/thing.h"]])


if __name__ == "__main__":
    unittest.main()
