"""layout.py: the layouts of the game's classes on the console and on the host, from the debug information of our sources.

    python3 -m tools.assets.layout            writes both layouts of all classes to converted/layouts.json, says what differs
    python3 -m tools.assets.layout NAME...    shows these classes side by side
    python3 -m tools.assets.layout --table TARGET FILE    writes the digests for the build of the game

A resource file is an image of C++ objects made for the console: big-endian, with 32-bit pointers. The converter makes the
same image for the host. Both layouts come from the same headers (types.cpp), so there is no second description of a class
that could be out of date. Needs Homebrew's LLVM (it can compile for PowerPC) and pyelftools. On Linux TT_LLVM names the
folder of LLVM; the host's library has to be libc++ there as well, because std::vector is in the files.
"""

import hashlib
import io
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from elftools.dwarf.dwarfinfo import DebugSectionDescriptor, DwarfConfig, DWARFInfo
from elftools.elf.elffile import ELFFile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
OUTPUT = ROOT / "converted"
LLVM = Path(os.environ.get("TT_LLVM", "/opt/homebrew/opt/llvm"))

COMMON = ["-std=gnu++17", "-g", "-gdwarf-4", "-fstandalone-debug", "-w", "-O0", "-c", f"-I{ROOT}/include", f"-I{ROOT}/src"]


def _sdk(name):
    return subprocess.run(["xcrun", "--sdk", name, "--show-sdk-path"], check=True, capture_output=True, text=True).stdout.strip()


def _command(target):
    if target == "console":
        include = subprocess.run([LLVM / "bin/clang", "-print-resource-dir"], check=True, capture_output=True,
                                 text=True).stdout.strip() + "/include"
        return [LLVM / "bin/clang++", "--target=powerpc-none-eabi", "-mcpu=750", "-fsigned-char", "-fno-exceptions", "-fno-rtti",
                "-nostdinc", "-isystem", HERE / "ppc_headers", "-isystem", include]
    if target == "linux":
        return [LLVM / "bin/clang++", "--target=x86_64-linux-gnu", "-stdlib=libc++"]
    sdk, triple = {"macos": ("macosx", "arm64-apple-macos14.0"), "ios": ("iphoneos", "arm64-apple-ios17.0")}[target]
    return ["xcrun", "clang++", "-target", triple, "-isysroot", _sdk(sdk)]


def _dwarf(target, source, more=()):
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder) / "types.o"
        r = subprocess.run([*map(str, _command(target)), *COMMON, *more, str(source), "-o", str(out)], cwd=ROOT, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"{source} does not compile for {target}:\n{r.stderr[:4000]}")
        data = out.read_bytes()
    if data[:4] == b"\x7fELF":
        return _elf_dwarf(ELFFile(io.BytesIO(data)))
    return _macho_dwarf(data)


def _make(sections, little_endian, size):
    parameters = DWARFInfo.__init__.__code__
    fields = dict.fromkeys(parameters.co_varnames[1:parameters.co_argcount])
    fields["config"] = DwarfConfig(little_endian=little_endian, machine_arch="", default_address_size=size)
    for name in ("info", "abbrev", "str", "line", "ranges"):
        if name in sections:
            data = bytes(sections[name])
            fields[f"debug_{name}_sec"] = DebugSectionDescriptor(io.BytesIO(data), name, None, len(data), 0)
    return DWARFInfo(**fields)


def _elf_dwarf(elf):
    """pyelftools does not know the relocations of 32-bit PowerPC; only type 1, a 32-bit address, is in debug sections.
    Those of x86-64 are type 10, an address of 32 bits, and type 1, one of 64 bits."""
    is_host = elf.get_machine_arch() == "x64"
    formats = {10: ("<I", 0xFFFFFFFF), 1: ("<Q", 0xFFFFFFFFFFFFFFFF)} if is_host else {1: (">I", 0xFFFFFFFF)}
    sections = {s.name[7:]: bytearray(s.data()) for s in elf.iter_sections() if s.name.startswith(".debug_")}
    for table in elf.iter_sections():
        if table.name.startswith(".rela.debug_"):
            symbols = elf.get_section(table["sh_link"])
            for r in table.iter_relocations():
                if r["r_info_type"] not in formats:
                    raise SystemExit(f"{table.name}: relocation of type {r['r_info_type']}")
                value = symbols.get_symbol(r["r_info_sym"])["st_value"] + r["r_addend"]
                form, mask = formats[r["r_info_type"]]
                struct.pack_into(form, sections[table.name[12:]], r["r_offset"], value & mask)
    return _make(sections, is_host, 8 if is_host else 4)


def _macho_dwarf(data):
    magic, _, _, _, commands, _, _, _ = struct.unpack_from("<8I", data)
    if magic != 0xFEEDFACF:
        raise SystemExit("the host's object file is not 64-bit Mach-O")
    sections, at = {}, 32
    for _ in range(commands):
        command, size = struct.unpack_from("<II", data, at)
        if command == 0x19:
            for i in range(struct.unpack_from("<I", data, at + 64)[0]):
                o = at + 72 + 80 * i
                name = data[o:o + 16].rstrip(b"\0").decode()
                length, offset = struct.unpack_from("<QI", data, o + 40)
                if name.startswith("__debug_"):
                    sections[name[8:]] = data[offset:offset + length]
        at += size
    return _make(sections, True, 8)


def _library_name(name):
    """The names of the host's standard library as the console's headers have them: std::vector<T>, std::string."""
    name = name.replace("std::__1::", "std::")
    while ", std::allocator<" in name:
        start = name.index(", std::allocator<")
        at, depth = start + len(", std::allocator<"), 1
        while depth:
            depth += {"<": 1, ">": -1}.get(name[at], 0)
            at += 1
        name = name[:start] + name[at:].removeprefix(" ")
    return name.replace("std::basic_string<char, std::char_traits<char>>", "std::string")


class Layouts:
    """types: name -> description. A type is written as a list:

    ["base", kind, size]            kind: int, uint, float, bool
    ["pointer", type, size]         type is None for void
    ["array", type, count]
    ["class", name]                 see classes[name]
    ["function"]
    """

    def __init__(self, target, source=HERE / "types.cpp", more=()):
        self.target, self.classes, self.enums = target, {}, {}
        self._seen = {}
        dwarf = _dwarf(target, source, more)
        self.pointer_size = 4 if target == "console" else 8
        for unit in dwarf.iter_CUs():
            for die in unit.iter_DIEs():
                if die.tag in ("DW_TAG_structure_type", "DW_TAG_class_type", "DW_TAG_union_type") \
                        and "DW_AT_declaration" not in die.attributes and "DW_AT_byte_size" in die.attributes:
                    self._class(die)
                elif die.tag == "DW_TAG_enumeration_type":
                    name = self._name(die)
                    self.enums.setdefault(name, {self._text(c, "DW_AT_name"): c.attributes["DW_AT_const_value"].value
                                                 for c in die.iter_children() if c.tag == "DW_TAG_enumerator"})
        if self.pointer_size == 8:                      # begin, end and end of the storage, with the names of ppc_headers/vector
            for name, c in self.classes.items():
                if name.startswith("std::vector<") and c["size"] == 24 and "__begin_" in [m["name"] for m in c["members"]]:
                    begin = next(m for m in c["members"] if m["name"] == "__begin_")
                    c["members"] = [{**begin, "name": n, "offset": 8 * i} for i, n in enumerate("bez")]
                elif name.startswith("std::array<"):    # the same for ppc_headers/array
                    for m in c["members"]:
                        m["name"] = {"__elems_": "e"}.get(m["name"], m["name"])

    @staticmethod
    def _text(die, name):
        return die.attributes[name].value.decode() if name in die.attributes else ""

    def _name(self, die):
        name = self._text(die, "DW_AT_name")
        if not name:
            line = die.attributes.get("DW_AT_decl_line")
            name = "(unnamed, line %d)" % (line.value if line else 0)
        parent = die.get_parent()
        while parent is not None and parent.tag != "DW_TAG_compile_unit":
            if parent.tag in ("DW_TAG_namespace", "DW_TAG_structure_type", "DW_TAG_class_type", "DW_TAG_union_type"):
                name = (self._text(parent, "DW_AT_name") or "(anonymous)") + "::" + name
            parent = parent.get_parent()
        if self.target == "linux":                               # there uint64_t is an unsigned long
            name = re.sub(r"(?<!long )\blong\b(?! long| double)", "long long", name)
        return _library_name(name)

    def _type(self, die):
        if "DW_AT_type" not in die.attributes:
            return None
        t = die.get_DIE_from_attribute("DW_AT_type")
        while t.tag in ("DW_TAG_typedef", "DW_TAG_const_type", "DW_TAG_volatile_type", "DW_TAG_restrict_type", "DW_TAG_atomic_type"):
            if "DW_AT_type" not in t.attributes:
                return None
            t = t.get_DIE_from_attribute("DW_AT_type")
        if t.tag == "DW_TAG_base_type":
            encoding, size = t.attributes["DW_AT_encoding"].value, t.attributes["DW_AT_byte_size"].value
            kind = {2: "bool", 4: "float", 5: "int", 6: "int", 7: "uint", 8: "uint"}.get(encoding, "uint")
            return ["base", kind, size]
        if t.tag == "DW_TAG_enumeration_type":
            return ["base", "int", t.attributes["DW_AT_byte_size"].value]
        if t.tag in ("DW_TAG_pointer_type", "DW_TAG_reference_type", "DW_TAG_rvalue_reference_type"):
            return ["pointer", self._type(t), self.pointer_size]
        if t.tag == "DW_TAG_ptr_to_member_type":
            return ["base", "uint", self.pointer_size]
        if t.tag == "DW_TAG_subroutine_type":
            return ["function"]
        if t.tag == "DW_TAG_array_type":
            kind = self._type(t)
            counts = [c.attributes["DW_AT_count"].value if "DW_AT_count" in c.attributes else 0
                      for c in t.iter_children() if c.tag == "DW_TAG_subrange_type"]
            for count in reversed(counts):
                kind = ["array", kind, count]
            return kind
        if t.tag == "DW_TAG_unspecified_type":
            return None
        return ["class", self._name(t)]

    def _class(self, die):
        name = self._name(die)
        if name in self.classes:
            return
        members = []
        for child in die.iter_children():
            a = child.attributes
            if child.tag not in ("DW_TAG_member", "DW_TAG_inheritance") or "DW_AT_external" in a or "DW_AT_const_value" in a:
                continue
            member = {"name": self._text(child, "DW_AT_name"), "type": self._type(child),
                      "offset": a["DW_AT_data_member_location"].value if "DW_AT_data_member_location" in a else 0}
            if child.tag == "DW_TAG_inheritance":
                member["name"] = "(base)"
            if "DW_AT_bit_size" in a:
                member["bits"] = a["DW_AT_bit_size"].value
                if "DW_AT_data_bit_offset" in a:
                    member["bit"] = a["DW_AT_data_bit_offset"].value
                else:                                   # DWARF 2: counted from the high end of the unit
                    unit = member["type"][2]
                    member["bit"] = member["offset"] * 8 + a["DW_AT_bit_offset"].value
                    member["high_first"] = True
                    member["unit"] = unit
            members.append(member)
        self.classes[name] = {"size": die.attributes["DW_AT_byte_size"].value, "members": members,
                              "union": die.tag == "DW_TAG_union_type"}

    def size(self, kind):
        if kind[0] in ("base", "pointer"):
            return kind[2]
        if kind[0] == "array":
            return self.size(kind[1]) * kind[2]
        if kind[0] == "class":
            return self.classes[kind[1]]["size"]
        if kind[0] == "address":                        # a pointer in an integer
            return 4
        raise ValueError(kind)

    def reach(self, name, done=None):
        """All classes that a class contains or points to."""
        done = {} if done is None else done
        if name in done or name not in self.classes:
            return done
        done[name] = self.classes[name]
        for member in self.classes[name]["members"]:
            kind = member["type"]
            while kind is not None and kind[0] in ("pointer", "array"):
                kind = kind[1]
            if kind is not None and kind[0] == "class":
                self.reach(kind[1], done)
        return done

    def missing(self):
        """Classes that others point to, but whose definition types.cpp does not include."""
        found = {}
        for name, c in self.classes.items():
            for member in c["members"]:
                kind = member["type"]
                while kind is not None and kind[0] in ("pointer", "array"):
                    kind = kind[1]
                if kind is not None and kind[0] == "class" and kind[1] not in self.classes:
                    found.setdefault(kind[1], f"{name}.{member['name']}")
        return found

    def shape(self, kind, offset=0):
        """Places, sizes and sorts of all members, without names: [offset, size, sort], for a bit field also its bits."""
        if kind is None or kind[0] == "function":
            return
        if kind[0] in ("base", "pointer"):
            yield [offset, kind[2], "pointer" if kind[0] == "pointer" else "value"]
        elif kind[0] == "array":
            size = self.size(kind[1])
            if kind[1][0] == "base":
                yield [offset, size, "value", kind[2]]
            else:
                for i in range(kind[2]):
                    yield from self.shape(kind[1], offset + i * size)
        else:
            for m in self.classes[kind[1]]["members"]:
                if "bits" in m:
                    yield [offset, m["type"][2], "bits", m["bit"], m["bits"]]
                else:
                    yield from self.shape(m["type"], offset + m["offset"])

    def offset(self, name, member):
        return next(m["offset"] for m in self.classes[name]["members"] if m["name"] == member)

    def digest(self, name):
        """Changes when the layout of the class, or of a class inside it, changes; not when something gets another name."""
        return hashlib.sha256(json.dumps([self.size(["class", name]), *self.shape(["class", name])]).encode()).hexdigest()[:16]


def describe(kind):
    if kind is None:
        return "void"
    if kind[0] == "base":
        return kind[1] + str(kind[2] * 8)
    if kind[0] == "pointer":
        return describe(kind[1]) + "*"
    if kind[0] == "address":
        return "@" + describe(kind[1])
    if kind[0] == "text":
        return "text"
    if kind[0] == "array":
        return "%s[%d]" % (describe(kind[1]), kind[2])
    return kind[1] if kind[0] == "class" else "function"


def table(target, output):
    """For the build of the game: {"class", digest} of each class, which the loader compares with converted files."""
    output = Path(output)
    host = Layouts(target, more=("-MD", "-MF", f"{output}.d", "-MT", str(output)))
    lines = [f'{{"{name}", 0x{host.digest(name)}ull}},' for name in sorted(host.classes) if '"' not in name]
    output.write_text("// Made by tools/assets/layout.py\n" + "\n".join(lines) + "\n")


def main():
    names = sys.argv[1:]
    if names[:1] == ["--table"]:
        return table(*names[1:3])
    console, host = Layouts("console"), Layouts("macos")
    if names:
        for name in names:
            a, b = console.classes[name], host.classes[name]
            print(f"{name}: 0x{a['size']:X} / 0x{b['size']:X}  {host.digest(name)}")
            for m, n in zip(a["members"], b["members"]):
                bits = ":%d @%d / @%d" % (m["bits"], m["bit"], n["bit"]) if "bits" in m else ""
                print(f"  +0x{m['offset']:03X} / +0x{n['offset']:03X}  {m['name']:28} {describe(m['type'])}{bits}")
        return
    for name, user in sorted(console.missing().items()):
        print(f"not included: {name}, used by {user}")
    ios = Layouts("ios")
    different = [n for n in host.classes if host.classes[n] != ios.classes.get(n) and not n.startswith("std::")]
    print(f"macOS and iOS: {len(host.classes)} classes, {len(different)} different {different[:10]}")
    OUTPUT.mkdir(exist_ok=True)
    (OUTPUT / "layouts.json").write_text(json.dumps({"console": console.classes, "host": host.classes}, indent=1))
    print(len(console.classes), "classes for the console;", "only for one of the two:",
          [n for n in console.classes.keys() ^ host.classes.keys() if not n.startswith(("std::", "__"))][:20])


if __name__ == "__main__":
    main()
