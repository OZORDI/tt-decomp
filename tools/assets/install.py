"""install.py: makes the folder in which the Mac version has everything, like the console's hard disk. For developers: the
program has its own installer, see docs/apple/INSTALLER.md.

    python3 -m tools.assets.install                     converts whatever is new and copies the rest
    ... --game FOLDER --output FOLDER                   default: gamefiles and ~/Library/Application Support/TableTennis

game       files of the disc that stay as they are: the sound banks, which the game decodes while they play
converted  the archives, movies and shaders in the formats of Apple's systems
saves      profiles, settings and saved games; never touched here
cache      what the game writes to its cache partition

The files of the disc are only read. The shaders need more tools than the rest, see docs/apple/SHADERS.md; with --no-shaders the
library that is there stays.
"""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

from .convert import SOUNDS
from .layout import ROOT

HOME = Path.home() / "Library/Application Support/TableTennis"


def copy(source, target):
    """Copies a file unless it is there already. On APFS the copy takes no space of its own."""
    if target.exists() and target.stat().st_size == source.stat().st_size and target.stat().st_mtime >= source.stat().st_mtime:
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    unfinished = target.with_name(target.name + ".part")
    if subprocess.run(["cp", "-cL", source, unfinished], capture_output=True).returncode:
        shutil.copyfile(source, unfinished)
    unfinished.replace(target)
    print(target)


def main():
    parser = argparse.ArgumentParser(usage=__doc__)
    parser.add_argument("--game", type=Path, default=ROOT / "gamefiles")
    parser.add_argument("--output", type=Path, default=HOME)
    parser.add_argument("--no-shaders", action="store_true")
    parser.add_argument("--jobs", type=int, default=2, help="files converted at once; each needs up to 3 GB of memory")
    options = parser.parse_args()
    assets = options.game / "assets"
    # The game looks for assets.rpf to see whether its archives are there, and opens the archives of the sound itself.
    wanted = [assets / "assets.rpf", *(p for p in assets.rglob("*.rpf") if p.relative_to(assets).parts[0].lower() == SOUNDS)]
    if not wanted[0].exists():
        raise SystemExit(f"there are no files of the game in {options.game}")
    for source in wanted:
        copy(source, options.output / "game" / source.relative_to(options.game))
    for name in "saves", "cache":
        (options.output / name).mkdir(parents=True, exist_ok=True)

    converted = options.output / "converted"
    steps = [("convert", converted / "assets", "--jobs", str(options.jobs)), ("movies", converted / "movies")]
    if not options.no_shaders:
        steps.append(("shader_library", converted / "shaders", "macos"))
    failed = [name for name, output, *more in steps
              if subprocess.run([sys.executable, "-m", f"tools.assets.{name}", *more, "--game", options.game.absolute(),
                                 "--output", output.absolute()], cwd=ROOT).returncode]
    raise SystemExit(f"not complete: {', '.join(failed)}; see the messages above" if failed else 0)


if __name__ == "__main__":
    main()
