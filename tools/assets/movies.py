"""movies.py: converts the game's Bink movies into QuickTime movies that Apple's frameworks decode.

    python3 -m tools.assets.movies              all movies of gamefiles/movies
    python3 -m tools.assets.movies TEXT...      only movies with one of the texts in their name
    ... --check                                 also compares every frame with the original and prints the difference
    ... --list                                  what there is: size, frames, sound tracks; nothing is written
    ... --game FOLDER --output FOLDER           default: gamefiles and converted/movies

It writes converted/movies/vN/NAME.mov, N being VERSION. The picture becomes HEVC in high quality, made by VideoToolbox, with the
size, the frame rate and the number of frames of the original; this is the only lossy step. The sound stays exact: Apple
Lossless, 16 bits, every track by itself, because the game sends the tracks to the speakers. The planes stay as they are, YCbCr
4:2:0 with 16 to 235: the game's own shader turns them into colors.

ffmpeg and ffprobe do the work as separate programs; nothing of them is in the game. A movie is done again only if it or VERSION
has changed. Half an output is never left behind, and an error names the movie.
"""

import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from .layout import ROOT

VERSION = 1             # the game looks into the folder with this number: kMovieVersion in src/platform/apple/host_assets.cpp
QUALITY = 85            # of VideoToolbox, 1 to 100
PIXELS = "yuv420p"      # there is no movie with an alpha plane


def run(*command):
    result = subprocess.run([str(c) for c in command], capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError((result.stderr or result.stdout).strip()[-600:] or f"{command[0]} failed")
    return result.stdout + result.stderr


def streams(path, count):
    """The picture and the sound tracks. With count=True every frame is decoded and counted."""
    text = run("ffprobe", "-v", "error", *(["-count_frames"] if count else []), "-of", "json", "-show_entries",
               "stream=codec_type,width,height,pix_fmt,r_frame_rate,nb_read_frames,channels,sample_rate", path)
    found = json.loads(text)["streams"]
    pictures = [s for s in found if s["codec_type"] == "video"]
    if len(pictures) != 1:
        raise RuntimeError(f"{len(pictures)} pictures")
    return pictures[0], [s for s in found if s["codec_type"] == "audio"]


def header(path):
    """Of a Bink file: the number of frames, the size, and the frame rate as two numbers."""
    data = path.open("rb").read(0x24)
    if data[:3] != b"BIK":
        raise RuntimeError("it is not a Bink movie")
    words = [int.from_bytes(data[i:i + 4], "little") for i in range(0, 0x24, 4)]
    return words[2], words[5], words[6], words[7], words[8]


def convert(source, target, check):
    frames, width, height, rate, scale = header(source)
    picture, sounds = streams(source, False)
    if picture["pix_fmt"] != PIXELS:
        raise RuntimeError(f"the planes are {picture['pix_fmt']}, this converter knows only {PIXELS}")
    whole = round(rate / scale)     # the game reads a whole number
    if abs(frames * scale / rate - frames / whole) > 0.001:
        raise RuntimeError(f"{rate}/{scale} frames each second: with {whole} the length would change")
    with tempfile.TemporaryDirectory(dir=target.parent) as folder:
        new = Path(folder) / target.name
        run("ffmpeg", "-nostdin", "-v", "error", *(["-r", whole] if rate % scale else []), "-i", source,
            "-map", "0:v", "-map", "0:a?", "-fps_mode", "passthrough",
            "-c:v", "hevc_videotoolbox", "-q:v", QUALITY, "-pix_fmt", PIXELS, "-color_range", "tv", "-tag:v", "hvc1",
            "-video_track_timescale", whole * 100, "-c:a", "alac", "-sample_fmt", "s16p", "-map_metadata", "-1", new)
        made, made_sounds = streams(new, True)
        expected = (width, height, f"{whole}/1", str(frames), [(s["channels"], s["sample_rate"]) for s in sounds])
        got = (made["width"], made["height"], made["r_frame_rate"], made["nb_read_frames"],
               [(s["channels"], s["sample_rate"]) for s in made_sounds])
        if got != expected:
            raise RuntimeError(f"size, rate, frames and sound are {got} and not {expected}")
        note = ""
        if check:
            text = run("ffmpeg", "-nostdin", "-hide_banner", "-i", new, "-i", source, "-lavfi", "[0:v:0][1:v:0]psnr", "-f", "null", "-")
            note = "  " + re.search(r"average:\S+ min:\S+", text).group(0) + " dB"
        new.replace(target)
    return f"{width}x{height}, {whole} each second, {frames} frames, {len(sounds)} sound tracks{note}"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("texts", nargs="*")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--game", type=Path, default=ROOT / "gamefiles")
    parser.add_argument("--output", type=Path, default=ROOT / "converted/movies")
    options = parser.parse_args()

    folder = options.output / f"v{VERSION}"
    sources = sorted(p for p in (options.game / "movies").iterdir()
                     if p.suffix.lower() == ".bik" and (not options.texts or any(t.lower() in p.name.lower() for t in options.texts)))
    if options.list:
        for source in sources:
            frames, width, height, rate, scale = header(source)
            print(f"{source.name}: {width}x{height}, {rate / scale:g} each second, {frames} frames, {len(streams(source, False)[1])} sound tracks")
        return
    folder.mkdir(parents=True, exist_ok=True)
    failed, before, after = 0, 0, 0
    for source in sources:
        target = folder / f"{source.stem.lower()}.mov"
        try:
            if not target.exists() or target.stat().st_mtime < source.stat().st_mtime or options.check:
                print(f"{source.name}: {convert(source, target, options.check)}", flush=True)
        except (RuntimeError, OSError) as error:
            failed += 1
            print(f"{source.name}: NOT converted: {error}", flush=True)
            continue
        before += source.stat().st_size
        after += target.stat().st_size
    print(f"{len(sources) - failed} movies, {failed} failed; {before / 1e6:.0f} MB before, {after / 1e6:.0f} MB after")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
