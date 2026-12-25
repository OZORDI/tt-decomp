"""store.py: where converted files are written.

    converted/assets/store.bin       pieces of files, one after the other; equal pieces are there once
    converted/assets/PATH.rpf.map    an archive of the game: which pieces it is made of, and what its objects look like
    converted/assets/manifest.json   what each converted file was made from, for the converter only

The game opens an archive by its old name. The host's file layer (src/platform/apple/host_assets.cpp) finds the map and puts
the pieces together, so the code that reads archives stays as it is.

A map, little-endian:

    +0x00  "TTAM", version of this format, version of the converter, number of classes
    +0x10  size of the archive (8 bytes), number of pieces, size of the names
    +0x20  the classes: digest of the host's layout (8 bytes), offset of the name, 0
           the pieces: offset in the archive, size, offset in the store, 8 bytes each; without gaps, in this order.
                       ~0 as the last one: zeros
           the names, each with a zero

Nothing is ever changed in place. New pieces go to the end of the store; a map and the manifest are written next to the old
one and then take its place. After an interruption the end that no manifest knows is cut off.
"""

import hashlib
import json
import os
import struct
from pathlib import Path

FORMAT = 1
ZEROS = (1 << 64) - 1


def replace(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".new")
    with open(temporary, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    os.replace(temporary, path)


class Store:
    def __init__(self, folder):
        self.folder = Path(folder)
        self.folder.mkdir(parents=True, exist_ok=True)
        self.path, self.manifest_path = self.folder / "store.bin", self.folder / "manifest.json"
        self.manifest = {"format": FORMAT, "end": 0, "pieces": {}, "files": {}}
        if self.manifest_path.exists():
            old = json.loads(self.manifest_path.read_text())
            if old.get("format") == FORMAT and self.path.exists() and self.path.stat().st_size >= old["end"]:
                self.manifest = old
        self.pieces, self.files = self.manifest["pieces"], self.manifest["files"]
        self.out = open(self.path, "r+b" if self.path.exists() else "w+b")
        self.out.truncate(self.manifest["end"])
        self.out.seek(self.manifest["end"])
        self.written = self.shared = 0

    def put(self, data):
        """Returns [offset, size] in the store."""
        key = hashlib.sha256(data).hexdigest()
        place = self.pieces.get(key)
        if place is not None:
            self.shared += len(data)
            return place
        end = self.out.tell()
        step = 0x4000 if len(data) >= 0x10000 else 16           # pages of 16 KB, so that a large piece can be mapped
        self.out.write(b"\0" * (-end % step))
        place = self.pieces[key] = [self.out.tell(), len(data)]
        self.out.write(data)
        self.written += len(data)
        return place

    def save(self):
        self.out.flush()
        os.fsync(self.out.fileno())
        self.manifest["end"] = self.out.tell()
        replace(self.manifest_path, json.dumps(self.manifest).encode())

    def unused(self):
        """Bytes of pieces that no file uses any more."""
        used = {tuple(p[2:]) for f in self.files.values() for p in f["pieces"]}
        return sum(size for at, size in map(tuple, self.pieces.values()) if (size, at) not in used)

    def map(self, name, converter, size, pieces, classes):
        """pieces: [(offset, size, offset in the store)], sorted. classes: {name: digest}"""
        whole, at = [], 0
        for offset, length, place in pieces:
            if offset < at:
                raise ValueError(f"{name}: two pieces at 0x{offset:X}")
            if offset > at:
                whole.append((at, offset - at, ZEROS))
            whole.append((offset, length, place))
            at = offset + length
        if at < size:
            whole.append((at, size - at, ZEROS))
        names, table = b"", b""
        for kind, digest in sorted(classes.items()):
            table += struct.pack("<Q2I", int(digest, 16), len(names), 0)
            names += kind.encode() + b"\0"
        head = struct.pack("<4s3IQ2I", b"TTAM", FORMAT, converter, len(classes), size, len(whole), len(names))
        replace(self.folder / (name.lower() + ".map"), head + table + b"".join(struct.pack("<3Q", *p) for p in whole) + names)
