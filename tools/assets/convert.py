"""convert.py: converts the game's files for the host, once, before the game runs.

    python3 -m tools.assets.convert                     everything that can be converted
    python3 -m tools.assets.convert --list              what there is and what would be done
    python3 -m tools.assets.convert TEXT...             only files with one of the texts in their path; level/austria: both parts
    ... --check                                         also reads each converted file back, see check.py
    ... --game FOLDER --output FOLDER                   default: gamefiles and converted/assets
    ... --jobs N                                        N files at once; each needs up to 3 GB of memory

A file is done again only if it, the converter, or the layout or a rule of a class in it has changed. If one file fails, its name is
printed, the others go on, and the old converted file stays. A file whose kind the converter does not know yet is LEFT OUT of
the archive, so that the game says that it is missing and does not read something it cannot use.
"""

import argparse
import hashlib
import json
import multiprocessing
import re
import struct
import sys
import time
from collections import Counter
from pathlib import Path

from . import rules
from .image import Image
from .layout import OUTPUT, ROOT, Layouts
from .resource import Resource
from .rpf import FOLDER, HEADER, Archive
from .store import Store

VERSION = 3             # to be raised when a change of the converter changes what it writes; the game wants the same number
MARK = 0x54544356       # "TTCV" at +0x10 of a converted resource file, a word that the game does not read
SOUNDS = "audio"        # the folder of the sound banks: the game opens that archive itself, see src/platform/apple/host_assets.cpp
FIRST = "assets/assets.rpf"     # small, and the game does not start without the files in it: always converted
LIMIT = 0xFFFFFFFF      # the game keeps the places of the files in 32 bits

# The class of the first object, by the path of the file
ROOTS = [
    (r"resource/level/", "lvlLevel"),
    (r"resource/table/", "lvlTable"),
    (r"resource/flash/", "rage::swfFILE"),
    (r"resource/portraits/", "PortraitResource"),
    (r"resource/(characters|charlowres)/", "pongPlayer"),
    (r"resource/props/", "pongPaddle"),
    (r"resource/ambients/", "fxAmbient"),
    (r"resource/crowd/", "fxCrowdManager"),
]


class RuleDigests:
    """What rules.py says about the classes of a file, so that a new rule does not make every file old."""

    def __init__(self, layouts, module=rules):
        self.classes, self.module, self._of_class = layouts.classes, module, {}

    def _parts(self, name, found):
        """The class with its bases and the classes of its members."""
        if name in found or name not in self.classes:
            return
        found.add(name)
        for member in self.classes[name]["members"]:
            kind = member["type"]
            while kind[0] == "array":
                kind = kind[1]
            if kind[0] == "class":
                self._parts(kind[1], found)

    def of_class(self, name):
        if name not in self._of_class:
            found, m = set(), self.module
            self._parts(name, found)
            self._of_class[name] = [[part, m.POINTERS.get(part, m.POINTERS.get(part.partition("<")[0] + "<>")), m.CLASSES.get(part),
                                     m.SIZES.get(part), m.TAILS.get(part)] for part in sorted(found)]
        return self._of_class[name]

    def of_file(self, classes):
        text = json.dumps([self.of_class(name) for name in sorted(classes)], sort_keys=True, default=str)
        return hashlib.sha256(text.encode()).hexdigest()[:16]


def root_of(path):
    return next((root for pattern, root in ROOTS if re.search(pattern, path)), None)


working = None          # for the processes of prepare(): the converter and its tasks


def attempt_task(number):
    converter, tasks = working
    path, archive, entry, _ = tasks[number]
    return number, *converter.attempt(path, archive.read(entry))


class Converter:
    def __init__(self, store, wanted, check):
        self.store, self.wanted, self.check = store, [w.lower() for w in wanted], check
        self.count, self.missing, self.failed = Counter(), Counter(), []
        self.tried = set()                                      # files that failed in this run
        self.console, self.host = Layouts("console"), Layouts("macos")
        old = rules.without_member(self.console.classes)
        if old:
            raise SystemExit(f"rules.py names classes or members that do not exist any more: {', '.join(old)}")
        self.rules = RuleDigests(self.console)
        phone = Layouts("ios")
        self.digests = {name: self.host.digest(name) for name in self.host.classes}
        different = [n for n, d in self.digests.items() if n not in phone.classes or phone.digest(n) != d]
        if different:
            raise SystemExit(f"macOS and iOS lay out {len(different)} classes differently ({different[:3]}): this needs two sets")

    def is_wanted(self, path):
        return not self.wanted or path.startswith(FIRST) or any(all(part in path for part in w.split("/")) for w in self.wanted)

    def is_new(self, path, source):
        old = self.store.files.get(path)
        return (old is not None and old["source"] == source and old["converter"] == VERSION
                and old["rules"] == self.rules.of_file(old["classes"])
                and all(self.digests.get(n) == h[0] and self.console.digest(n) == h[1] for n, h in old["classes"].items()))

    def resource(self, path, data):
        source = Resource(data, self.console, root_of(path))
        source.problems.update(source.missed())
        image = Image(source, self.host)
        if image.problems:
            raise ValueError("; ".join(f"{text} ({n})" for text, n in image.problems.most_common(3)))
        if not rules.may_have_size(root_of(path), image.size, len(data)):
            raise ValueError(f"the converted file has {image.size} bytes, the original {len(data)}: the game's buffer may be too small")
        if self.check:
            from .check import Check
            result = Check(Resource(data, self.console, root_of(path)), image)
            if not result.report():
                raise ValueError("it does not have the values of the original")
        return image.pack(MARK), image.size, {n: [d, self.console.digest(n)] for n, d in image.layouts().items()}

    def file(self, path, archive, entry):
        """Converts one file of an archive if that is needed. Returns its record, or None if there is none."""
        stored = bytes(archive.data[entry.offset:entry.offset + entry.stored])
        is_resource = path.endswith(".xeck")
        if is_resource and root_of(path) is None:
            self.missing[path.split("/")[-3] if path.count("/") > 2 else path] += 1
            return None
        source = hashlib.sha256(stored).hexdigest()
        if not self.is_wanted(path):
            # One outdated file would make the game refuse the whole archive, so what was there is converted again.
            if path not in self.store.files or self.is_new(path, source):
                self.count["not asked for"] += 1
                return self.store.files.get(path)
        if self.is_new(path, source):
            self.count["not changed"] += 1
            return self.store.files[path]
        if path in self.tried:
            return None
        if is_resource:
            return self.keep(path, source, *self.attempt(path, archive.read(entry)))
        # As it is; the game's code reads it in its own byte order.
        return self.keep(path, source, ([(0, stored)], entry.size, {}), None, entry.stored)

    def attempt(self, path, data):
        """Returns the result of resource() and None, or None and what went wrong."""
        try:
            return self.resource(path, data), None
        except (ValueError, IndexError, KeyError, NameError, struct.error) as e:
            return None, f"{path}: {type(e).__name__} {e}"

    def keep(self, path, source, result, problem, stored=None):
        """Puts a converted file into the store. Returns its record."""
        if problem is not None:
            self.failed.append(problem)
            self.tried.add(path)
            return None
        pieces, size, classes = result
        record = {"stored": size if stored is None else stored, "size": size, "source": source, "converter": VERSION,
                  "rules": self.rules.of_file(classes), "classes": classes,
                   "pieces": [[at, len(d), *self.store.put(d)[::-1]] for at, d in pieces if d]}
        self.store.files[path] = record
        self.count["converted" if stored is None else "copied"] += 1
        return record

    def prepare(self, path, name, jobs):
        """Converts the resource files of an archive in several processes; run() then finds them in the store."""
        global working
        tasks = []
        for full, archive, entry in Archive.open(path).walk(name.lower() + "/"):
            if full.endswith(".xeck") and root_of(full) is not None and self.is_wanted(full):
                source = hashlib.sha256(bytes(archive.data[entry.offset:entry.offset + entry.stored])).hexdigest()
                if not self.is_new(full, source):
                    tasks.append((full, archive, entry, source))
        if len(tasks) < 2:
            return
        working = self, tasks
        # The children are copies of this process, so they have the layouts and the archive already.
        with multiprocessing.get_context("fork").Pool(min(jobs, len(tasks)), maxtasksperchild=4) as pool:
            for number, *result in pool.imap_unordered(attempt_task, range(len(tasks))):
                full, _, _, source = tasks[number]
                self.keep(full, source, *result)
                print(f"{full}: {'FAILED' if result[0] is None else 'done'}", flush=True)
                self.store.save()

    def archive(self, archive, path):
        """Returns (size, pieces, classes, number of files) of an archive that has the converted files, with a new index."""
        raw, names = archive._raw, archive._names
        places = {(e.offset, e.stored): e for e in archive.entries}        # an empty file has the place of the next one
        index, data = [raw[0]], []
        folders, number_of_files = [0], 0
        while folders:
            at = folders.pop(0)
            word, first, number, _ = index[at]
            start = len(index)
            for old in raw[first:first + number]:
                name = archive._name(old[0])
                if old[0] >> 24 == FOLDER:
                    folders.append(len(index))
                    index.append(old)
                    self.folder[len(index) - 1] = self.folder.get(at, "") + name + "/"
                    continue
                full = f"{path}/{self.folder.get(at, '')}{name}".lower()
                entry = places[old[1], old[2]]
                if name.lower().endswith(".rpf"):
                    kept, self.folder = self.folder, {}
                    size, pieces, classes, files = self.archive(Archive(archive.read(entry), full), full)
                    self.folder = kept
                    record = {"stored": size, "size": size, "pieces": pieces, "classes": classes}
                    number_of_files += files
                else:
                    record = self.file(full, archive, entry)
                    number_of_files += record is not None
                if record is not None:
                    data.append((len(index), record))
                    index.append((old[0], 0, record["stored"], record["size"]))
            index[at] = (word, start, len(index) - start, len(index) - start)
        head = b"".join(struct.pack("<4I", *e) for e in index)
        end = (HEADER + len(head) + len(names) + 0x7FF) // 0x800 * 0x800
        pieces, classes = [], {}
        for number, record in data:
            word, _, stored, size = index[number]
            index[number] = (word, end, stored, size)
            pieces += [[end + at, length, *rest] for at, length, *rest in record["pieces"]]
            classes |= record["classes"]
            end = (end + stored + 0x7FF) // 0x800 * 0x800
        head = b"".join(struct.pack("<4I", *e) for e in index) + names
        first = struct.pack("<4s5I", b"RPF0", len(head), len(index), 0, 0, 0).ljust(HEADER, b"\0") + head
        place, length = self.store.put(first)
        return end, [[0, length, length, place], *pieces], classes, number_of_files

    def run(self, path, name):
        self.folder = {}
        size, pieces, classes, files = self.archive(Archive.open(path), name)
        if size > LIMIT:
            raise ValueError(f"{name} would have {size} bytes; the last place that the game can name is {LIMIT}")
        self.store.save()                                       # the pieces must be there before the map
        self.store.map(name, VERSION, size, [(at, length, place) for at, length, _, place in pieces],
                       {n: h[0] for n, h in classes.items()})
        if not files:
            print(f"{name}: EMPTY, nothing in it is converted yet")
        return size


def main():
    parser = argparse.ArgumentParser(usage=__doc__)
    parser.add_argument("wanted", nargs="*")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--game", type=Path, default=ROOT / "gamefiles")
    parser.add_argument("--output", type=Path, default=OUTPUT / "assets")
    parser.add_argument("--jobs", type=int, default=1)
    options = parser.parse_args()
    assets = options.game / "assets"
    archives = sorted(p for p in assets.rglob("*")
                      if p.suffix.lower() == ".rpf" and p.relative_to(assets).parts[0].lower() != SOUNDS)
    if not archives:
        raise SystemExit(f"no archives in {assets}")
    if options.list:
        kinds = Counter()
        for path in archives:
            for name, archive, entry in Archive.open(path).walk(path.relative_to(options.game).as_posix().lower() + "/"):
                kind = "not known yet" if name.endswith(".xeck") and root_of(name) is None else "to convert" \
                    if name.endswith(".xeck") else "to copy"
                kinds[path.name, Path(name).suffix.lower(), kind] += 1
        for key, n in sorted(kinds.items()):
            print(f"{n:6}  {'  '.join(key)}")
        return
    started = time.time()
    converter = Converter(Store(options.output), options.wanted, options.check)
    for path in archives:
        name = path.relative_to(options.game).as_posix()
        try:
            if options.jobs > 1:
                converter.prepare(path, name, options.jobs)
            size = converter.run(path, name)
            if size:
                print(f"{name}: {size} bytes")
        except (ValueError, OSError) as e:
            converter.failed.append(str(e))
    converter.store.save()
    print(f"{', '.join(f'{n} {k}' for k, n in converter.count.items())}; {converter.store.written} bytes written, "
          f"{converter.store.shared} were there already, {converter.store.unused()} not used any more, {time.time() - started:.1f} s")
    if converter.missing:
        print("LEFT OUT, kind not known yet:", ", ".join(f"{k} {n}" for k, n in converter.missing.items()))
    for text in converter.failed:
        print("FAILED", text, file=sys.stderr)
    raise SystemExit(bool(converter.failed))


if __name__ == "__main__":
    main()
