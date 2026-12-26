"""shader_library.py: makes one Metal library of all shaders of the game for each platform, ahead of time.

    python3 -m tools.assets.shader_library [macos] [ios] [--jobs N] [--only TEXT]

Writes converted/shaders/shaders-PLATFORM.metallib. The game's effects (.fxc in assets.rpf) have shaders for the graphics chip
of the console. XenosRecomp (tools/XenosRecomp, an open-source program with changes for this game, see docs/apple/SHADERS.md)
translates each one to Metal's language, and Apple's compiler makes the library. Nothing is compiled while
the game runs. A function is called vs_HASH or ps_HASH, with the first 16 digits of the SHA-256 of the shader as it is in the
effect. A shader is compiled again only if its text has changed.
"""

import argparse
import hashlib
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from .layout import OUTPUT, ROOT
from .rpf import Archive
from . import soft_shadows

# The oldest systems with everything that src/platform/apple uses, see docs/apple/SHADERS.md
TARGETS = {
    "macos": ("macosx", "air64-apple-macos14.0"),
    "ios": ("iphoneos", "air64-apple-ios17.0"),
}
# "preserve-invariance": without it Metal ignores [[invariant]], and hair, drawn several times over itself, gets holes.
FLAGS = ("-D__air__", "-Wno-unused-variable", "-fmetal-math-mode=relaxed", "-fpreserve-invariance")
VERSION = 3    # the program refuses a library with another one: kLibraryVersion in src/platform/apple/metal_pipelines.mm
MARK = f"kernel void shader_library_version_{VERSION}() {{}}\n"
MODULES = (ROOT / "build_xenos/metal_modules").resolve()    # not in the user's cache; the compiler refuses it under another path
PIXEL, VERTEX = 0x102A0E00, 0x102A0E01
TRANSLATOR = ROOT / "build_xenos/XenosRecomp/XenosRecomp"
SOURCES = ROOT / "tools/XenosRecomp/XenosRecomp"
COMMON = SOURCES / "shader_common.h"


def containers(data):
    """The shaders in an effect: 9 words, then the description and the instructions, whose sizes are the words 1 and 2."""
    at = data.find(b"\x10\x2A\x0E")
    while at >= 0:
        if at + 36 <= len(data):
            mark, described, instructions = struct.unpack_from(">3I", data, at)
            size = described + instructions
            if mark in (PIXEL, VERTEX) and 36 <= described and 0 < instructions and at + size <= len(data):
                yield "vs" if mark == VERTEX else "ps", bytes(data[at:at + size])
                at += size - 1
        at = data.find(b"\x10\x2A\x0E", at + 1)


def name_of(stage, shader):
    return f"{stage}_{hashlib.sha256(shader).hexdigest()[:16]}"


def shaders(game):
    found = {}
    archive = Archive.open(game / "assets/assets.rpf")
    for entry in archive.entries:
        if entry.path.lower().endswith(".fxc"):
            for stage, shader in containers(archive.read(entry)):
                found[name_of(stage, shader)] = (stage, shader)
    return dict(sorted(found.items()))


def run(*command):
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError((result.stderr or result.stdout).strip()[:2000])
    return result.stdout


def translate(name, shader, folder):
    """Writes NAME.metal and returns its path; the old file stays if the text is the same."""
    with tempfile.TemporaryDirectory() as temporary:
        source, text = Path(temporary) / "shader.bin", Path(temporary) / "shader.metal"
        source.write_bytes(shader)
        run(TRANSLATOR, source, text, COMMON)
        new = text.read_text()
    # Every shader has its own copy of the common functions, which must not meet in the library. A namespace without a
    # name would not do: a shader whose arguments have types from there is not visible outside and is left out.
    head, entry = "using namespace metal;\n", re.search(r"^\[\[(vertex|fragment)\]\]$", new, re.M)
    if new.count(head) != 1 or entry is None:
        raise RuntimeError(f"{name}: the translator writes another text than expected")
    patched = soft_shadows.patch(name, new)
    snippet = f"#ifdef __air__\n{soft_shadows.snippet()}#endif\n" if patched != new else ""
    new, entry = patched, re.search(r"^\[\[(vertex|fragment)\]\]$", patched, re.M)
    new = new[:entry.start()] + f"{snippet}}}  // namespace common_{name}\nusing namespace common_{name};\n" + new[entry.start():]
    new = new.replace(head, head + f"namespace common_{name} {{\n")
    # Not with -D: the compiler would build its modules again for every other set of macros, 11 MB each.
    new = re.sub(r"\bshaderMain\b", name, new)
    path = folder / f"{name}.metal"
    if not path.exists() or path.read_text() != new:
        path.write_text(new)
    return path


def compile_one(target, name, text, folder):
    sdk, triple = TARGETS[target]
    key = hashlib.sha256(text.read_bytes() + " ".join((triple, *FLAGS)).encode()).hexdigest()[:16]
    air = folder / target / f"{name}.{key}.air"
    if not air.exists():
        for old in air.parent.glob(f"{name}.*.air"):
            old.unlink()
        temporary = air.with_suffix(".new")
        run("xcrun", "-sdk", sdk, "metal", "-target", triple, *FLAGS, f"-fmodules-cache-path={MODULES}",
            "-c", text, "-o", temporary)
        temporary.rename(air)
    return air


def main():
    parser = argparse.ArgumentParser(usage=__doc__)
    parser.add_argument("targets", nargs="*")
    parser.add_argument("--game", type=Path, default=ROOT / "gamefiles")
    parser.add_argument("--output", type=Path, default=OUTPUT / "shaders")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--only", default="", help="only translate shaders with this text in their name, and make no library")
    options = parser.parse_args()
    targets = options.targets or list(TARGETS)
    if any(t not in TARGETS for t in targets):
        parser.error(f"targets: {', '.join(TARGETS)}")
    if not TRANSLATOR.exists():
        raise SystemExit(f"{TRANSLATOR} is missing, see docs/apple/SHADERS.md")
    if any(s.stat().st_mtime > TRANSLATOR.stat().st_mtime for s in SOURCES.iterdir() if s.suffix in (".cpp", ".h")):
        raise SystemExit("XenosRecomp is older than its sources, build it first: cmake --build build_xenos")
    work = options.output / "work"
    for target in targets:
        (work / target).mkdir(parents=True, exist_ok=True)
    found = {n: s for n, s in shaders(options.game).items() if options.only in n}
    failed = []

    def one(item):
        name, (_, shader) = item
        try:
            text = translate(name, shader, work)
            return {t: compile_one(t, name, text, work) for t in targets}
        except (RuntimeError, OSError) as e:
            failed.append(f"{name}: {e}")
            return {}

    with ThreadPoolExecutor(options.jobs) as pool:
        made = list(pool.map(one, found.items()))
    for text in failed:
        print("FAILED", text, file=sys.stderr)
    print(f"{len(found)} shaders, {len(failed)} failed")
    if failed or options.only:
        raise SystemExit(bool(failed))
    mark = work / "version.metal"
    mark.write_text(MARK)
    for target in targets:
        version = compile_one(target, "version", mark, work)
        library = options.output / f"shaders-{target}.metallib"
        temporary = library.with_suffix(".new")
        run("xcrun", "-sdk", TARGETS[target][0], "metallib", "-o", temporary, version, *[m[target] for m in made])
        names = run("xcrun", "-sdk", TARGETS[target][0], "metal-nm", temporary)
        absent = [name for name in found if not re.search(rf"\b{name}\b", names)]
        if absent:
            raise SystemExit(f"{library.name}: {len(absent)} shaders are not in it, {absent[:3]}")
        temporary.replace(library)
        print(f"{library.name}: {library.stat().st_size} bytes")


if __name__ == "__main__":
    main()
