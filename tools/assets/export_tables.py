"""export_tables.py: writes what the installer in the program needs to convert the files of the game: the layouts of the classes
on the console and on the host, and the rules of rules.py, as tables for C++ (src/installer/class_tables.hpp).

    python3 -m tools.assets.export_tables TARGET FILE       TARGET: macos, ios or linux; used by CMakeLists.txt

rules.py and the headers of the game stay the only descriptions. An expression of a rule becomes a list of small steps for the
machine in src/installer/resource_reader.cpp.
"""

import ast
import hashlib
import re
import sys
from pathlib import Path

from . import rules
from .convert import MARK, ROOTS, VERSION
from .layout import Layouts, describe
from .resource import BASES, SPECIAL

BASE, POINTER, ARRAY, CLASS, FUNCTION, ADDRESS, TEXT, ACTIONS = range(8)
SORTS = {"uint": 0, "int": 1, "float": 2, "bool": 3}
# Steps, in the order of the enum in class_tables.hpp
(NUMBER, FIELD, ADD, SUBTRACT, MULTIPLY, SHIFT_RIGHT, AND, GREATER, JUMP_IF_ZERO, JUMP, FIELD_OF, VERTICES, SHAPE_WORDS, SHAPE_LINES,
 TEXT_WORDS) = range(15)
# Flags of a field
(HAS_RULE, RULE_IS_NONE, IS_TABLE, IS_ARRAY_DATA, MAY_BE_LIST, IS_ADDRESS, IS_BAD_UNION, EMPTIES_VOID) = (1 << i for i in range(8))
OPERATIONS = {ast.Add: ADD, ast.Sub: SUBTRACT, ast.Mult: MULTIPLY, ast.RShift: SHIFT_RIGHT, ast.BitAnd: AND}
CALLS = {"vertices": VERTICES, "shape_words": SHAPE_WORDS, "shape_lines": SHAPE_LINES, "text_words": TEXT_WORDS}


def rule_of(owner, field):
    return rules.POINTERS.get(owner, rules.POINTERS.get(owner.partition("<")[0] + "<>", {})).get(field)


def split_rule(rule):
    """The kind and the text of the count, as resource.parse does it."""
    if rule in ("text", "actions"):
        return [rule], None
    address, name, star, count = re.fullmatch(r"(@?)([\w:<>, *]+?)(\*?)(?:\[(.*)\])?", rule).groups()
    kind = BASES.get(name) or (["text"] if name == "text" else ["class", name])
    if name == "none":
        kind = ["pointer", None, 4]
    if address:
        kind = ["address", kind]
    return ["pointer", kind, 4] if star else kind, count


class Tables:
    def __init__(self, target):
        self.console, self.host = Layouts("console"), Layouts(target)
        self.kinds, self.kind_numbers, self.names, self.code = [], {}, {}, []
        self.classes, self.class_numbers = [], {}
        self.members, self.fields = [], []
        for _, root in ROOTS:
            self.number_of(root)
        for name in list(SPECIAL) + ["rmcLodGroup", "D3DBuffer", "rage::phClothArray"]:
            if name in self.console.classes:
                self.number_of(name)
        done = 0
        while done < len(self.classes):         # a class can lead to new ones
            self.fill(self.classes[done])
            done += 1

    def number_of(self, name):
        if name not in self.class_numbers:
            if name not in self.console.classes or name not in self.host.classes:
                raise SystemExit(f"{name} is not in types.cpp")
            self.class_numbers[name] = len(self.classes)
            self.classes.append({"name": name})
        return self.class_numbers[name]

    def kind(self, kind):
        if kind is None:
            return -1
        key = describe(kind) if kind[0] not in ("text", "actions") else kind[0]
        if key not in self.kind_numbers:
            number = self.kind_numbers[key] = len(self.kinds)
            self.kinds.append(None)             # the place; a class can lead back to it
            if kind[0] == "base":
                entry = BASE, SORTS[kind[1]], kind[2], -1, 0
            elif kind[0] == "pointer":
                known = kind[1] is None or kind[1][0] != "class" or kind[1][1] in self.console.classes
                entry = POINTER, 0, 4, self.kind(kind[1]) if known else -2, 0
            elif kind[0] == "array":
                entry = ARRAY, 0, 0, self.kind(kind[1]), kind[2]
            elif kind[0] == "class":
                entry = CLASS, 0, 0, self.number_of(kind[1]), 0
            elif kind[0] == "address":
                entry = ADDRESS, 0, 4, self.kind(kind[1]), 0
            else:
                entry = {"function": FUNCTION, "text": TEXT, "actions": ACTIONS}[kind[0]], 0, 0, -1, 0
            self.kinds[number] = entry
        return self.kind_numbers[key]

    # ── Expressions ──────────────────────────────────────────────────────────────────────────────

    def compile(self, text):
        """The place of the steps in the list of all, and their number."""
        if text is None:
            return 0, 0
        steps = []
        self._compile(ast.parse(text, mode="eval").body, steps)
        start = len(self.code)
        self.code += steps
        return start, len(steps)

    def _name(self, name):
        return self.names.setdefault(name, len(self.names))

    def _compile(self, e, out):
        if isinstance(e, ast.Constant) and isinstance(e.value, int):
            out.append((NUMBER, e.value, 0))
        elif isinstance(e, ast.Name):
            out.append((FIELD, self._name(e.id), 0))
        elif isinstance(e, ast.BinOp) and type(e.op) in OPERATIONS:
            self._compile(e.left, out)
            self._compile(e.right, out)
            out.append((OPERATIONS[type(e.op)], 0, 0))
        elif isinstance(e, ast.Compare) and len(e.ops) == 1 and isinstance(e.ops[0], ast.Gt):
            self._compile(e.left, out)
            self._compile(e.comparators[0], out)
            out.append((GREATER, 0, 0))
        elif isinstance(e, ast.IfExp):
            self._compile(e.test, out)
            test = len(out)
            out.append(None)
            self._compile(e.body, out)
            end = len(out)
            out.append(None)
            out[test] = (JUMP_IF_ZERO, len(out) - test, 0)
            self._compile(e.orelse, out)
            out[end] = (JUMP, len(out) - end, 0)
        elif isinstance(e, ast.Subscript) and isinstance(e.value, ast.Call) and e.value.func.id == "of":
            self._compile(e.value.args[0], out)
            out.append((FIELD_OF, self._name(e.slice.value), self.number_of(e.value.args[1].value)))
        elif isinstance(e, ast.Call) and e.func.id in CALLS:
            for argument in e.args:
                self._compile(argument, out)
            out.append((CALLS[e.func.id], 0, 0))
        else:
            raise SystemExit(f"a rule has an expression that is not known here: {ast.unparse(e)}")

    # ── Classes ──────────────────────────────────────────────────────────────────────────────────

    def fill(self, c):
        name = c["name"]
        c["kind"] = self.kind(["class", name])
        ours, theirs = self.console.classes[name], {}
        for m in self.host.classes[name]["members"]:
            theirs.setdefault(m["name"], []).append(m)
        pairs = [(m, theirs[m["name"]].pop(0) if theirs.get(m["name"]) else None) for m in ours["members"]]
        if any(n is None for _, n in pairs) and name not in rules.EMPTY_ON_HOST:
            raise SystemExit(f"{name} has members that the host's class does not have")
        c["first"] = len(self.members)
        for m, n in pairs:
            if n is None:
                continue
            is_address = (m["type"] is not None and m["type"][0] in ("base", "array") and m["name"].startswith(("m_p", "m_address"))
                          and (m["type"] if m["type"][0] == "base" else m["type"][1])[0::2] == ["base", 4])
            self.members.append((self.kind(m["type"]), m["offset"], n["offset"], m.get("bit", 0), n.get("bit", 0), m.get("bits", 0),
                                 int(is_address)))
        c["count"] = len(self.members) - c["first"]
        c["first_field"] = len(self.fields)
        flat = self.flat(name) if name not in rules.EMPTY_ON_HOST else []
        for place, (owner, field, offset, kind, m) in enumerate(flat):
            self.fields.append(self.field(name, flat, place, owner, field, offset, kind, m))
        c["field_count"] = len(flat)
        c["size"], c["host_size"] = ours["size"], self.host.classes[name]["size"]
        c["digest"] = self.host.digest(name)
        c["cut"] = rules.SIZES.get(name, 0)
        c["tail"] = c["host_tail"] = 0
        if name in rules.TAILS:
            c["tail"], c["host_tail"] = self.console.offset(name, rules.TAILS[name]), self.host.offset(name, rules.TAILS[name])
        c["size_rule"] = 2 if name in rules.ANY_SIZE else 1 if name in rules.ORIGINAL_SIZE else 0
        expression, derived = rules.CLASSES.get(name, (None, {}))
        c["selector"], c["selector_count"] = self.compile(expression)
        c["derived"] = [(number, self.number_of(other)) for number, other in derived.items() if other in self.console.classes]

    def flat(self, name):
        """As Resource.fields."""
        out = []
        for m in self.console.classes[name]["members"]:
            if m["name"] in ("(base)", ""):
                out += [(o, n, m["offset"] + at, k, x) for o, n, at, k, x in self.flat(m["type"][1])]
            else:
                out.append((name, m["name"], m["offset"], m["type"], m))
        return out

    def field(self, name, flat, place, owner, field, offset, kind, m):
        rule, flags = rule_of(owner, field), 0
        first = count = 0
        rule_kind = -1
        if rule is not None and rule.startswith("="):
            rule = (next(k for k, v in BASES.items() if v == kind[1]) if kind[1][0] == "base" else describe(kind[1])) + rule[1:]
        if field.startswith("_vptr$"):
            flags |= IS_TABLE
        elif owner.startswith("atArray<") and field == "m_data":
            flags |= IS_ARRAY_DATA
        elif rule is not None:
            flags |= HAS_RULE
            if rule == "none":
                flags |= RULE_IS_NONE
            else:
                parsed, text = split_rule(rule)
                rule_kind = self.kind(parsed)
                first, count = self.compile(text)
        else:
            behind = [(k, o - offset) for _, _, o, k, _ in flat[place + 1:place + 3]]
            if kind[0] == "pointer" and behind == [(BASES["u16"], 4), (BASES["u16"], 6)] and "apacity" in flat[place + 2][1]:
                flags |= MAY_BE_LIST
            if kind[0] == "base" and re.match(r"m_p[A-Z]", field) and kind[2] == 4:
                flags |= IS_ADDRESS
            if field.startswith("(unnamed") or (kind[0] == "class" and self.console.classes.get(kind[1], {}).get("union")
                                                and kind[1] not in SPECIAL and not self.plain(kind)):
                flags |= IS_BAD_UNION
        if rules.POINTERS.get(owner, {}).get(field, "").startswith("none"):
            flags |= EMPTIES_VOID
        bits = m.get("bits", 0)
        return (self._name(field), self._text(f"{owner}.{field}"), self.kind(kind), offset, m.get("bit", 0) if bits else 0, bits,
                flags, rule_kind, first, count)

    def _text(self, text):
        self.texts = getattr(self, "texts", {})
        return self.texts.setdefault(text, len(self.texts))

    def plain(self, kind):
        """As Resource.plain."""
        if kind[0] == "class":
            return all(self.plain(m["type"]) for m in self.console.classes[kind[1]]["members"])
        return kind[0] == "base" and kind[2] == 4 or kind[0] == "array" and self.plain(kind[1])

    # ── Output ───────────────────────────────────────────────────────────────────────────────────

    def write(self):
        derived, classes = [], []
        for c in self.classes:
            classes.append(f'{{"{c["name"]}", 0x{c["digest"]}ull, {c["size"]}, {c["host_size"]}, {c["first"]}, {c["count"]}, '
                           f'{c["first_field"]}, {c["field_count"]}, {c["cut"]}, {c["tail"]}, {c["host_tail"]}, {c["size_rule"]}, '
                           f'{c["selector"]}, {c["selector_count"]}, {len(derived)}, {len(c["derived"])}, {c["kind"]}}},')
            derived += c["derived"]
        roots = []
        for pattern, root in ROOTS:
            start, _, rest = pattern.partition("(")
            middle, _, end = rest.partition(")")
            roots += [(start + part + end, root) for part in (middle.split("|") if rest else [""])]

        def rows(name, kind, entries):
            text = ["{" + ", ".join(map(str, e)) + "}," if isinstance(e, tuple) else e for e in entries]
            return f"const {kind} {name}[] = {{\n" + "\n".join(text) + "\n};\n"
        body = "".join([
            rows("kKinds", "Kind", self.kinds), rows("kMembers", "Member", self.members), rows("kFields", "Field", self.fields),
            rows("kDerived", "Derived", derived), rows("kSteps", "Step", self.code), rows("kClasses", "Class", classes),
            rows("kFieldNames", "char* const", [f'"{n}",' for n in self.names]),
            rows("kUsers", "char* const", [f'"{n}",' for n in self.texts]),
            rows("kRoots", "Root", [f'{{"{path}", {self.class_numbers[root]}}},' for path, root in roots])])
        head = (f"const uint32_t kConverterVersion = {VERSION};\nconst uint32_t kResourceMark = 0x{MARK:X};\n")
        digest = hashlib.sha256((head + body).encode()).hexdigest()[:16]
        return f"// Made by tools/assets/export_tables.py\n{head}const uint64_t kTablesDigest = 0x{digest}ull;\n{body}"


def main():
    target, output = sys.argv[1:3]
    Path(output).write_text(Tables(target).write())


if __name__ == "__main__":
    main()
