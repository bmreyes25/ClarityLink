#!/usr/bin/env python3
"""Safely inventory a vendor TAR and nested ZIPs without extracting or executing them."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import posixpath
from pathlib import PurePosixPath
import stat
import tarfile
import zipfile


MAX_TAR_MEMBERS = 100_000
MAX_TAR_EXPANDED = 4 * 1024**3
MAX_ZIP_MEMBERS = 100_000
MAX_ZIP_EXPANDED = 4 * 1024**3


class InventoryError(ValueError):
    pass


def _safe_name(name: str) -> bool:
    normalized = name.replace("\\", "/")
    path = PurePosixPath(normalized)
    return (bool(name) and not normalized.startswith("/") and
            not (len(normalized) >= 2 and normalized[1] == ":") and
            ".." not in path.parts and "\x00" not in normalized)


def _safe_link(member_name: str, target: str, *, hard: bool = False) -> bool:
    if not target or "\x00" in target or target.startswith(("/", "\\")):
        return False
    normalized = target.replace("\\", "/")
    if len(normalized) >= 2 and normalized[1] == ":":
        return False
    base = "" if hard else posixpath.dirname(member_name)
    resolved = posixpath.normpath(posixpath.join(base, normalized))
    return resolved not in ("..", ".") and not resolved.startswith("../")


def _sha256_stream(stream) -> str:
    digest = hashlib.sha256()
    while block := stream.read(1024 * 1024):
        digest.update(block)
    return digest.hexdigest()


def _casefold_collisions(names: list[str]) -> list[list[str]]:
    groups: dict[str, set[str]] = {}
    for name in names:
        groups.setdefault(name.casefold(), set()).add(name)
    return sorted([sorted(group) for group in groups.values() if len(group) > 1])


def _tar_inventory(path: str) -> tuple[dict, list[tuple[str, bytes]]]:
    archive_hash = hashlib.sha256()
    with open(path, "rb") as source:
        while block := source.read(1024 * 1024):
            archive_hash.update(block)
    nested: list[tuple[str, bytes]] = []
    entries = []
    names: set[str] = set()
    expanded = 0
    try:
        with tarfile.open(path, "r:*") as archive:
            members = archive.getmembers()
            if len(members) > MAX_TAR_MEMBERS:
                raise InventoryError("tar_member_limit_exceeded")
            for member in members:
                if not _safe_name(member.name):
                    raise InventoryError("unsafe_tar_path")
                if member.name in names:
                    raise InventoryError("duplicate_tar_path")
                names.add(member.name)
                link_target = None
                if member.isdir():
                    kind = "directory"
                elif member.isfile():
                    kind = "file"
                elif member.issym() and _safe_link(member.name, member.linkname):
                    kind = "symlink"
                    link_target = member.linkname
                elif member.islnk() and _safe_link(member.name, member.linkname, hard=True):
                    kind = "hardlink"
                    link_target = member.linkname
                else:
                    # Symlinks, hardlinks, devices, FIFOs, and sparse variants
                    # are intentionally rejected for this source inventory.
                    raise InventoryError("unsupported_tar_member_type")
                if member.size < 0:
                    raise InventoryError("negative_tar_member_size")
                expanded += member.size
                if expanded > MAX_TAR_EXPANDED:
                    raise InventoryError("tar_expanded_size_limit_exceeded")
                row = {"name": member.name, "type": kind, "size": member.size,
                       "mode": oct(member.mode & 0o777)}
                if link_target is not None:
                    row["link_target"] = link_target
                if member.isfile() and member.name.lower().endswith(".zip"):
                    stream = archive.extractfile(member)
                    if stream is None:
                        raise InventoryError("tar_zip_payload_unreadable")
                    payload = stream.read(MAX_TAR_EXPANDED + 1)
                    if len(payload) > MAX_TAR_EXPANDED:
                        raise InventoryError("nested_zip_payload_limit_exceeded")
                    nested.append((member.name, payload))
                    row["sha256"] = hashlib.sha256(payload).hexdigest()
                entries.append(row)
    except (tarfile.TarError, OSError) as exc:
        raise InventoryError("invalid_tar_archive") from exc
    return ({"path": os.path.abspath(path), "sha256": archive_hash.hexdigest(),
             "size": os.path.getsize(path), "expanded_member_bytes": expanded,
             "casefold_collisions": _casefold_collisions([row["name"] for row in entries]),
             "members": entries}, nested)


def _zip_inventory(name: str, payload: bytes) -> dict:
    entries = []
    names: set[str] = set()
    expanded = 0
    try:
        with zipfile.ZipFile(__import__("io").BytesIO(payload)) as archive:
            infos = archive.infolist()
            if len(infos) > MAX_ZIP_MEMBERS:
                raise InventoryError("zip_member_limit_exceeded")
            for info in infos:
                if not _safe_name(info.filename):
                    raise InventoryError("unsafe_zip_path")
                if info.filename in names:
                    raise InventoryError("duplicate_zip_path")
                names.add(info.filename)
                mode = info.external_attr >> 16
                file_type = stat.S_IFMT(mode)
                is_link = file_type == stat.S_IFLNK
                if file_type not in (0, stat.S_IFREG, stat.S_IFDIR, stat.S_IFLNK):
                    raise InventoryError("unsupported_zip_member_type")
                if info.flag_bits & 0x1:
                    raise InventoryError("encrypted_zip_member")
                if info.file_size < 0 or info.compress_size < 0:
                    raise InventoryError("invalid_zip_size")
                expanded += info.file_size
                if expanded > MAX_ZIP_EXPANDED:
                    raise InventoryError("zip_expanded_size_limit_exceeded")
                with archive.open(info) as stream:
                    if is_link:
                        link_bytes = stream.read(4097)
                        if len(link_bytes) > 4096:
                            raise InventoryError("zip_link_target_too_long")
                        try:
                            link_target = link_bytes.decode("utf-8")
                        except UnicodeDecodeError as exc:
                            raise InventoryError("invalid_zip_link_target") from exc
                        if not _safe_link(info.filename, link_target):
                            raise InventoryError("unsafe_zip_link_target")
                        digest = hashlib.sha256(link_bytes).hexdigest()
                    else:
                        link_target = None
                        digest = _sha256_stream(stream)
                entries.append({"name": info.filename, "size": info.file_size,
                                "compressed_size": info.compress_size,
                                "sha256": digest, "crc_validated": True,
                                "type": "symlink" if is_link else "file",
                                **({"link_target": link_target} if is_link else {})})
    except (zipfile.BadZipFile, OSError, RuntimeError) as exc:
        raise InventoryError("invalid_nested_zip") from exc
    return {"archive_member": name, "size": len(payload),
            "sha256": hashlib.sha256(payload).hexdigest(),
            "expanded_member_bytes": expanded,
            "casefold_collisions": _casefold_collisions([row["name"] for row in entries]),
            "members": entries}


def inventory(path: str) -> dict:
    tar_result, nested = _tar_inventory(path)
    tar_result["nested_zip_archives"] = [_zip_inventory(name, payload)
                                           for name, payload in nested]
    return {"schema": "claritylink-vendor-archive-inventory-v1",
            "validation": "PASS_NO_EXTRACTION_NO_EXECUTION", "archive": tar_result}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", help="path to the original vendor TAR; read-only")
    parser.add_argument("--output", help="optional JSON output path (keep proprietary results private)")
    args = parser.parse_args()
    try:
        result = inventory(args.archive)
    except (InventoryError, OSError) as exc:
        parser.error(str(exc))
    encoded = json.dumps(result, indent=2, sort_keys=True) + "\n"
    if args.output:
        with open(args.output, "x", encoding="utf-8") as target:
            target.write(encoded)
    else:
        print(encoded, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
