"""image.py: turns a resource file into the image of the same objects on the host.

The objects keep their order. Each gets the host's layout: little-endian, pointers of 64 bits that hold an address of 32
bits, as if the file was at the address in its header. The game's own constructors for loaded objects move them, so the
loader only has to read the file. Vertices, indices and textures follow behind the objects.
"""

import bisect
import struct

import numpy as np

from . import rules
from .layout import describe
from .resource import LOOSE, Resource, texture_words
from .texture import Texture, swap


class Image:
    def __init__(self, resource: Resource, host):
        self.r, self.host, self.console = resource, host, resource.layouts
        self._plans = {}
        self.problems = resource.problems
        self._place()
        self.memory = np.zeros(self.end - self.r.base, np.uint8)
        for region, to in self.placed:
            self._convert(region, to)
        self._blobs()

    # ── Places ───────────────────────────────────────────────────────────────────────────────────

    def _place(self):
        self.placed, self.starts, last = [], [], None
        at = self.r.base + 0x20
        for region in self.r.sorted:
            if last is not None and region.address < last.address + last.size:
                if region.address + region.size > last.address + last.size:
                    self.problems[f"{region.user} and {last.user} overlap"] += 1
                continue
            size = region.size if region.kind[0] in LOOSE else self.host.size(self._other(region.kind)) * region.count
            if region.kind[0] == "class" and region.kind[1] in rules.TAILS:
                first, end = self.r.tail(region.address, region.kind[1])
                size = max(size, self.host.offset(region.kind[1], rules.TAILS[region.kind[1]]) + end - first)
            alignment = 16 if region.address % 16 == 0 else 1 if region.kind[0] == "text" else 2 if region.kind[0] == "actions" else 8
            at = (at + alignment - 1) // alignment * alignment
            self.placed.append((region, at))
            self.starts.append(region.address)
            at += size
            last = region
        self.end = at

    def _other(self, kind):
        """A type of the console as the host has it."""
        if kind[0] == "pointer":
            return ["pointer", kind[1], self.host.pointer_size]
        if kind[0] == "array":
            return ["array", self._other(kind[1]), kind[2]]
        return kind

    def map(self, address, user=""):
        """Where something that the console has at an address is on the host."""
        if address == 0 or not self.r.base <= address < self.r.base + self.r.size:
            return 0
        i = bisect.bisect_right(self.starts, address) - 1
        if i >= 0:
            region, to = self.placed[i]
            offset = address - region.address
            if offset < region.size:
                if region.kind[0] in LOOSE:
                    return to + offset
                size = self.console.size(region.kind)
                return to + offset // size * self.host.size(self._other(region.kind)) + self._inside(region.kind, offset % size)
        self.problems[f"{user} leads to something that is not converted"] += 1
        return 0

    def _inside(self, kind, offset):
        if offset == 0:
            return 0
        if kind[0] == "array":
            size = self.console.size(kind[1])
            return offset // size * self.host.size(self._other(kind[1])) + self._inside(kind[1], offset % size)
        if kind[0] == "class":
            for a, b in self._pairs(kind[1]):
                if "bits" not in a and a["offset"] <= offset < a["offset"] + self.console.size(a["type"]):
                    return b["offset"] + self._inside(a["type"], offset - a["offset"])
        return offset

    def _pairs(self, name):
        """The members of a class on both sides."""
        theirs = {}
        for m in self.host.classes[name]["members"]:
            theirs.setdefault(m["name"], []).append(m)
        pairs = [(m, theirs[m["name"]].pop(0)) for m in self.console.classes[name]["members"] if theirs.get(m["name"])]
        if len(pairs) != len(self.console.classes[name]["members"]) and name not in rules.EMPTY_ON_HOST:
            self.problems[f"{name} has members that the host's class does not have"] += 1
        return pairs

    # ── Values ───────────────────────────────────────────────────────────────────────────────────

    def plan(self, kind):
        """(plain, bits, pointers): what to copy of one object. Neighbours of the same size are one entry."""
        key = describe(kind)
        if key not in self._plans:
            plain, fields, pointers = [], [], []
            self._collect(kind, 0, 0, plain, fields, pointers)
            merged = []
            for a, b, size, count in sorted(plain):
                if merged and merged[-1][2] == size and merged[-1][0] + size * merged[-1][3] == a \
                        and merged[-1][1] + size * merged[-1][3] == b:
                    merged[-1][3] += count
                else:
                    merged.append([a, b, size, count])
            self._plans[key] = merged, fields, pointers
        return self._plans[key]

    def _collect(self, kind, a, b, plain, fields, pointers):
        if kind[0] == "base":
            plain.append((a, b, kind[2], 1))
        elif kind[0] in ("pointer", "function"):
            pointers.append((a, b, 8))
        elif kind[0] == "address":
            pointers.append((a, b, 4))
        elif kind[0] == "array":
            if kind[1][0] == "base":
                plain.append((a, b, kind[1][2], kind[2]))
            else:
                x, y = self.console.size(kind[1]), self.host.size(self._other(kind[1]))
                for i in range(kind[2]):
                    self._collect(kind[1], a + i * x, b + i * y, plain, fields, pointers)
        else:
            for m, n in self._pairs(kind[1]):
                if "bits" in m:
                    size = m["type"][2]
                    first, theirs = m["bit"] % (size * 8), n["bit"] % (size * 8)
                    fields.append((a + m["bit"] // 8 // size * size, b + n["bit"] // 8 // size * size, size,
                                   size * 8 - first - m["bits"], theirs, m["bits"]))
                else:
                    inner, count = (m["type"][1], m["type"][2]) if m["type"][0] == "array" else (m["type"], 1)
                    if inner[0] == "base" and m["name"].startswith(("m_p", "m_address")) and inner[2] == 4:
                        pointers += [(a + m["offset"] + 4 * i, b + n["offset"] + 4 * i, 4) for i in range(count)]
                        # addresses in integers
                    self._collect(m["type"], a + m["offset"], b + n["offset"], plain, fields, pointers)

    def _convert(self, region, to):
        at, out = region.address - self.r.base, to - self.r.base
        source = np.frombuffer(self.r.data, np.uint8, region.size, at)
        if region.kind[0] == "class" and region.kind[1] in rules.SIZES:         # the rest of the host's object is zero
            source = np.concatenate([source, np.zeros(self.console.size(region.kind) - region.size, np.uint8)])
        if region.kind[0] in LOOSE:
            self.memory[out:out + region.size] = source
            if region.kind[0] == "actions":             # only the counter is a number of the console
                self.memory[out:out + 2] = source[1::-1]
            return
        if region.kind[0] == "class" and region.kind[1] in rules.TAILS:
            first, end = self.r.tail(region.address, region.kind[1])
            place = out + self.host.offset(region.kind[1], rules.TAILS[region.kind[1]])
            self.memory[place:place + end - first] = source[first:end]
            source = source[:self.console.size(region.kind)]
        a, b, n = self.console.size(region.kind), self.host.size(self._other(region.kind)), region.count
        source, target = source.reshape(n, a), self.memory[out:out + b * n].reshape(n, b)
        plain, fields, pointers = self.plan(region.kind)
        for x, y, size, count in plain:
            values = source[:, x:x + size * count].reshape(n, count, size)
            target[:, y:y + size * count] = values[:, :, ::-1].reshape(n, -1)
        for x, y, size, shift, theirs, width in fields:
            numbers = source[:, x:x + size].astype(np.uint64)
            word = sum(numbers[:, i] << np.uint64(8 * (size - 1 - i)) for i in range(size))
            word = (word >> np.uint64(shift) & np.uint64((1 << width) - 1)) << np.uint64(theirs)
            for i in range(size):
                target[:, y + i] |= (word >> np.uint64(8 * i) & np.uint64(255)).astype(np.uint8)
        links = self.r.links
        for x, y, size in pointers:
            for i in range(n):
                address = links.get(region.address + i * a + x) if i * a + x < region.size else None    # not the next object's
                end = self.r.ends.get(region.address + i * a + x) if i * a + x < region.size else None
                if end is not None and end[1]:
                    begin, before = end
                    kind = next(g.kind for g in self.r.at[begin] if g.count >= before)
                    struct.pack_into("<Q", self.memory, out + i * b + y,
                                     self.map(begin, region.user) + before * self.host.size(self._other(kind)))
                elif address is not None:
                    struct.pack_into("<Q" if size == 8 else "<I", self.memory, out + i * b + y, self.map(address, region.user))

    # ── Vertices, indices, textures ──────────────────────────────────────────────────────────────

    def _blobs(self):
        self.pieces = []                                # (offset in the image, bytes)
        at, done = self.end, {}
        r = self.r

        def put(data, alignment):
            nonlocal at
            at = (at + alignment - 1) // alignment * alignment
            self.pieces.append((at - r.base, data))
            at += len(data)
            return at - len(data)

        def memory(address, size):
            if not (r.base <= address and address + size <= r.base + r.size):
                raise ValueError(f"0x{address:X}+0x{size:X} is outside of the file")
            return r.data[address - r.base:address - r.base + size]

        def word(address, value):
            struct.pack_into("<I", self.memory, self.map(address, "a buffer") - r.base, value)

        for kind, address, size, o in sorted(r.blobs, key=lambda b: ("indices", "vertices", "texture").index(b[0])):
            if kind == "texture":
                t = Texture(texture_words(o))
                key = (t.address, t.mip_address)
                if key not in done:
                    base, mips = t.write(t.read(memory))
                    done[key] = put(base, 4096), put(mips, 4096) if mips else 0
                word(o["at"] + 0x14, done[key][0] | t.words[1] & 0xFFF)
                word(o["at"] + 0x24, done[key][1] | t.words[5] & 0xFFF)
                continue
            if (kind, address) not in done:
                data = memory(address, size)
                if kind == "indices":
                    data = np.frombuffer(data, np.uint8).reshape(-1, o["m_indexSize"])[:, ::-1].tobytes()
                else:
                    data = self._vertices(np.frombuffer(data, np.uint8), o)
                done[kind, address] = put(data, 16)
            word(self.r.value(o["at"] + (0xC if kind == "indices" else 0x10), ["base", "uint", 4]) + 0xC,
                 done[kind, address] | (3 if kind == "vertices" else 0))
        self.size = at - r.base

    def _vertices(self, data, o):
        """Halves of 16 bits are turned one by one, everything else is made of words of 32 bits."""
        r, stride = self.r, o["m_stride"]
        fvf = r.value(o["at"] + 8, ["base", "uint", 4])
        formats = sum(r.value(fvf + 4 + 2 * i, ["base", "uint", 2]) << 16 * i for i in range(6))
        channels = r.value(fvf, ["base", "uint", 4])
        whole = len(data) // 4 * 4
        out = np.concatenate([swap(data[:whole], 2), data[whole:]])
        count = len(data) // stride
        table, source = out[:count * stride].reshape(count, stride), data[:count * stride].reshape(count, stride)
        for channel in range(30):
            if channels >> channel & 1 and formats >> 3 * channel & 7 in (6, 7):
                at, size = r.data[o["at"] - r.base + 0x20 + channel], 4 if formats >> 3 * channel & 7 == 6 else 8
                table[:, at:at + size] = source[:, at:at + size].reshape(count, -1, 2)[:, :, ::-1].reshape(count, size)
        return out.tobytes()

    def layouts(self):
        """{class: digest of its host layout} for each class that has an object in the file. The digest of the root alone would
        not do: it covers what is inside a class, not what the class points to."""
        names = {region.kind[1] for region in self.r.sorted if region.kind[0] == "class"}
        return {name: self.host.digest(name) for name in sorted(names)}

    def pack(self, mark):
        """[(offset in the file, bytes)]: the header as the game reads it, big-endian, then the objects, then the pieces."""
        header = struct.pack(">4s3I", b"csrr", self.r.version, self.r.base, self.size) + struct.pack(">4I", mark, 0, 0, 0)
        return [(0, header + self.memory[0x20:].tobytes()), *self.pieces]

    def bytes(self):
        out = bytearray(self.size)
        out[:len(self.memory)] = self.memory.tobytes()
        for offset, data in self.pieces:
            out[offset:offset + len(data)] = data
        return bytes(out)
