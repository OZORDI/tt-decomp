"""Do the classes and members that rules.py names still exist? Run it after classes were renamed.

    python3 -m tools.assets.check_rules
"""
import re
import sys

from . import rules
from .layout import Layouts


def members(layouts, name):
    """Names of the members, with those of the base classes."""
    found, todo = set(), [name]
    while todo:
        layout = layouts.classes.get(todo.pop())
        if layout is None:
            continue
        for member in layout["members"]:
            found.add(member["name"])
            if member["name"] == "(base)":
                todo.append(member["type"][1])
    return found


def main():
    layouts = Layouts("console")
    instances = {}
    for name in layouts.classes:
        instances.setdefault(re.sub(r"<.*", "<>", name), []).append(name)
    wanted = [(name, list(members)) for name, members in rules.POINTERS.items()]
    wanted += [(name, [tail]) for name, tail in rules.TAILS.items()]
    wanted += [(name, [field.split()[0]]) for name, (field, _) in rules.CLASSES.items() if field != "0"]
    faults = 0
    for name, names in wanted:
        layouts_of_name = instances.get(name) or ([name] if name in layouts.classes else [])
        if not layouts_of_name:
            print(f"no class {name}")
            faults += 1
            continue
        known = set().union(*(members(layouts, one) for one in layouts_of_name))
        for member in names:
            if member not in known:
                print(f"no member {name}.{member}")
                faults += 1
    print(f"{len(wanted)} rules, {faults} faults")
    return faults != 0


if __name__ == "__main__":
    sys.exit(main())
