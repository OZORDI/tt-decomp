#!/usr/bin/env python3
"""Extract FXCs from Table Tennis RPF0 files, including nested archives."""
import argparse
import io
from pathlib import Path
import struct
import zlib


def read_entries(stream, length, label):
    stream.seek(0)
    header = stream.read(20)
    if len(header) != 20 or header[:4] != b"RPF0":
        raise ValueError(f"{label}: not RPF0")
    toc_size, count, _, _ = struct.unpack_from("<IIII", header, 4)
    entry_size = struct.calcsize("<IIII")
    entries_size = count * entry_size
    toc_offset = 2048
    if toc_size < entries_size or toc_offset + toc_size > length:
        raise ValueError(f"{label}: invalid TOC")
    stream.seek(toc_offset)
    entries = stream.read(entries_size)
    names = stream.read(toc_size - entries_size)
    for index in range(count):
        entry = entries[index * entry_size:(index + 1) * entry_size]
        if entry[3] == 0x80:
            continue
        name_offset = int.from_bytes(entry[:3], "little")
        end = names.find(b"\0", name_offset)
        if end < 0:
            raise ValueError(f"{label}: invalid name at entry {index}")
        name = names[name_offset:end].decode("ascii")
        offset, stored, expanded = struct.unpack_from("<III", entry, 4)
        if offset + stored > length:
            raise ValueError(f"{label}: invalid range for {name}")
        yield index, name, offset, stored, expanded


def read_payload(stream, offset, stored, expanded, label):
    stream.seek(offset)
    data = stream.read(stored)
    if len(data) != stored:
        raise ValueError(f"{label}: truncated payload")
    if stored != expanded:
        data = zlib.decompress(data, -15)
    if len(data) != expanded:
        raise ValueError(f"{label}: expanded size mismatch")
    return data


def extract(stream, length, output, label, depth=0):
    if depth > 32:
        raise ValueError(f"{label}: archive nesting limit exceeded")
    # Materialize the TOC before seeking to individual payloads.
    entries = list(read_entries(stream, length, label))
    archives = 1
    shaders = 0
    for index, name, offset, stored, expanded in entries:
        suffix = Path(name.replace("\\", "/")).suffix.lower()
        if suffix not in (".rpf", ".fxc"):
            continue
        data = read_payload(stream, offset, stored, expanded, f"{label}/{name}")
        if data.startswith(b"RPF0"):
            child = output / f"{index:06d}_{Path(name.replace(chr(92), '/')).stem}"
            child_archives, child_shaders = extract(
                io.BytesIO(data), len(data), child, f"{label}/{name}", depth + 1
            )
            archives += child_archives
            shaders += child_shaders
        elif suffix == ".fxc":
            dest = output / f"{index:06d}_{Path(name.replace(chr(92), '/')).name}"
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
            shaders += 1
        else:
            raise ValueError(f"{label}/{name}: nested archive lacks RPF0 magic")
    return archives, shaders


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    sources = [args.source] if args.source.is_file() else sorted(
        path for path in args.source.rglob("*") if path.is_file() and path.suffix.lower() == ".rpf"
    )
    for archive in sources:
        with archive.open("rb") as stream:
            archives, shaders = extract(stream, archive.stat().st_size, args.output / archive.stem, str(archive))
        print(f"{archive.name}: {archives} archives, {shaders} FXCs")


if __name__ == "__main__":
    main()
