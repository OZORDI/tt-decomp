"""check.py: proves that a converted resource file has the values of the original.

    python3 -m tools.assets.check ARCHIVE NAME ROOT

The host's side is not read with the converter's tables. This tool writes a C++ program that includes the game's headers
(types.cpp) and src/platform/xgraphics.cpp, reads the converted image through the real classes, member by member as the
host's compiler places them, and writes down every value. That is compared with the big-endian bytes of the original:

- plain members: the same bits (so a NaN counts too); bit fields: the same number
- pointers: lead to the converted copy of the object, element and member that they lead to in the original
- vertices and indices: the same numbers for each channel; a vertex must be covered by its channels
- textures: the same blocks at the places where the host's own GetLevelLayout looks for them

What it does not prove: that the headers describe the console's classes rightly (their static_asserts and the original's
code do that), the order of the texture tiles (checked by looking at pictures), and that the game accepts the file.
"""

import struct
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

import numpy as np

from . import rules
from .image import Image
from .layout import ROOT, Layouts, describe
from .resource import LOOSE, Resource, texture_words
from .texture import Texture

# Addresses of the graphics chip: they get new values, which are checked with the buffers and textures.
MOVED = {("D3DBuffer", "m_address"), ("D3DResource", "m_address"), ("D3DResource", "m_mipAddress")}


def _var_member(console, at):
    """grmShaderVar: which member of the union is in use (0x820F6210)."""
    kind = int(struct.unpack_from(">I", console, at + 0x14)[0])
    return "m_pTexture" if kind == 6 else "m_pRows" if kind in (8, 9) else "m_floats"


# {start of the union's name: function that names the member in use}. Only that one is compared.
ACTIVE = {"grmShaderVar::": _var_member, "FXLConstant": lambda console, at: "f"}


class Leaf:
    """A member without members of its own. offset: on the console."""
    def __init__(self, kind, path, offset, size, owner, name, bits=None):
        self.kind, self.path, self.offset, self.size, self.owner, self.name, self.bits = kind, path, offset, size, owner, name, bits


def leaves(console, kind, path="o", offset=0, owner="", name=""):
    if kind[0] == "base":
        yield Leaf("plain", path, offset, kind[2], owner, name)
    elif kind[0] in ("pointer", "function", "address"):
        yield Leaf("pointer", path, offset, 4, owner, name)
    elif kind[0] == "array":
        size = console.size(kind[1])
        for i in range(kind[2]):
            yield from leaves(console, kind[1], f"{path}[{i}]", offset + i * size, owner, name)
    elif kind[1].startswith("std::vector<"):
        for m in console.classes[kind[1]]["members"]:           # three pointers, private on the host
            yield Leaf("pointer", f"reinterpret_cast<void* const*>(&({path}))[{m['offset'] // 4}]", offset + m["offset"], 4,
                       kind[1], m["name"])
    elif kind[1].startswith("std::array<"):
        yield from leaves(console, console.classes[kind[1]]["members"][0]["type"], path, offset, kind[1], name)
    elif kind[1] not in rules.EMPTY_ON_HOST:
        for m in console.classes[kind[1]]["members"]:
            if m["name"].startswith("_vptr$"):                  # the constructors write it; other objects can lead here
                yield Leaf("start", path, offset + m["offset"], 0, owner, name)
                continue
            to = m["type"]
            if m["name"] == "(base)":
                yield from leaves(console, to, f"((const {to[1]}&){path})", offset + m["offset"], owner, name)
            elif m["name"] == "":
                yield from leaves(console, to, path, offset + m["offset"], kind[1], name)
            elif "bits" in m:
                yield Leaf("bits", f"{path}.{m['name']}", offset, to[2], kind[1], m["name"], (m["bit"], m["bits"]))
            else:
                yield from leaves(console, to, f"{path}.{m['name']}", offset + m["offset"], kind[1], m["name"])


HEAD = """#include "%s"
#include "%s"
#include <cstdio>
#include <cstdlib>
#include <vector>
static FILE* s_out;
template <class T> static void Raw(const T& v) { std::fwrite(&v, sizeof(v), 1, s_out); }
static void Number(unsigned long long v) { std::fwrite(&v, 8, 1, s_out); }
static void Place(const void* o, const void* member) {
    Number(static_cast<const char*>(member) - static_cast<const char*>(o));
}
static char* s_image;
static unsigned long long s_base;
template <class T> static const T* At(unsigned long long address) { return reinterpret_cast<const T*>(s_image + (address - s_base)); }
"""

MAIN = """
int main(int argc, char** argv) {
    // IMAGE BASE ORDERS OUT
    FILE* file = std::fopen(argv[1], "rb");
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::rewind(file);
    s_image = static_cast<char*>(std::aligned_alloc(16384, (size + 16383) / 16384 * 16384));
    if (std::fread(s_image, 1, size, file) != static_cast<size_t>(size)) return 2;
    std::fclose(file);
    s_base = std::strtoull(argv[2], nullptr, 0);
    s_out = std::fopen(argv[4], "wb");
    FILE* orders = std::fopen(argv[3], "r");
    int type;
    unsigned long long address;
    long count;
    while (std::fscanf(orders, "%d %llu %ld", &type, &address, &count) == 3) Dump(type, address, count);
    return std::fclose(s_out) == 0 && argc == 5 ? 0 : 3;
}
"""

TEXTURE = """
static void Levels(unsigned long long address) {
    D3DResource& texture = *const_cast<D3DResource*>(At<D3DResource>(address));
    Number(texture.m_address & 0xFFFFF000u);
    Number(texture.m_mipAddress & 0xFFFFF000u);
    for (unsigned level = 0; level <= (texture.m_levels >> 6 & 15); ++level) {
        const host::LevelLayout layout = host::GetLevelLayout(texture, level);
        Number(layout.m_offset); Number(layout.m_rowPitch); Number(layout.m_slicePitch);
        Number(layout.m_blocksWide); Number(layout.m_blocksHigh); Number(layout.m_blockBytes);
    }
}
"""


def spelled(kind):
    if kind[0] == "class":
        return kind[1]
    if kind[0] == "pointer":
        return "void*"
    if kind[0] == "address":
        return "uint32_t"
    if kind[0] == "base":
        return {"float4": "float", "float8": "double"}.get(kind[1] + str(kind[2]), f"uint{8 * kind[2]}_t")
    raise ValueError(kind)


class Check:
    def __init__(self, resource, image, damage=None):
        """damage: changes the bytes of the image before it is read, to test this check"""
        self.r, self.image, self.console = resource, image, resource.layouts
        self.memory = image.bytes() if damage is None else damage(bytearray(image.bytes()))
        self.failures, self.dropped, self.counts = Counter(), Counter(), Counter()
        self.first = {}
        self.types = {}
        for region, _ in image.placed:
            if region.kind[0] not in LOOSE:
                self.types.setdefault(describe(region.kind), (len(self.types), region.kind))
        self.leaves = {name: list(leaves(self.console, kind)) for name, (_, kind) in self.types.items()}
        self.run()
        self.places()
        for region, to in image.placed:
            self.region(region, to)
        self.blobs()

    def fail(self, what, detail):
        self.failures[what] += 1
        self.first.setdefault(what, detail)

    # ── The program ──────────────────────────────────────────────────────────────────────────────

    def run(self):
        code = [HEAD % (ROOT / "tools/assets/types.cpp", ROOT / "src/platform/xgraphics.cpp")]
        cases = []
        for name, (number, kind) in self.types.items():
            members = self.leaves[name]
            values, places = [], []
            for leaf in members:
                if leaf.kind == "start":
                    places.append(f"    Place(&o, &({leaf.path}));")
                    continue
                if leaf.kind == "bits":
                    values.append(f"    Number(static_cast<unsigned long long>({leaf.path}) & {(1 << leaf.bits[1]) - 1}ull);")
                    continue
                if leaf.kind == "plain":
                    values.append(f"    static_assert(sizeof({leaf.path}) == {leaf.size}, \"{leaf.owner}.{leaf.name}\");")
                    values.append(f"    Raw({leaf.path});")
                else:
                    values.append(f"    Number((unsigned long long)({leaf.path}));")
                places.append(f"    Place(&o, &({leaf.path}));")
            code.append(f"using T{number} = {spelled(kind)};\nstatic void Values(const T{number}& o, Is<{number}>) {{\n"
                        + "\n".join(values) + f"\n}}\nstatic void Places(const T{number}& o, Is<{number}>) {{\n"
                        + "\n".join(places) + "\n}\n")
            cases.append(f"    case {number}: {{ const T{number}* p = At<T{number}>(address); if (count < 0) {{ Number(sizeof(T{number})); "
                         f"Places(*p, Is<{number}>()); }} for (long i = 0; i < count; ++i) Values(p[i], Is<{number}>()); break; }}")
        code.insert(1, "template <int N> struct Is {};\n" + TEXTURE)
        code.append("static void Dump(int type, unsigned long long address, long count) {\n    if (type < 0) { Levels(address); return; }\n"
                    "    switch (type) {\n" + "\n".join(cases) + "\n    }\n}\n" + MAIN)
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            (folder / "check.cpp").write_text("".join(code))
            made = subprocess.run(["xcrun", "clang++", "-std=gnu++17", "-w", "-O0", "-fno-access-control", "-DTT_PLATFORM_PC=1",
                                   "-Iinclude", "-Isrc", "-Isrc/include", "-Isrc/platform", str(folder / "check.cpp"),
                                   "-Wl,-undefined,dynamic_lookup", "-o", str(folder / "check")],
                                  cwd=ROOT, capture_output=True, text=True)
            if made.returncode:
                raise SystemExit("the program does not compile:\n" + "\n".join(
                    line for line in made.stderr.splitlines() if "error" in line or "Undefined" in line)[:4000])
            textures = [o["at"] for kind, _, _, o in self.r.blobs if kind == "texture"]
            orders = [f"{number} {self.r.base + 0x20} -1" for number, _ in self.types.values()]
            orders += [f"{self.types[describe(g.kind)][0]} {to} {g.count}" for g, to in self.image.placed if g.kind[0] not in LOOSE]
            orders += [f"-1 {self.host_address(at)} 0" for at in textures]
            (folder / "image").write_bytes(self.memory)
            (folder / "orders").write_text("\n".join(orders) + "\n")
            done = subprocess.run([str(folder / "check"), str(folder / "image"), hex(self.r.base), str(folder / "orders"),
                                   str(folder / "out")], capture_output=True, text=True)
            if done.returncode:
                raise SystemExit(f"the program ended with {done.returncode} {done.stderr[:500]}")
            self.out, self.at = (folder / "out").read_bytes(), 0

    def numbers(self, count):
        values = np.frombuffer(self.out, "<u8", count, self.at)
        self.at += 8 * count
        return [int(v) for v in values]

    # ── Places ───────────────────────────────────────────────────────────────────────────────────

    def places(self):
        """Size of each type and offset of each member, as the host's compiler has them. No two objects may overlap."""
        self.sizes, self.offsets = {}, {}
        for name in self.types:
            self.sizes[name] = self.numbers(1)[0]
            members = [leaf for leaf in self.leaves[name] if leaf.kind != "bits"]
            self.offsets[name] = {}
            for leaf, place in zip(members, self.numbers(len(members))):
                self.offsets[name].setdefault(leaf.offset, place)
        end = self.r.base + 0x20
        for region, to in sorted(self.image.placed, key=lambda p: p[1]):
            size = region.size if region.kind[0] in LOOSE else self.sizes[describe(region.kind)] * region.count
            if region.kind[0] == "class" and region.kind[1] in rules.TAILS:
                first, last = self.r.tail(region.address, region.kind[1])
                size = max(size, self.offsets[describe(region.kind)][first] + last - first)
            if to < end:
                self.fail("two objects at the same place", f"{region.user} at 0x{to:X}")
            end = to + size
        for offset, data in sorted(self.image.pieces, key=lambda p: p[0]):
            if self.r.base + offset < end:
                self.fail("a buffer lies on something else", hex(offset))
            end = self.r.base + offset + len(data)
        self.starts = np.array([g.address for g, _ in self.image.placed])

    def host_address(self, address):
        return dict((g.address, to) for g, to in self.image.placed)[address] if not hasattr(self, "_first") else self._first[address]

    def expected(self, address):
        """Where the host must have what the console has at an address; None if it is not in the image."""
        i = int(np.searchsorted(self.starts, address, "right")) - 1
        if i < 0:
            return None
        region, to = self.image.placed[i]
        offset = address - region.address
        if offset >= region.size:
            return None
        if region.kind[0] in LOOSE:
            return to + offset
        name = describe(region.kind)
        size = self.console.size(region.kind)
        inside = 0 if offset % size == 0 else self.offsets[name].get(offset % size)
        return None if inside is None else to + offset // size * self.sizes[name] + inside

    # ── Values ───────────────────────────────────────────────────────────────────────────────────

    def region(self, region, to):
        r = self.r
        at = region.address - r.base
        if region.kind[0] in LOOSE:
            source = r.data[at:at + region.size]
            if region.kind[0] == "actions":
                source = source[1::-1] + source[2:]
            if source != self.memory[to - r.base:to - r.base + region.size]:
                self.fail("a text is different", region.user)
            self.counts["texts"] += 1
            return
        name, size, n = describe(region.kind), self.console.size(region.kind), region.count
        if region.kind[0] == "class" and region.kind[1] in rules.TAILS:
            first, last = r.tail(region.address, region.kind[1])
            place = to - r.base + self.offsets[name][first]
            if r.data[at + first:at + last] != self.memory[place:place + last - first]:
                self.fail("the text at the end is different", region.user)
            self.counts["texts"] += 1
        source = np.frombuffer(r.data, np.uint8, min(region.size, size * n), at)
        if len(source) < size * n:                              # rules.SIZES: the rest is zero
            source = np.concatenate([source, np.zeros(size * n - len(source), np.uint8)])
        source = source.reshape(n, size)
        members = [leaf for leaf in self.leaves[name] if leaf.kind != "start"]
        width = sum(leaf.size if leaf.kind == "plain" else 8 for leaf in members)
        host = np.frombuffer(self.out, np.uint8, width * n, self.at).reshape(n, width)
        self.at += width * n
        x = 0
        for leaf in members:
            step = leaf.size if leaf.kind == "plain" else 8
            theirs, x = host[:, x:x + step], x + step
            label = f"{leaf.owner}.{leaf.name}"
            if (leaf.owner, leaf.name) in MOVED:
                continue
            union = next((f for start, f in ACTIVE.items() if leaf.owner.startswith(start)), None)
            if leaf.kind == "bits":
                first, count = leaf.bits
                word = np.zeros(n, np.uint64)
                start = first // 8 // leaf.size * leaf.size
                for i in range(leaf.size):
                    word = word << np.uint64(8) | source[:, leaf.offset + start + i].astype(np.uint64)
                shift = leaf.size * 8 - (first - start * 8) - count
                ours = word >> np.uint64(shift) & np.uint64((1 << count) - 1)
                self.compare(label, ours == theirs.copy().view("<u8")[:, 0], region, "bit fields")
                continue
            links = [r.links.get(region.address + i * size + leaf.offset) if leaf.size == 4 and i * size + leaf.offset < region.size
                     else None for i in range(n)]
            for i, link in enumerate(links):
                if union and union(r.data, at + i * size) != leaf.name:
                    continue
                value = int.from_bytes(theirs[i].tobytes(), "little")
                original = int.from_bytes(source[i, leaf.offset:leaf.offset + leaf.size].tobytes(), "big")
                if link is None and leaf.kind == "plain":
                    if value != original:
                        self.fail(f"{label} has another value", f"{region.user}[{i}]: 0x{original:X}, host 0x{value:X}")
                    self.counts["plain values"] += 1
                    continue
                self.counts["pointers"] += 1
                end = r.ends.get(region.address + i * size + leaf.offset)
                if end and end[1]:                              # behind the last element of an array
                    begin, before = end
                    kind = next(g.kind for g, _ in self.image.placed if g.address == begin)
                    want = self.expected(begin) + before * self.sizes[describe(kind)]
                    if value != want:
                        self.fail(f"{label} is not the end of its array", f"{region.user}[{i}]: host 0x{value:X}, not 0x{want:X}")
                    continue
                want = self.expected(original) if link else 0
                if original and not link:
                    self.dropped[label + (", LEADS INTO THE FILE" if r.base <= original < r.base + r.size else "")] += 1
                elif link and want is None:
                    if r.base <= original < r.base + r.size:
                        self.fail(f"{label} leads to something that is not in the image", f"0x{original:X}")
                    else:
                        self.dropped[f"{label} (outside of the file)"] += 1
                    want = 0
                if value != want:
                    self.fail(f"{label} leads to another place", f"{region.user}[{i}]: 0x{original:X} should be 0x{want or 0:X}, "
                              f"host 0x{value:X}")

    def compare(self, label, same, region, what):
        self.counts[what] += len(same)
        if not same.all():
            self.fail(f"{label} has another value", f"{region.user}[{int(np.flatnonzero(~same)[0])}]")

    # ── Buffers and textures ─────────────────────────────────────────────────────────────────────

    def blobs(self):
        r = self.r
        self._first = {g.address: to for g, to in self.image.placed}
        for kind, address, size, o in r.blobs:
            if kind == "texture":
                self.texture(o)
                continue
            field = 0xC if kind == "indices" else 0x10
            buffer = r.value(o["at"] + field, ["base", "uint", 4])
            offset = self.offsets["D3DBuffer"][next(n.offset for n in self.leaves["D3DBuffer"] if n.name == "m_address")]
            word = struct.unpack_from("<I", self.memory, self._first[buffer] - r.base + offset)[0]
            if word & 3 != o["buffer"]["m_address"] & 3:
                self.fail(f"{kind}: the lower bits of the address", hex(word))
            host = np.frombuffer(self.memory, np.uint8, size, (word & ~3) - r.base)
            console = np.frombuffer(r.data, np.uint8, size, address - r.base)
            if kind == "indices":
                step = o["m_indexSize"]
                same = (console.view(f">u{step}") == host.view(f"<u{step}"))
                if not same.all():
                    self.fail("indices have other values", f"at 0x{address:X}")
                self.counts["indices"] += len(same)
            else:
                self.vertices(console, host, o, address)

    def vertices(self, console, host, o, address):
        r, stride = self.r, o["m_stride"]
        fvf = r.value(o["at"] + 8, ["base", "uint", 4])
        channels = r.value(fvf, ["base", "uint", 4])
        count = len(console) // stride
        a, b = console[:count * stride].reshape(count, stride), host[:count * stride].reshape(count, stride)
        covered = np.zeros(stride, bool)
        for channel in range(30):
            if not channels >> channel & 1:
                continue
            word, shift = divmod(channel * 3, 16)               # as grcFvf::GetFormat 0x820F39E0
            format_ = r.value(fvf + 4 + 2 * word, ["base", "uint", 2]) >> shift & 7
            if shift > 13:
                format_ |= r.value(fvf + 6 + 2 * word, ["base", "uint", 2]) << 16 - shift & 7
            at, size = r.data[o["at"] - r.base + 0x20 + channel], (4, 8, 12, 16, 4, 4, 4, 8)[format_]
            step = 2 if format_ in (6, 7) else 4
            if covered[at:at + size].any() or at + size > stride:
                self.fail("channels of a vertex overlap", f"stride {stride}, channel {channel}")
                continue
            covered[at:at + size] = True
            ours = a[:, at:at + size].copy().view(f">u{step}")
            if not (ours == b[:, at:at + size].copy().view(f"<u{step}")).all():
                self.fail("vertices have other values", f"channel {channel}, format {format_}, at 0x{address:X}")
            self.counts["numbers in vertices"] += ours.size
        if not covered.all() and (a[:, ~covered] == 0xCF).all():
            self.counts["bytes of vertices that were never written (0xCF)"] += int((~covered).sum()) * count
        elif not covered.all():
            self.fail("bytes of a vertex are in no channel", f"stride {stride}, {np.flatnonzero(~covered)}")
        if len(console) % stride:
            self.counts["bytes behind the last vertex"] += len(console) % stride

    def texture(self, o):
        r = self.r
        t = Texture(texture_words(o))
        levels = t.read(lambda address, size: r.data[address - r.base:address - r.base + size])
        base, mips = self.numbers(2)
        for level in range(t.levels):
            offset, row, slice_, wide, high, block = self.numbers(6)
            for face in range(t.faces):
                want = levels[level, face]
                start = (base if level == 0 else mips) - r.base + offset + face * slice_
                if want.shape != (high, wide, block):
                    self.fail("a level has another size", f"{want.shape} / {(high, wide, block)}")
                    continue
                memory = np.frombuffer(self.memory, np.uint8, row * high, start).reshape(high, row)[:, :wide * block]
                if not (memory == want.reshape(high, -1)).all():
                    self.fail("a level has other blocks", f"{t.width}x{t.height} level {level} face {face}")
                self.counts["texture blocks"] += wide * high
            self.counts["texture levels"] += 1

    def report(self):
        if self.at != len(self.out):
            self.fail("the program wrote more than was read", f"{self.at} of {len(self.out)}")
        print("  compared:", ", ".join(f"{n} {k}" for k, n in self.counts.items()))
        for text, n in self.dropped.most_common():
            print(f"  LEFT OUT {n:6} {text}: null on the host, on purpose")
        for text, n in self.failures.most_common(40):
            print(f"  WRONG {n:6} {text}; first: {self.first[text]}")
        print("  PASS" if not self.failures else f"  FAIL: {sum(self.failures.values())} differences")
        return not self.failures


def main():
    from .rpf import Archive
    archive, wanted, root = sys.argv[1:4]
    console, host = Layouts("console"), Layouts("macos")
    good = True
    for name, a, entry in Archive.open(archive).walk():
        if wanted not in name or not name.endswith(".xeck"):
            continue
        resource = Resource(a.read(entry), console, root)
        image = Image(resource, host)
        print(f"{name}: {resource.size} bytes, converted {image.size}")
        for text, n in resource.problems.most_common(20):
            print(f"  PROBLEM {n:6} {text}")
        good &= Check(resource, image).report() and not resource.problems
        break
    raise SystemExit(not good)


if __name__ == "__main__":
    main()
