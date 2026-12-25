"""check_damage.py: tests check.py. It changes one bit at a time in a converted file; check.py has to find each.

    python3 -m tools.assets.check_damage ARCHIVE NAME ROOT

One place of each sort: every sort of member that is compared, a text, indices, a number of each vertex format that is in
use, and the first and the last level of a texture of each format. The file itself is not touched.
"""

import sys

import numpy as np

from .check import MOVED, Check
from .image import Image
from .layout import Layouts, describe
from .resource import Resource, texture_words
from .texture import NAMES, Texture

FORMATS = ["float", "float2", "float3", "float4", "color", "packed 10 11 11", "half2", "half4"]


def places(r, image, check):
    """{what: offset of a byte in the image}"""
    out, base = {}, r.base
    for region, to in image.placed:
        if region.kind[0] == "text":
            out.setdefault("text", to - base)
            continue
        name = describe(region.kind)
        for leaf in check.leaves[name]:
            if leaf.kind != "bits" and (leaf.owner, leaf.name) not in MOVED and "(unnamed" not in leaf.owner:
                out.setdefault(f"{leaf.kind} of {leaf.size} bytes", to - base + check.offsets[name][leaf.offset])
    starts = {}
    word = next(m["offset"] for m in image.host.classes["D3DBuffer"]["members"] if m["name"] == "m_address")
    first = {g.address: to for g, to in image.placed}
    for kind, _, size, o in r.blobs:
        if kind == "texture":
            t = Texture(texture_words(o))
            at = first[o["at"]] - base
            levels, _ = t.host()
            number = np.frombuffer(check.memory, "<u4", 10, at)
            for level, _, offset, _, _ in (levels[0], levels[-1]):
                start = int(number[5 if level == 0 else 9]) & 0xFFFFF000
                out.setdefault(f"{NAMES.get(t.format, t.format)} {'last level' if level else 'level 0'}", start - base + offset)
            continue
        buffer = r.value(o["at"] + (0xC if kind == "indices" else 0x10), ["base", "uint", 4])
        start = (int(np.frombuffer(check.memory, "<u4", 1, first[buffer] - base + word)[0]) & ~3) - base
        if kind == "indices":
            out.setdefault("indices", start + size - 1)
            continue
        fvf = r.value(o["at"] + 8, ["base", "uint", 4])
        stream = sum(r.value(fvf + 4 + 2 * i, ["base", "uint", 2]) << 16 * i for i in range(6))
        for channel in range(30):
            if r.value(fvf, ["base", "uint", 4]) >> channel & 1:
                last = (size // o["m_stride"] - 1) * o["m_stride"]
                out.setdefault(f"vertices, {FORMATS[stream >> 3 * channel & 7]}", start + last + r.data[o["at"] - base + 0x20 + channel])
    return out


def main():
    from .rpf import Archive
    archive, wanted, root = sys.argv[1:4]
    console, host = Layouts("console"), Layouts("macos")
    name, a, entry = next(f for f in Archive.open(archive).walk() if wanted in f[0] and f[0].endswith(".xeck"))
    r = Resource(a.read(entry), console, root)
    image = Image(r, host)
    good = Check(r, image)
    print(f"{name}: not damaged: {'no difference' if not good.failures else dict(good.failures)}")
    missed = 0
    for what, at in places(r, image, good).items():
        def damage(memory):
            memory[at] ^= 1
            return bytes(memory)
        found = Check(r, image, damage).failures
        missed += not found
        print(f"  {what:28} {'found: ' + '; '.join(found) if found else 'NOT FOUND'}")
    print("  PASS" if not missed and not good.failures else f"  FAIL: {missed} not found")
    raise SystemExit(bool(missed or good.failures))


if __name__ == "__main__":
    main()
