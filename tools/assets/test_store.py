"""test_store.py: tests the store and the game's loader for it with made-up data.

    python3 -m tools.assets.test_store

Compiles src/platform/apple/host_assets.cpp with a small program and lets it read archives that store.py has written: whole
ones, and ones that it has to refuse.
"""

import os
import random
import re
import struct
import subprocess
import tempfile
from pathlib import Path

from .convert import VERSION
from .layout import ROOT
from .store import FORMAT, Store

MAIN = r"""
#include "platform/host_assets.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
const char* appFiles_GetConvertedFolder() { return std::getenv("TT_CONVERTED_PATH"); }
// NAME [OFFSET SIZE]...: writes what it reads; ends with 10 if the archive is refused, 11 if it is an ordinary file
int main(int argc, char** argv) {
    hostAsset* asset;
    const hostAssetResult result = hostAsset_Open(argv[1], &asset);
    if (result != HOST_ASSET_OPENED) return result == HOST_ASSET_REFUSED ? 10 : 11;
    std::fprintf(stderr, "size %lld\n", (long long)hostAsset_GetSize(asset));
    for (int i = 2; i + 1 < argc; i += 2) {
        std::vector<char> data(std::atoi(argv[i + 1]) + 1);
        const long long count = hostAsset_Read(asset, data.data(), std::atoi(argv[i + 1]), std::atoll(argv[i]));
        std::fprintf(stderr, "%lld\n", count);
        if (count > 0) std::fwrite(data.data(), 1, count, stdout);
    }
    hostAsset_Close(asset);
    return 0;
}
"""
GOOD, OTHER = "00000000000000aa", "00000000000000ab"


def main():
    chance = random.Random(5)
    source = (ROOT / "src/platform/apple/host_assets.cpp").read_text()
    for name, value in (("kFormat", FORMAT), ("kConverterVersion", VERSION)):
        number = int(re.search(rf"{name} = (\d+);", source).group(1))
        assert number == value, f"{name} is {number} in host_assets.cpp and {value} in the converter"
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        (folder / "resource_layouts.inc").write_text(f'{{"Ball", 0x{GOOD}ull}},\n{{"Table<int *>", 0x{GOOD}ull}},\n{{"phPolygon", 0x{GOOD}ull}},\n')
        (folder / "main.cpp").write_text(MAIN)
        subprocess.run(["xcrun", "clang++", "-std=c++17", "-Wall", "-Werror", "-fsanitize=address,undefined", f"-I{ROOT}/include", f"-I{ROOT}/src",
                        f"-I{folder}", ROOT / "src/platform/apple/host_assets.cpp", folder / "main.cpp", "-o", folder / "read"],
                       check=True)
        output = folder / "converted"

        def read(name, *places):
            return subprocess.run([folder / "read", name, *map(str, places)], capture_output=True,
                                  env={**os.environ, "TT_CONVERTED_PATH": str(output)})

        def expect(what, result, code, text=""):
            message = result.stderr.decode()
            assert result.returncode == code and text in message, f"{what}: ended with {result.returncode}, said {message!r}"
            assert code != 10 or message.count("tools.assets.convert") == 1, f"{what}: does not name the command: {message!r}"
            print(f"  {what}: right{' - ' + message.strip() if code == 10 else ''}")

        # An archive with a gap, equal pieces, a large piece and zeros at the end
        store = Store(output)
        equal, large = chance.randbytes(5000), chance.randbytes(200000)
        contents = [(0, b"RPF0" + chance.randbytes(96)), (128, equal), (5128, large), (205200, equal), (210200, b"x")]
        whole = bytearray(210300)
        pieces = []
        for at, data in contents:
            whole[at:at + len(data)] = data
            place, size = store.put(data)
            pieces.append((at, size, place))
        assert store.shared == len(equal) and pieces[1][2] == pieces[3][2]
        store.save()
        classes = {"Ball": GOOD, "Table<int *>": GOOD}

        def write(name, converter=VERSION, kinds=classes):
            store.map(name, converter, len(whole), pieces, kinds)

        write("assets/Good.rpf")
        r = read("assets\\GOOD.rpf", 0, len(whole))
        expect("a whole archive, name with another case", r, 0, f"size {len(whole)}")
        assert r.stdout == whole
        edges = [0, 99, 100, 127, 128, 5127, 5128, 205127, 205200, 210199, 210200, 210201, 210299]
        places = [(max(e + d, 0), n) for e in edges for d in (-1, 0, 1) for n in (1, 2, 300)]
        places += [(chance.randrange(len(whole)), chance.randrange(1, 90000)) for _ in range(200)]
        r = read("assets/good.rpf", *(n for p in places for n in p))
        expect(f"{len(places)} parts, over all borders", r, 0)
        assert r.stdout == b"".join(bytes(whole[at:at + n]) for at, n in places)
        expect("behind the end", read("assets/good.rpf", len(whole), 10), 0, "\n0\n")
        expect("before the start", read("assets/good.rpf", -5, 10), 0, "\n-1\n")

        expect("not an archive", read("assets/good.txt"), 11)
        expect("not converted", read("assets/none.rpf"), 10, "has not been converted")
        write("assets/old.rpf", kinds={"Ball": GOOD, "Table<int *>": OTHER})
        expect("the layout of a class has changed", read("assets/old.rpf"), 10, "layout of Table<int *> has changed")
        write("assets/gone.rpf", kinds={"Ball": GOOD, "Racket": GOOD})
        expect("a class that the program does not have", read("assets/gone.rpf"), 10, "layout of Racket")
        write("assets/renamed.rpf", kinds={"Ball": GOOD, "phPolygonLayout": GOOD})
        expect("a class that has another name now", read("assets/renamed.rpf"), 0)
        write("assets/version.rpf", converter=VERSION + 1)
        expect("another version of the converter", read("assets/version.rpf"), 10, "another version")
        path = output / "assets/good.rpf.map"
        data = path.read_bytes()
        for cut in (0, 10, 0x20, len(data) - 1):
            path.write_bytes(data[:cut])
            expect(f"a map cut off after {cut} bytes", read("assets/good.rpf"), 10)
        path.write_bytes(data[:0x18] + struct.pack("<I", 0xFFFFFFFF) + data[0x1C:])
        expect("a map with a wrong number of pieces", read("assets/good.rpf"), 10, "damaged")
        path.write_bytes(data)
        size = store.path.stat().st_size
        store.out.truncate(size - 1)
        expect("a store that is too short", read("assets/good.rpf"), 10, "does not fit to store.bin")

        # After an interruption the end that no manifest knows is cut off, and what was saved is still known
        store.out.write(b"half a piece")
        store.out.close()
        store = Store(output)
        assert store.path.stat().st_size == store.manifest["end"] and store.put(equal) == list(pieces[1][2:0:-1])
        print("  after an interruption: right")
    print("PASS")


if __name__ == "__main__":
    main()
