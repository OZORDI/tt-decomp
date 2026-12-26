"""app_store_connect.py: what has to be typed into App Store Connect to set up the achievements.

    python3 -m tools.achievements.app_store_connect --bundle-id BUNDLE [--format table|csv]

Reads src/platform/apple/achievement_list.inc, the same list that the program is built from. BUNDLE is the value of
TT_APPLE_BUNDLE_ID; without it the default of CMakeLists.txt is used. Sends nothing anywhere.
"""

import argparse
import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LIST = ROOT / "src/platform/apple/achievement_list.inc"
STRING = r'"((?:[^"\\]|\\.)*)"'
ENTRY = re.compile(r"^ACHIEVEMENT\((\d+), " + STRING + r", (\d+), (true|false),\s+" + STRING + r",\s+" + STRING +
                   r",\s+" + STRING + r"\)$", re.MULTILINE)
COLUMNS = ("Number", "Reference name and title", "Achievement ID", "Points", "Hidden", "More than once",
           "Description before", "Description after")


def default_bundle_id():
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    return re.search(r'set\(TT_APPLE_BUNDLE_ID "([^"]+)"', text).group(1)


def read(bundle_id):
    """The rows, after a check of the limits: 100 points each, 1000 together, identifiers of at most 100 characters."""
    text = LIST.read_text(encoding="utf-8")
    prefix = bundle_id.replace("-", "_") + "."      # as in CMakeLists.txt
    rows = []
    for number, key, points, hidden, name, before, after in ENTRY.findall(text):
        rows.append((int(number), name, prefix + key, int(points), "Yes" if hidden == "true" else "No", "No",
                     before, after))
    if len(rows) != len(re.findall(r"^ACHIEVEMENT\(", text, re.MULTILINE)):
        raise ValueError(f"{LIST}: an entry does not have the usual shape")
    if len({row[2] for row in rows}) != len(rows) or any(len(row[2]) > 100 for row in rows):
        raise ValueError("an achievement ID is there twice or too long")
    if any(not 1 <= row[3] <= 100 for row in rows) or sum(row[3] for row in rows) > 1000:
        raise ValueError("too many points")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--bundle-id", default=default_bundle_id())
    parser.add_argument("--format", choices=("table", "csv"), default="table")
    arguments = parser.parse_args()
    rows = read(arguments.bundle_id)
    if arguments.format == "csv":
        writer = csv.writer(sys.stdout)
        writer.writerow(COLUMNS)
        writer.writerows(rows)
        return
    print("|" + "|".join(COLUMNS) + "|")
    print("|" + "-|" * len(COLUMNS))
    for row in rows:
        print("|" + "|".join(map(str, row)) + "|")


if __name__ == "__main__":
    main()
