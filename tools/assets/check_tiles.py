"""check_tiles.py: compares texture.py with the game's own function that brings a level into tiles.

    python3 -m tools.assets.check_tiles TESTER ARCHIVE...           every size and format in these archives
    python3 -m tools.assets.check_tiles TESTER --only BC1:64x64:7   one texture: format, size, levels

TESTER is the folder of the PowerPC interpreter that this project's differential tester uses (cpu.py, orig.py); it is not a
part of the repository and reads the user's own copy of the program.

XGTileTextureLevel 0x8243F118 of the original is run, not read: it tiles a level whose words are their own addresses. What
texture.py takes out of the result must then be the addresses in order. The place of small levels in the shared tile comes
from the same function, which asks 0x8243FD88.
"""

import re
import sys
import time
from collections import Counter

import numpy as np

from .texture import BITS, COMPRESSED, NAMES, Texture, order

SOURCE, TARGET, STACK = 0x40000000, 0x50000000, 0x70000000 - 0x1000


def words(format_, width, height, levels):
    """The words of a tiled texture as the game's files have them."""
    edge = 4 if format_ in COMPRESSED else 1
    pitch = ((width + edge * 32 - 1) // (edge * 32) * edge * 32) // 32
    return [1 << 31 | pitch << 22, format_, (width - 1) | (height - 1) << 13, 0, (levels - 1) << 6, 1 << 9 | 1 << 11]


def level(orig, t, number):
    """Tiles one level with the original's code. Returns the number of blocks that are at another place than expected."""
    wide, high = t.blocks(number)
    row = wide * t.block
    memory = orig.Mem(lambda a: a if SOURCE <= a < SOURCE + 0x8000000 else 0, [])
    memory.w_(STACK + 84, 4, row)                               # the 9th and 10th argument: bytes in a row, no rectangle
    memory.w_(STACK + 92, 4, 0)
    # The function wants the address of the level itself and goes back to the shared tile: ask how far that is.
    asked = orig.Mem(lambda a: 0, [])
    back = orig.call(0x8243FD88, (t.width, t.height, 1, number, t.format, 1, 0, 0x60000000), mem=asked).r[3] & 0xFFFFFFFF
    orig.call(0x8243F118, (t.width, t.height, number, t.format, 0, TARGET + back, 0, SOURCE), mem=memory, limit=1 << 40)
    _, _, _, w, h, x, y = next(c for c in t.console() if c[0] == number)
    places = order(w, h, t.block).reshape(h, w)[y:y + high, x:x + wide]
    wrong = 0
    for j in range(high):
        for i in range(wide):
            here, there = TARGET + int(places[j, i]) * t.block, SOURCE + j * row + i * t.block
            wrong += any(memory.r(here + k, 1) != (there + k & ~3) >> 8 * (3 - (there + k & 3)) & 0xFF for k in range(t.block))
    return wrong, wide * high


def main():
    sys.path.insert(0, sys.argv[1])
    import orig
    shapes = Counter()
    if sys.argv[2] == "--only":
        name, w, h, n = re.fullmatch(r"(\w+):(\d+)x(\d+):(\d+)", sys.argv[3]).groups()
        shapes[next(k for k, v in NAMES.items() if v == name), int(w), int(h), int(n)] = 1
    else:
        from .convert import root_of
        from .layout import Layouts
        from .resource import Resource, texture_words
        from .rpf import Archive
        console = Layouts("console")
        for path in sys.argv[2:]:
            for name, a, entry in Archive.open(path).walk(path + "/"):
                if name.endswith(".xeck") and root_of(name):
                    for kind, _, _, o in Resource(a.read(entry), console, root_of(name)).blobs:
                        if kind == "texture":
                            t = Texture(texture_words(o))
                            shapes[t.format, t.width, t.height, t.levels] += 1
                            if not t.tiled or not t.packed:
                                print(f"{name}: a texture that is not tiled or has no shared tile: {t.width}x{t.height}")
    bad = blocks = levels = 0
    for (format_, w, h, n), count in sorted(shapes.items(), key=lambda s: s[0][1] * s[0][2] * BITS[s[0][0]]):
        t, started, found = Texture(words(format_, w, h, n)), time.time(), []
        for number in range(n):
            wrong, all_ = level(orig, t, number)
            blocks, levels = blocks + all_, levels + 1
            if wrong:
                found.append(f"level {number}: {wrong} of {all_}")
        bad += len(found)
        print(f"{NAMES.get(format_, format_)} {w}x{h}, {n} levels, x{count}: {'; '.join(found) or 'equal'} ({time.time() - started:.1f} s)",
              flush=True)
    print(f"TOTAL {len(shapes)} sorts of textures, {levels} levels, {blocks} blocks: {f'{bad} levels WRONG' if bad else 'all equal'}")
    raise SystemExit(bool(bad))


if __name__ == "__main__":
    main()
