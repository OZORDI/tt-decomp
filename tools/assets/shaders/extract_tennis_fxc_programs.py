#!/usr/bin/env python3
"""Carve Table Tennis Xenos shader containers from extracted FXCs."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def programs(data):
    cursor = 0
    while True:
        offset = data.find(bytes.fromhex("102a0e"), cursor)
        if offset < 0:
            return
        cursor = offset + len(bytes.fromhex("102a0e"))
        if offset + struct.calcsize(">III") > len(data):
            continue
        flags, virtual, physical = struct.unpack_from(">III", data, offset)
        size = virtual + physical
        if flags not in (0x102A0E00, 0x102A0E01):
            continue
        if virtual < struct.calcsize(">9I") or not physical or size > len(data) - offset:
            continue
        metadata = data[offset:offset + virtual]
        stage = "vertex" if flags & 1 else "pixel"
        marker = b"vs_3_0\0" if stage == "vertex" else b"ps_3_0\0"
        if marker not in metadata:
            raise ValueError(f"Stage marker missing at {offset:#x}")
        yield offset, stage, virtual, physical, data[offset:offset + size]
        cursor = offset + size


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    files = [args.source] if args.source.is_file() else sorted(args.source.rglob("*.fxc"))
    if not files:
        parser.error("No FXCs found")
    args.output.mkdir(parents=True, exist_ok=True)
    records = []
    unique = set()
    for file in files:
        count = 0
        for offset, stage, virtual, physical, blob in programs(file.read_bytes()):
            digest = hashlib.sha256(blob).hexdigest()
            relative = Path(stage) / (digest + ".bin")
            dest = args.output / relative
            dest.parent.mkdir(parents=True, exist_ok=True)
            if not dest.exists():
                dest.write_bytes(blob)
            unique.add((stage, digest))
            records.append({"source": str(file.relative_to(args.source)) if args.source.is_dir() else file.name,
                            "offset": offset, "stage": stage, "virtual_size": virtual,
                            "physical_size": physical, "sha256": digest, "output": str(relative)})
            count += 1
        if not count:
            raise ValueError(f"No recognized shader containers in {file}")
    (args.output / "manifest.json").write_text(json.dumps(records, indent=2) + "\n")
    print(f"{len(files)} FXCs, {len(records)} containers, {len(unique)} unique containers")


if __name__ == "__main__":
    main()
