# Rockstar Table Tennis Decompilation

**Rockstar Presents Table Tennis** (Xbox 360, 2006) as readable C++ that does what the original does. It runs natively on macOS with a Metal renderer, and on Linux with an OpenGL renderer.

The game uses RAGE, the engine that Rockstar later used for GTA IV. The work is done with Claude and an MCP server that gives it access to the original code.

[Status](#status) · [Play](#build-and-play): [macOS](#macos), [Linux](#linux) · [Files](#where-the-files-go) · [Controls](#controls) · [How it works](#how-the-work-is-done) · [Repository](#what-is-in-this-repository) · [Contributing](#contributing) · [Legal](#legal)

## Status

As of 26 December 2026:

|Functions of the game and the engine|Count|Share|
|-|-|-|
|Proven to do what the original does|about 10,116|85%|
|Still to be proven|about 1,770|15%|
|**Total**|**11,884**|**100%**|

- **The count is not final.** The last complete count was 9,868; the functions proven since then are still to be counted again.
- **Nearly every function has code.** What is left is mostly proof: some functions still differ from the original, others need a better test.
- **The tester has a known gap** and can miss some differences, also in functions that count as proven. How many is not known yet.

<details>
<summary><b>How functions are tested and counted</b></summary>

The image holds 16,653 functions. The other 4,769 are Microsoft and RAD libraries, which are not decompiled ([list](docs/LIBRARY_CODE.md)).

The tester runs the function and the original on the same inputs and compares results, memory and calls. A function counts if

- at least 30 inputs were compared,
- it had an effect in at least 10 of them (not asked of functions that only return a constant),
- at least 90% of its code ran,

or if there is other evidence that it is the same, such as a constant read from the image. Code that was only read does not count. Inputs that the original can never get are left out. A value that differs for an understood reason is left out of the comparison and noted.

The last complete count, 25 December 2026:

|Game and engine functions|Count|Share of the functions|Share of the code size|
|-|-|-|-|
|Proven to do what the original does|9,868|83.0%|68.3%|
|Tested, but not thoroughly enough|1,109|9.3%|20.5%|
|Differ from the original in at least one test case, with no newer test or explanation|407|3.4%|8.3%|
|No valid proof yet|470|4.0%|2.6%|
|Standard library templates: only the original was checked, ours are those of the compiler|30|0.3%|0.2%|

What the number does not show:

- **A gap in the tester.** If the original uses a random number of the test as an address, the case is left out when the two sides differ, but was counted when they agree. A difference can stay hidden that way. A new version of the tester closes the gap; it is not in use yet, and the functions counted so far have not been checked with it.
- **Changes after a test.** At the last complete count, at least 1,499 proven functions had been changed after their test, mostly by new names or small corrections, and 231 had a test that could have missed a difference in the last digits of a number (124 are in both groups).
- **Few inputs.** For 452 proven functions only 10 to 29 inputs were left.
- **Known deviations.** 24 proven functions had one that is explained.

</details>

### The game on macOS

|Works|Not finished|
|-|-|
|Menus, movies, characters, music and sound|Online matches|
|Whole matches, and a tournament that goes on after a restart|Some arenas have not been tried with the current version|
|Controller, keyboard, and touch on a screen that has it (not tried on a real one)|With all graphics effects at full resolution it is slow|
|Any frame rate, without the 60 fps limit of the console|iPhone and iPad: shares the code, not tried on a device|

### The game on Linux

|Works|Not finished|
|-|-|
|Menus, movies, characters, music and sound, whole matches|The effects and the page "Graphics Settings" of the Mac|
|Controllers; nearly 60 pictures per second in matches|No keyboard and no installer: the files are converted by a command|
|Saved games||

Linux was tried on x86-64 with Ubuntu 24.04 and a graphics chip of AMD. ARM is not supported yet.

## Build and Play

You need your own copy of the Xbox 360 disc, as a disc image or as a folder with its files. No file of the game is in this repository.

### macOS

Tested with Apple Silicon only. To build it you need Xcode and these packages:

```bash
brew install cmake ninja
python3 -m pip install pyelftools
```

```bash
git clone https://github.com/OZORDI/tt-decomp.git
cd tt-decomp
sh tools/assets/ffmpeg/build.sh macos
cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE=Release
ninja -C build
```

`tools/assets/ffmpeg/build.sh` downloads FFmpeg and builds the few decoders that the game needs. Without it CMake takes the FFmpeg of Homebrew if it is there; with neither, most sounds are silent and the movies cannot be converted.

The program is then `build/bin/RockstarTableTennis`. At its first start it asks for your own copy of the game, a disc image or a folder with its files, converts it and starts. That takes a few minutes, once ([the installer, and mods](docs/apple/INSTALLER.md)). Start it from another folder than that of the project; there it uses the files in `gamefiles/` and `converted/`, which are for developers ([how](tools/assets/README.md)).

Everything is then in `~/Library/Application Support/TableTennis/`, with the saved games. The options of the game have a page "Graphics Settings" ([what they do](docs/apple/GRAPHICS.md)).

### Linux

It needs a graphics driver with OpenGL 4.5, Clang and libc++. On Ubuntu 24.04:

```bash
sudo apt install clang-18 lld-18 llvm-18 libc++-18-dev libc++abi-18-dev cmake ninja-build pkg-config xxd \
    python3-pyelftools zlib1g-dev libsdl2-dev libgl-dev libglew-dev libx11-dev libcurl4-openssl-dev \
    libavformat-dev libavcodec-dev libavutil-dev
```

1. Build the game and the converter:

   ```bash
   git clone https://github.com/OZORDI/tt-decomp.git
   cd tt-decomp
   export TT_LLVM=/usr/lib/llvm-18
   cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18
   ninja -C build RockstarTableTennis convert_archives
   ```
2. Copy the files of the disc into `gamefiles/`, so that `gamefiles/default.xex` and `gamefiles/assets/assets.rpf` are there.
3. Convert the archives, once:

   ```bash
   build/convert_archives gamefiles converted/assets
   ```
4. Start it from the folder of the project, with a controller connected:

   ```bash
   build/bin/RockstarTableTennis
   ```

Shaders and movies need no conversion here. To keep the files elsewhere, set `TT_GAME_PATH` to the folder that has `assets`, `TT_CONVERTED_PATH` to the one that has `store.bin`, and `TT_CACHE_PATH` to the one for saved games.

### Where the files go

||macOS|Linux, from the folder of the project|
|-|-|-|
|Files of the disc|any place; the installer asks|`gamefiles/`|
|Check that this is there||`gamefiles/assets/assets.rpf`|
|Converted archives|`~/Library/Application Support/TableTennis/converted/`|`converted/assets/store.bin`|
|Saved games|`~/Library/Application Support/TableTennis/saves/`|`cache/saved/`|
|Messages|`~/Library/Application Support/TableTennis/logs/`|the terminal|

The files of the disc look like this, and keep their names:

```
default.xex
assets/
    assets.rpf
    audio/
    resource/
movies/
    attract_movie.bik, logos_movie.bik, mainmenu_movie_0.bik ...
```

They take 3.3 GB and the converted archives 2.6 GB. Never publish either of them: both are the game.

## Controls

A connected controller works as on the console. On macOS the keyboard stands in for one:

|Key|Controller|In the menus|In a match|
|-|-|-|-|
|W A S D|left stick|move|walk, and aim the shot|
|Arrow keys|directional pad|move||
|Space or K|A|accept|topspin|
|I|Y||backspin|
|J|X||sidespin left|
|L|B|back|sidespin right|
|T F G H|right stick||spin in that direction, instead of the four buttons|
|Q|LB||soft shot, held together with a spin|
|E|RB||focus shot, held together with a spin|
|1 or 3|LT or RT||full focus, when the meter is full|
|Return|START|start on the title screen|pause|
|Tab|BACK|back|change the camera|

- The mouse works in the menus: point at a line and click, turn the wheel for the next line, and go back with the right button. In a match it does nothing.
- Pressing the left stick, which the game also uses for the serve, has no key yet.
- The keys follow the controller layout that is chosen in the options; the table shows the first one.
- Options, Game Options, "Motion Controls" (macOS and iOS): flick a controller with motion sensors up for topspin, down for backspin, left and right for sidespin, as with the right stick. See [docs/apple/MOTION_CONTROLS.md](docs/apple/MOTION_CONTROLS.md).

### Touch

In the menus, tap what you want, or swipe through a list. In a match the controls are on the screen as long as neither a controller nor a keyboard is connected; the keyboard of a MacBook counts.

|Where|What it does|
|-|-|
|Left half|A stick appears under the thumb: walk, and aim the shot|
|Square on the right|Swipe up for topspin, down for backspin, left and right for sidespin. Stay on it for more spin. To serve, swipe, hold and let go|
|FOCUS|Hold it with another finger of the left hand: each swipe is a focus shot|
|FULL FOCUS|Full focus, when the meter is full|
|The score|Tap it for a pause|

## How the Work Is Done

1. **Read the original.** The PowerPC disassembly is the only authority.
2. **Find out what it is for,** from its callers, strings, RTTI and virtual tables.
3. **Write it as C++,** not as a translation of the instructions.
4. **Test it.** The function and the original run on the same inputs, and the results are compared.
5. **Keep the address.** Every function names its address and size in the original, so anyone can check it.

Names come from the binary where possible. Where it has none, the name is chosen to fit what the code does.

## What Is in This Repository

|Folder or file|Purpose|
|-|-|
|`src/game/`|Table Tennis itself: players, ball, matches, cameras, drills, network|
|`src/rage/`|The RAGE engine: memory, animation, audio, network, models|
|`src/physics/`|Collision, rigid bodies, breakable objects, cloth|
|`src/graphics/`, `src/scene/`|Rendering, effects and the scene graph|
|`src/ui/`|Front end, HUD and movies|
|`src/anim/`|Animation of the players|
|`src/crt/`, `src/xdk/`|The few library functions that the game needs: C runtime, sound|
|`src/platform/`|The host in place of the console: Direct3D, sound, movies, windows, input|
|`src/xam/`|Host versions of Xbox system functions|
|`include/`|Shared headers|
|`src/installer/`|Reads the disc and converts it at the first start ([how](docs/apple/INSTALLER.md))|
|`tools/assets/`|The same as scripts, for developers, and the rules for both ([how](tools/assets/README.md))|
|`tools/XenosRecomp/`|Translates the shaders of the console to Metal ([how](docs/apple/SHADERS.md)); for OpenGL `src/platform/opengl` goes on from there|
|`tools/host/`|Placeholder files for a start without the game's files, and a test of the rounding|
|`gamefiles/`|Empty; your own copy of the game's files goes here|
|`docs/`|[Platforms](docs/PLATFORMS.md), [linking](docs/LINKING.md), [library code](docs/LIBRARY_CODE.md), [graphics](docs/apple/GRAPHICS.md), [shaders](docs/apple/SHADERS.md)|
|`CMakeLists.txt`|The build|
|`LICENSES/`|The licence of the parts that are not CC0|

## Contributing

You need **your own copy** of the game to compare code with the original. Nothing taken out of it belongs here: no disassembly, recompiled code, dumps, shaders or assets.

A good contribution has clear names, real types, the address of each function and a test against the original. The rules are in [CODING_STYLE.md](CODING_STYLE.md).

Related: [re3](https://github.com/GTAmodding/re3), [reVC](https://github.com/GTAmodding/re-VC), [objdiff](https://github.com/encounter/objdiff), [decomp.me](https://decomp.me), and for PowerPC questions the [GC/Wii Decompilation](https://discord.gg/hKx3FJJgrV) Discord.

## Legal

This project is for educational and preservation purposes. You must own a legal copy of Rockstar Presents Table Tennis to use this software. No game assets are included in this repository.

The code is under CC0, except `src/platform/apple/liberty_effects.metal` and `tools/assets/liberty_shadows.metal`, which come from LibertyRecomp and are under the [GPL version 3](LICENSES/GPL-3.0.txt). `src/platform/apple/smaa_shaders.metal` and `smaa_tables.hpp` come from SMAA and have its terms at their beginning. The reader of disc images is after xdvdfs ([MIT](LICENSES/xdvdfs-MIT.txt)). The fonts of the installer are [Squada One](LICENSES/SquadaOne-OFL.txt) and [Urbanist](LICENSES/Urbanist-OFL.txt), under the Open Font License. A program built with `tools/assets/ffmpeg/build.sh` contains parts of FFmpeg under the [LGPL version 2.1](LICENSES/FFmpeg-LGPL-2.1.txt). A program that contains the files from LibertyRecomp can only be passed on under the terms of the GPL.
