"""rpf.py: reads the archives of the game (RPF0).

    python3 -m tools.assets.rpf ARCHIVE_OR_FOLDER...     lists types, numbers and sizes

Format, all numbers little-endian (the game: fiPackfile::Load 0x822E4110, OpenEntry 0x822E4488 and Read 0x822E4C08
in src/rage/io/fiPackfile.cpp):

    +0x000  "RPF0", size of the index, number of entries, two words that are not needed
    +0x800  the entries, 16 bytes each, then the names

    entry   +0  24 bits offset of the name, 8 bits: 0x80 = a folder
            file:    +4 offset in the archive, +8 stored size, +12 full size; if they differ, the data is raw deflate
            folder:  +4 number of the first entry in it, +8 their count, +12 the same again

Entry 0 is the top folder. A file can be another archive.
"""

import mmap
import struct
import sys
import zlib
from collections import Counter
from pathlib import Path

HEADER = 0x800
FOLDER = 0x80


class Entry:
    __slots__ = ("path", "offset", "stored", "size")

    def __init__(self, path, offset, stored, size):
        self.path, self.offset, self.stored, self.size = path, offset, stored, size


class Archive:
    """One archive. `data` is anything with slices: a mapped file or the bytes of an archive inside another one."""

    def __init__(self, data, name=""):
        self.data, self.name = data, name
        if bytes(data[:4]) != b"RPF0":
            raise ValueError(f"{name}: not an RPF0 archive")
        index_size, count = struct.unpack_from("<II", data, 4)
        if index_size < count * 16 or HEADER + index_size > len(data):
            raise ValueError(f"{name}: the index does not fit into the file")
        self._raw = [struct.unpack_from("<IIII", data, HEADER + 16 * i) for i in range(count)]
        self._names = bytes(data[HEADER + 16 * count:HEADER + index_size])
        self.entries = []
        if count:
            self._folder(0, "", 0)

    @classmethod
    def open(cls, path):
        with open(path, "rb") as f:
            return cls(mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ), str(path))

    def _name(self, word):
        start = word & 0xFFFFFF
        end = self._names.find(b"\0", start)
        if end < 0:
            raise ValueError(f"{self.name}: a name does not end")
        return self._names[start:end].decode("latin-1").replace("\\", "/")

    def _folder(self, index, prefix, depth):
        _, first, count, _ = self._raw[index]
        if depth > 32 or first + count > len(self._raw):
            raise ValueError(f"{self.name}: folder {index} is not right")
        for i in range(first, first + count):
            word, a, b, c = self._raw[i]
            path = prefix + self._name(word)
            if word >> 24 == FOLDER:
                self._folder(i, path + "/", depth + 1)
            else:
                if a + b > len(self.data):
                    raise ValueError(f"{self.name}: {path} lies outside the archive")
                self.entries.append(Entry(path, a, b, c))

    def read(self, entry):
        data = self.data[entry.offset:entry.offset + entry.stored]
        if entry.stored != entry.size:
            data = zlib.decompress(data, -15)
        if len(data) != entry.size:
            raise ValueError(f"{self.name}: {entry.path} has {len(data)} bytes, not {entry.size}")
        return data

    def head(self, entry, count):
        """The first bytes, without unpacking everything."""
        data = self.data[entry.offset:entry.offset + entry.stored]
        if entry.stored != entry.size:
            return zlib.decompressobj(-15).decompress(data[:4096], count)
        return bytes(data[:count])

    def walk(self, prefix=""):
        """(path, archive, entry) of every file, archives inside archives included."""
        for entry in self.entries:
            path = prefix + entry.path
            is_archive = entry.stored == entry.size and bytes(self.data[entry.offset:entry.offset + 4]) == b"RPF0"
            if not is_archive and entry.path.lower().endswith(".rpf"):
                is_archive = True
            if is_archive:
                yield from Archive(self.read(entry), path).walk(path + "/")
            else:
                yield path, self, entry


def main():
    count, stored, size, magic = Counter(), Counter(), Counter(), {}
    for argument in map(Path, sys.argv[1:]):
        for path in sorted(argument.rglob("*.rpf")) if argument.is_dir() else [argument]:
            for name, archive, entry in Archive.open(path).walk():
                kind = Path(name).suffix.lower() or "(none)"
                count[kind] += 1
                stored[kind] += entry.stored
                size[kind] += entry.size
                magic.setdefault(kind, Counter())[archive.head(entry, 4)] += 1
    for kind, number in count.most_common():
        print(f"{kind:12} {number:6} {stored[kind]:12} {size[kind]:12}  "
              + ", ".join(f"{m.hex()} x{n}" for m, n in magic[kind].most_common(4)))


if __name__ == "__main__":
    main()
