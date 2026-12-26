"""resource.py: reads a resource file (.xeck) as the objects that are in it.

    python3 -m tools.assets.resource ARCHIVE NAME ROOT       walks the objects of a file and says what is in it

Format, big-endian (rage_LoadBuild 0x820F9380, pgFileLoad_Finish 0x820F9178):

    +0x00  "csrr", version, address the file was made for, size with this header, four words that are not read
    +0x20  the first object

Everything after the header is an image of memory. The pointers in it are addresses as if the header was at that address.
"""

import bisect
import re
import struct
import sys
from collections import Counter

import numpy as np

from . import rules
from .layout import Layouts, describe
from .texture import NAMES, Texture

BASES = {"u8": ["base", "uint", 1], "u16": ["base", "uint", 2], "i16": ["base", "int", 2], "u32": ["base", "uint", 4],
         "i32": ["base", "int", 4], "f32": ["base", "float", 4]}
TEXT = ["text"]
ACTIONS = ["actions"]
LOOSE = ("text", "actions")          # kinds without a fixed size: bytes that stay together


class Region:
    __slots__ = ("address", "kind", "count", "size", "user", "resolved", "stride")

    def __init__(self, address, kind, count, size, user):
        self.address, self.kind, self.count, self.size, self.user = address, kind, count, size, user

    def __repr__(self):
        return f"{self.address:08X}+{self.size:X} {describe(self.kind) if self.kind[0] != 'text' else 'text'}[{self.count}] from {self.user}"


class Resource:
    def __init__(self, data, layouts, root):
        self.data, self.layouts = bytes(data), layouts
        magic, self.version, self.base, self.size = struct.unpack_from(">4s3I", self.data)
        if magic != b"csrr":
            raise ValueError("not a resource file")
        if self.size != len(self.data):
            raise ValueError(f"the header says {self.size} bytes, the file has {len(self.data)}")
        self.links, self.ends = {}, {}                  # ends: {address of a pointer: (array, elements before the place)}
        self.capacities = {}                            # of each atArray, by the address of its elements
        self.regions, self.problems, self.outside, self.blobs = {}, Counter(), Counter(), []
        self.examples = {}                              # {problem: address of the first one}
        self._queue = []
        self._flat = {}
        self.add(self.base + 0x20, ["class", root], 1, "file")
        while self._queue:
            self._visit(self._queue.pop())
        self.sorted = sorted(self.regions.values(), key=lambda r: (r.address, -r.size))
        self.at = {}                                    # {address: the regions that begin there}
        for region in self.sorted:
            self.at.setdefault(region.address, []).append(region)

    def unknown(self):
        """Pieces of the file that nothing led to, without the 0xCD that the tool's memory was filled with: [(address, size)]"""
        used = np.frombuffer(self.data, np.uint8) == 0xCD
        used[:0x20] = True

        def mark(address, size):
            used[address - self.base:address - self.base + size] = True
        for region in self.sorted:
            mark(region.address, region.size)
        for kind, address, size, o in self.blobs:
            if kind != "texture":
                mark(address, size)
                continue
            try:
                t = Texture(texture_words(o))
            except ValueError as e:
                self.problems[f"texture at 0x{o['at']:08X}: {e}"] += 1
                continue
            for level, face, at, w, h, x, y in t.console():
                if level <= t.packed_level:
                    mark(at, (w * h * t.stored_slices(level) * t.block + 4095) // 4096 * 4096)
        edges = np.flatnonzero(np.diff(np.concatenate([[1], used.astype(np.int8), [1]])))
        return [(self.base + int(a), int(b - a)) for a, b in edges.reshape(-1, 2) if any(self.data[a:b])]

    # ── Reading ──────────────────────────────────────────────────────────────────────────────────

    def missed(self):
        """{text: number} of what a rule leaves out because its array is too short: the converted file would not have it, but
        the game would use the place. Found by what stands there: the vtable of a class that is in the file, or behind a
        pointer without a rule one more pointer to a known object. An object that no word of the file leads to does not
        count, except right behind one of the same class: the tool that wrote the files left such things in freed memory."""
        def word(address):
            return struct.unpack_from(">I", self.data, address - self.base)[0]
        tables, starts = {}, [region.address for region in self.sorted]
        for region in self.sorted:
            if region.kind[0] == "class" and any(m["name"].startswith("_vptr$") and m["offset"] == 0 for _, m in self.first(region.kind[1])):
                tables[word(region.address)] = region.kind[1]
        def is_unregistered(address):
            """A node that is not in its list on purpose, or a part of one. Its second word leads to the parent."""
            parent = word(address + 4)
            if not self.base <= parent <= self.base + len(self.data) - 8:
                return False
            if tables.get(word(address)) in rules.UNREGISTERED:
                return parent in self.at
            return parent not in self.at and tables.get(word(parent)) in rules.UNREGISTERED and is_unregistered(parent)

        users = {}
        for region in self.sorted:
            users.setdefault(describe(region.kind), set()).add(region.user)
        words = set(np.frombuffer(self.data, ">u4", len(self.data) // 4).tolist())
        out = Counter()
        for address, size in self.unknown():
            before = self.sorted[bisect.bisect_right(starts, address) - 1]
            for at in range((address + 3) // 4 * 4, address + size - 3, 4):
                if word(at) not in tables or is_unregistered(at):
                    continue
                if at in words or at == address and before.kind == ["class", tables[word(at)]]:
                    name = tables[word(at)]
                    fields = ", ".join(sorted(users[describe(["class", name])]))
                    out[f"nothing leads to a {name}; too short may be: {fields}"] += 1
            end = before.address + before.size
            owner, _, field = before.user.rpartition(".")
            has_rule = field in rules.POINTERS.get(owner, rules.POINTERS.get(owner.partition("<")[0] + "<>", {}))
            # An atArray says itself how long it is. What stands behind its capacity only fills up to the next multiple of 8 or 16.
            is_whole = owner.startswith("atArray<") and end >= before.address + 4 * self.capacities.get(before.address, 0x10000)
            if before.kind[0] == "pointer" and not has_rule and not is_whole and address == end and size >= 4 and word(end) in self.at:
                out[f"{before.user} may be too short: behind it is one more pointer"] += 1
        return out

    def first(self, name):
        """The members at the start of a class, those of its bases included: [(class, member)]"""
        for m in self.layouts.classes[name]["members"]:
            if m["offset"] == 0:
                yield name, m
                if m["name"] == "(base)":
                    yield from self.first(m["type"][1])

    def value(self, address, kind):
        at = address - self.base
        if kind[0] == "pointer":
            return struct.unpack_from(">I", self.data, at)[0]
        code = {("uint", 1): "B", ("uint", 2): "H", ("uint", 4): "I", ("uint", 8): "Q", ("int", 1): "b", ("int", 2): "h",
                ("int", 4): "i", ("int", 8): "q", ("float", 4): "f", ("float", 8): "d", ("bool", 1): "B"}[kind[1], kind[2]]
        return struct.unpack_from(">" + code, self.data, at)[0]

    def fields(self, name):
        """All members of a class with those of its bases and of unnamed unions: [(owner, name, offset, type, member)]"""
        if name not in self._flat:
            out = []
            for m in self.layouts.classes[name]["members"]:
                if m["name"] in ("(base)", ""):
                    out += [(o, n, m["offset"] + at, k, x) for o, n, at, k, x in self.fields(m["type"][1])]
                else:
                    out.append((name, m["name"], m["offset"], m["type"], m))
            self._flat[name] = out
        return self._flat[name]

    def members(self, address, name):
        """The numbers in an object, for the rules."""
        out = {}
        for owner, field, offset, kind, m in self.fields(name):
            if kind[0] in ("base", "pointer") and "bits" not in m:
                out.setdefault(field, self.value(address + offset, kind))
            elif "bits" in m:                           # counted from the high end
                size = kind[2]
                word = self.value(address + offset + m["bit"] // 8 // size * size, ["base", "uint", size])
                out.setdefault(field, word >> size * 8 - m["bit"] % (size * 8) - m["bits"] & (1 << m["bits"]) - 1)
        return out

    def actual(self, address, name):
        """The class of an object that is known by one of its bases."""
        while name in rules.CLASSES:
            expression, classes = rules.CLASSES[name]
            number = eval(expression, {}, self.members(address, name))
            derived = classes.get(number)
            if derived is None:
                self.problems[f"{name} of unknown kind {number}"] += 1
                return None
            if derived == name or derived not in self.layouts.classes:
                if derived != name:
                    self.problems[f"{derived} is not in types.cpp"] += 1
                    return None
                return name
            name = derived
        return name

    # ── Walking ──────────────────────────────────────────────────────────────────────────────────

    def add(self, address, kind, count, user):
        if address == 0 or count == 0:
            return
        if not self.base <= address < self.base + self.size:
            self.outside[user] += 1
            return
        if kind[0] == "text":
            size = self.data.index(b"\0", address - self.base) + 1 - (address - self.base)
        elif kind[0] == "actions":
            size = self.actions_size(address)
        else:
            if kind[0] == "class":
                if kind[1] not in self.layouts.classes:
                    self.problems[f"{kind[1]} is not in types.cpp, from {user}"] += 1
                    return
                actual = self.actual(address, kind[1])
                if actual is None:
                    return
                kind = ["class", actual]
            size = self.layouts.size(kind) * count
            if kind[0] == "class" and kind[1] in rules.SIZES:
                size = rules.SIZES[kind[1]]                     # one object, never an array
            if kind[0] == "class" and kind[1] in rules.TAILS:   # as well
                size = max(size, self.tail(address, kind[1])[1])
        if address + size > self.base + self.size or count < 0:
            self.problems[f"{user}: {count} x {describe(kind)} do not fit into the file"] += 1
            return
        key = (address, describe(kind) if kind[0] not in LOOSE else kind[0])
        old = self.regions.get(key)
        if old is not None and old.count >= count:
            return
        self.regions[key] = region = Region(address, kind, count, size, user)
        self._queue.append((region, old.count if old else 0))

    def _visit(self, item):
        region, done = item
        if region.kind[0] == "base" or region.kind[0] in LOOSE:
            return
        size = self.layouts.size(region.kind)
        for i in range(done, region.count):
            self.inside(region.address + i * size, region.kind, region.user)

    def inside(self, address, kind, user):
        """Follows the pointers in one object."""
        if kind[0] == "pointer":
            target = self.value(address, kind)
            to = kind[1]
            self.links[address] = target
            if to is None:
                if target and rules.POINTERS.get(user.rpartition(".")[0], {}).get(user.rpartition(".")[2], "").startswith("none"):
                    self.links[address] = 0
                elif target:
                    self.problems[f"{user} is a pointer to nothing known"] += 1
                    self.examples.setdefault(f"{user} is a pointer to nothing known", address)
            elif to[0] == "function":
                pass
            elif to[0] == "base" and to[2] == 1 and to[1] in ("int", "uint"):
                self.add(target, TEXT, 1, user)
            elif to[0] == "class" or to[0] == "pointer":
                self.add(target, to, 1, user)
            elif target:
                self.problems[f"{user}: no rule for {describe(kind)}"] += 1
                self.add(target, to if to[0] == "base" else self._lowest(to), 1, user)
        elif kind[0] == "address":
            self.links[address] = target = self.value(address, BASES["u32"])
            self.add(target, kind[1], 1, user)
        elif kind[0] == "array":
            size = self.layouts.size(kind[1])
            if kind[1][0] != "base":
                for i in range(kind[2]):
                    self.inside(address + i * size, kind[1], user)
        elif kind[0] == "class":
            self._object(address, kind[1])

    @staticmethod
    def _lowest(kind):
        while kind[0] == "array":
            kind = kind[1]
        return kind

    def _object(self, address, name):
        special = _vector if name.startswith("std::vector<") else SPECIAL.get(name)
        self.at_class = name
        if special is not None and special(self, address):
            return
        fields = self.fields(name)
        numbers = None
        for place, (owner, field, offset, kind, m) in enumerate(fields):
            rule = rules.POINTERS.get(owner, rules.POINTERS.get(owner.partition("<")[0] + "<>", {})).get(field)
            if rule is not None and rule.startswith("="):
                rule = (kind[1][0] == "base" and next(k for k, v in BASES.items() if v == kind[1]) or describe(kind[1])) + rule[1:]
            user = f"{owner}.{field}"
            if field.startswith("_vptr$") or offset >= rules.SIZES.get(name, 1 << 32):
                continue
            if owner.startswith("atArray<") and field == "m_data":
                numbers = self.members(address, name)
                count = numbers["m_count"]
                self.capacities[numbers["m_data"]] = max(numbers["m_capacity"], self.capacities.get(numbers["m_data"], 0))
                self.links[address + offset] = self.value(address + offset, kind)
                self.add(self.value(address + offset, kind), kind[1], count, user)
            elif rule is None:
                if kind[0] == "pointer" and self.is_list(address, fields[place + 1:place + 3], offset):
                    self.problems[f"{user}: a list without a rule"] += 1
                if kind[0] == "base" and re.match(r"m_p[A-Z]", field) and kind[2] == 4 and self.value(address + offset, kind):
                    self.problems[f"{user}: an address without a rule"] += 1
                if field.startswith("(unnamed") or (kind[0] == "class" and self.layouts.classes.get(kind[1], {}).get("union")
                                                        and kind[1] not in SPECIAL and not self.plain(kind)):
                    self.problems[f"{user}: a union without a rule"] += 1
                else:
                    self.inside(address + offset, kind, user)
            elif rule != "none":
                if numbers is None:
                    numbers = self.members(address, name)
                if kind == ["class", "rage::phClothArray"]:
                    at, kind = address + offset, BASES["u32"]
                    count = self.value(at + 4, BASES["u16"])
                    self.links[at] = self.value(at, kind)
                    self.follow(self.links[at], rule, {"m_count": count}, user)
                    continue
                if kind[0] == "array":
                    for i in range(kind[2]):
                        at = address + offset + 4 * i
                        self.links[at] = self.value(at, BASES["u32"])
                        self.follow(self.links[at], rule, numbers, user)
                    continue
                self.links[address + offset] = self.value(address + offset, kind)
                if self.follow(self.value(address + offset, kind), rule, numbers, user) == 0:
                    self.links[address + offset] = 0            # an array without elements
            elif kind[0] == "base" or kind == ["class", "rage::phClothArray"]:
                self.links[address + offset] = 0

    def is_list(self, address, behind, offset):
        """True if a count of more than one and a capacity of 16 bits stand behind a pointer, as in atArray."""
        u16 = BASES["u16"]
        return ([(k, o - offset) for _, _, o, k, _ in behind] == [(u16, 4), (u16, 6)] and "apacity" in behind[1][1]
                and self.value(address + offset, BASES["u32"]) != 0 and self.value(address + behind[0][2], u16) > 1)

    def plain(self, kind):
        """True without pointers in it: such a union needs no rule, its members are numbers of the same size."""
        if kind[0] == "class":
            return all(self.plain(m["type"]) for m in self.layouts.classes[kind[1]]["members"])
        return kind[0] == "base" and kind[2] == 4 or kind[0] == "array" and self.plain(kind[1])

    def vertices(self, drawable, lod, model, geometry):
        """Number of vertices of a part of a drawable."""
        u32 = BASES["u32"]
        lods = next(o for _, n, o, _, _ in self.fields("rage::rmcDrawable") if n == "m_lodGroup") \
            + next(o for _, n, o, _, _ in self.fields("rmcLodGroup") if n == "m_pLods")
        models = self.value(self.value(drawable + lods + 4 * lod, u32), u32)
        geometries = self.members(self.value(models + 4 * model, u32), "rage::grmModel")["m_pGeometries"]
        part = geometries + geometry * self.layouts.classes["grmGeometry"]["size"]
        return self.members(self.value(part, u32), "grmGeometryBuffers")["m_vertexCount"]

    # Lists in Flash movies

    def actions_size(self, address):
        """swfACTIONS: the counter, then actions; those from 0x80 on have a length, little-endian (0x823FF7E8)."""
        start = at = address - self.base
        at += 2
        while self.data[at]:
            at += 1 if self.data[at] < 0x80 else 3 + int.from_bytes(self.data[at + 1:at + 3], "little")
        return at + 1 - start

    def _shape(self, address):
        """The commands of a swfSHAPE as (command, first number, place)."""
        u32, at = BASES["u32"], address
        while True:
            command = self.value(at, u32)
            if command == 0:
                yield 0, 0, at
                return
            number = self.value(at + 4, u32)
            yield command, number, at
            if not 1 <= command <= 7:
                raise ValueError(f"a shape has command {command}")
            at += 4 * {1: 2 + 2 * number, 2: 2 + 2 * number, 3: 3, 4: 2, 5: 2, 6: 2 + 4 * number, 7: 2 + 2 * number}[command]

    def tail(self, address, name):
        """rules.TAILS: where the text begins and ends, from the start of the object."""
        first = self.layouts.offset(name, rules.TAILS[name])
        return first, self.data.index(b"\0", address - self.base + first) + 1 - (address - self.base)

    def shape_words(self, address):
        return (list(self._shape(address))[-1][2] - address) // 4 + 1

    def shape_lines(self, address):
        """Nothing else tells how many line styles there are."""
        return max(number if command == 5 else 0 for command, number, _ in self._shape(address))

    def text_words(self, address):
        i16, at = BASES["i16"], address
        while command := self.value(at, i16):
            if not 1 <= command <= 5:
                raise ValueError(f"a text has command {command}")
            at += 2 * (2 + 2 * self.value(at + 2, i16) if command == 5 else 3 if command < 3 else 2)
        return (at - address) // 2 + 1

    def follow(self, target, rule, numbers, user):
        if target == 0:
            return
        kind, count = parse(rule, {**numbers, "of": self.members, "vertices": self.vertices, "shape_words": self.shape_words,
                                       "shape_lines": self.shape_lines, "text_words": self.text_words})
        self.add(target, kind, count, user)
        return count


def texture_words(o):
    return [o[k] for k in ("m_format0", "m_address", "m_sizes", "m_swizzle", "m_levels", "m_mipAddress")]


def parse(rule, numbers):
    if rule in LOOSE:
        return [rule], 1
    m = re.fullmatch(r"(@?)([\w:<>, *]+?)(\*?)(?:\[(.*)\])?", rule)
    address, name, star, count = m.groups()
    kind = BASES.get(name) or (TEXT if name == "text" else ["class", name])
    if name == "none":
        kind = ["pointer", None, 4]
    if address:
        kind = ["address", kind]
    if star:
        kind = ["pointer", kind, 4]
    return kind, int(eval(count, {}, numbers)) if count else 1


def _vertex_buffer(resource, address):
    o = resource.members(address, "grcVertexBuffer")
    if o["m_pBuffer"]:
        b = resource.members(o["m_pBuffer"], "D3DBuffer")
        resource.blobs.append(("vertices", b["m_address"] & ~3, b["m_size"] & 0x3FFFFFC, {**o, "at": address, "buffer": b}))
    return False


def _index_buffer(resource, address):
    o = resource.members(address, "grcIndexBuffer")
    if o["m_pBuffer"]:
        b = resource.members(o["m_pBuffer"], "D3DBuffer")
        resource.blobs.append(("indices", b["m_address"], b["m_size"], {**o, "at": address, "buffer": b}))
    return False


def _texture(resource, address):
    resource.blobs.append(("texture", 0, 0, {**resource.members(address, "D3DResource"), "at": address}))
    return False


def _vector(resource, address):
    """std::vector: begin, end, end of the storage (0x8222CCF8)."""
    begin, end, storage = (resource.value(address + 4 * i, BASES["u32"]) for i in range(3))
    kind = next(m for m in resource.layouts.classes[resource.at_class]["members"] if m["name"] == "b")["type"][1]
    size = resource.layouts.size(kind)
    if begin == 0 and end == 0 or not resource.base <= begin <= end <= storage <= resource.base + resource.size:
        if begin or end:
            resource.outside[resource.at_class] += 1
        for i in range(3):
            resource.links[address + 4 * i] = 0
        return True
    resource.links[address] = begin
    # Without the room behind the last element: nothing is known about what is in it.
    resource.ends[address + 4] = resource.ends[address + 8] = begin, (end - begin) // size
    resource.add(begin, kind, (end - begin) // size, resource.at_class)
    if end == begin:
        resource.links[address] = 0
    return True


def _font(resource, address):
    """swfFONT: the arrays of its sheets have an entry for each glyph, which the sheets do not know."""
    o = resource.members(address, "rage::swfFONT")
    first = next(at for _, n, at, _, _ in resource.fields("rage::swfFONT") if n == "m_pSheets")
    for i in range(o["m_sheetCount"]):
        sheet = resource.value(address + first + 4 * i, BASES["u32"])
        if sheet:
            s = resource.members(sheet, "rage::swfFONTSHEET")
            resource.add(s["m_pCells"], ["class", "rage::swfFONTSHEET::Cell"], o["m_glyphCount"], "rage::swfFONTSHEET.m_pCells")
            resource.add(s["m_pTextureIndices"], BASES["u8"], o["m_glyphCount"], "rage::swfFONTSHEET.m_pTextureIndices")
    return False


def _numbers(resource, address):
    """FXLConstant: four numbers. The texture that can be in its place is only there while the game runs."""
    return True


def _cell(resource, address):
    """phPolytreeCell 0x8229B330: bit 0 tells a leaf from the address of the children; the word before them is their number."""
    word = resource.value(address, BASES["u32"])
    if word & 1 == 0 and word:
        count = resource.value(word - 4, BASES["u32"])
        if count not in (4, 8):
            resource.problems[f"phPolytreeCell with {count} children"] += 1
            return True
        resource.links[address] = word
        resource.add(word - 4, BASES["u32"], 1, "phPolytreeCell.count")
        resource.add(word, ["class", "phPolytreeCell"], count, "phPolytreeCell.m_pChildren")
    return True


def _shader_var(resource, address):
    o = resource.members(address, "grmShaderVar")
    for field, offset in (("m_pName", 0x10), ("m_pNext", 0x18)):
        resource.links[address + offset] = o[field]
    if o["m_type"] in (6, 8, 9):
        resource.links[address] = resource.value(address, BASES["u32"])
    if o["m_pName"]:
        resource.add(o["m_pName"], TEXT, 1, "grmShaderVar.m_pName")
    if o["m_pNext"]:
        resource.add(o["m_pNext"], ["class", "grmShaderVar"], 1, "grmShaderVar.m_pNext")
    first = resource.value(address, BASES["u32"])
    if o["m_type"] == 6 and first:
        resource.add(first, ["class", "rage::grcTexture"], 1, "grmShaderVar.m_pTexture")
    elif o["m_type"] in (8, 9) and first:
        resource.add(first, BASES["f32"], 16, "grmShaderVar.m_pRows")
    return True


SPECIAL = {"grcVertexBuffer": _vertex_buffer, "grcIndexBuffer": _index_buffer, "D3DResource": _texture, "phPolytreeCell": _cell,
           "grmShaderVar": _shader_var, "FXLConstant": _numbers, "rage::swfFONT": _font, "std::string": _numbers}


def main():
    from .rpf import Archive
    archive, wanted, root = sys.argv[1:4]
    layouts = Layouts("console")
    for name, a, entry in Archive.open(archive).walk():
        if wanted not in name or not name.endswith(".xeck"):
            continue
        r = Resource(a.read(entry), layouts, root)
        kinds, blobs, shapes = Counter(), Counter(), Counter()
        for region in r.sorted:
            kinds[describe(region.kind) if region.kind[0] not in LOOSE else region.kind[0]] += region.count
        for kind, address, size, o in r.blobs:
            blobs[kind] += 1
            if kind == "texture":
                try:
                    t = Texture(texture_words(o))
                except ValueError:
                    continue                                    # unknown() reports it
                shapes[f"{NAMES.get(t.format, t.format)} {t.width}x{t.height}{' cube' if t.faces == 6 else ''}"] += 1
        unknown = r.unknown()
        print(f"{name}: version 0x{r.version:X}, {r.size} bytes; {dict(blobs)}; {sum(n for _, n in unknown)} bytes in "
              f"{len(unknown)} pieces that nothing leads to")
        print(" ", ", ".join(f"{k} {n}" for k, n in kinds.most_common(60)))
        print(" ", ", ".join(f"{k} x{n}" for k, n in shapes.most_common(12)))
        for address, size in sorted(unknown, key=lambda u: -u[1])[:12]:
            before = [g for g in r.sorted if g.address < address][-1:]
            print(f"  UNKNOWN 0x{address:08X} {size:8} {r.data[address - r.base:address - r.base + 24].hex()} after {before}")
        for text, n in r.problems.most_common(40):
            at = r.examples.get(text)
            print(f"  PROBLEM {n:6} {text}" + (f", 0x{r.value(at, BASES['u32']):08X}" if at else ""))
        for text, n in r.outside.most_common(20):
            print(f"  OUTSIDE {n:6} {text}")
        break


if __name__ == "__main__":
    main()
