#!/usr/bin/env python3
"""Extract Table Tennis shader microcode from a flat guest memory dump.

Layout evidence: bartando/ttrecomp docs/player_shader_identity_ghidra.md.
The dump must contain the guest object and its referenced microcode. Addresses
and words are guest addresses and big endian, respectively.
"""
import argparse
import hashlib
from pathlib import Path


def extract(dump, base, address, stage, output):
    layout = {"vertex": (0x28, 0x258), "pixel": (0x0C, 0x3C)}
    pointer_offset, size_offset = layout[stage]
    data = dump.read_bytes()

    def read_at(guest_address, length):
        offset = guest_address - base
        if offset < 0 or length < 0 or offset + length > len(data):
            raise ValueError(f"Guest range outside dump: {guest_address:#x}, {length:#x}")
        return data[offset:offset + length]

    def word(guest_address):
        return int.from_bytes(read_at(guest_address, 4), "big")

    pointer = word(address + pointer_offset)
    size = word(address + size_offset)
    if not pointer or not size:
        raise ValueError("Shader has no microcode pointer or length")
    microcode = read_at(pointer, size)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(microcode)
    print(f"{stage} microcode: {size} bytes, SHA256 {hashlib.sha256(microcode).hexdigest()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dump", type=Path)
    parser.add_argument("--base", required=True, type=lambda value: int(value, 0))
    parser.add_argument("--object", required=True, type=lambda value: int(value, 0))
    parser.add_argument("--stage", required=True, choices=("vertex", "pixel"))
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        extract(args.dump, args.base, args.object, args.stage, args.output)
    except ValueError as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
