# Rockstar Table Tennis Decompilation

A decompilation of **Rockstar Presents Table Tennis** (Xbox 360, 2006) into readable C++, done with Claude and an MCP server that gives it access to the original code.

The goal is source code that does exactly what the original does and reads as if its developers had written it. The game runs on RAGE, the engine Rockstar later used for GTA IV.

## Status

As of 25 December 2026. The image holds 16,653 functions. 11,884 of them belong to the game and the engine; the rest are Microsoft and RAD libraries, which are not decompiled ([list](docs/LIBRARY_CODE.md)).

|Game and engine functions|Count|
|-|-|
|With code of their own|9,464|
|Covered by other code: made by the compiler, by a template or identical to another|2,410|
|Code exists, evidence being repeated|10|

How well that is proven, counted again under a stricter rule on 25 December 2026:

|Game and engine functions|Count|Share of the functions|Share of the code size|
|-|-|-|-|
|Proven to do what the original does|9,766|82.2%|66.9%|
|Tested, but not thoroughly enough|1,149|9.7%|21.3%|
|Differ from the original in at least one test case, with no newer test or explanation|422|3.6%|8.7%|
|No valid proof yet|517|4.4%|2.9%|
|Standard library templates: only the original was checked, ours are those of the compiler|30|0.3%|0.2%|

A function counts as proven only if the present tester compared it with at least 30 inputs, the function had an effect in at least 10 of them (not asked of functions that only return a constant) and at least 90% of its code ran, or if there is other evidence that it is the same, such as a constant read from the image. Inputs that the original can never get are left out; for 458 of the proven functions that leaves 10 to 29 inputs, and these are being tested again. 24 of the proven functions have a known, explained deviation: a value that differs for an understood reason is left out of the comparison, and everything else agrees. Two groups of the proven functions are being tested again as well: at least 1,513 whose code was changed after their test, mostly by new names or small corrections, and 233 whose older test could have missed a difference in the last digits of a number (127 are in both groups). Earlier versions of this page gave higher numbers, because they also counted old tests that did not record how they were made.

**What works**

- The whole program compiles and links on macOS (Apple Silicon) without undefined names.
- It runs through its start-up: managers, physics, all 14 game states and the front end, and keeps running frame after frame.
- With converted game files, the title, the main menu with its movie, the choice of the characters and a match are drawn, with music and sound effects. In a test, one game of a match ran for almost ten minutes without a crash.

**What does not work yet**

- **It is not finished.** The ball is not drawn in a match yet, the end of a match has not been reached in a test, and not all characters and arenas have been tried. The reverb of the original is missing, and online matches do not work ([details](docs/LINKING.md)).
- **Having code does not mean it is proven right.** Functions are compared with the original by running both on the same inputs. For 2,088 functions a valid proof is missing. Some still differ, for some the tester itself is at fault, and for others the test reaches too little of the code or has to be run again. The large functions are the ones most often missing.
- The original game files are in Xbox 360 format. They are converted ahead of time by separate scripts ([tools](tools/README.md)). The files themselves are not part of this repository.
- Some code still shows where it came from: raw offsets, `unk` names and calls by slot number. It is being cleaned up step by step.

## Building

Tested on macOS with Apple Silicon only. You need the Xcode command line tools and these packages:

```bash
brew install cmake ninja sdl2 glew
```

```bash
git clone https://github.com/OZORDI/tt-decomp.git
cd tt-decomp
cmake -G Ninja -S . -B build -DSDL2_DIR="$(brew --prefix)/lib/cmake/SDL2"
ninja -C build
```

The program is then `build/bin/RockstarTableTennis`. If the linker reports undefined `_SDL_` names, CMake has found an Intel version of SDL2: delete `build` and check `SDL2_DIR`.

## Controls

The game is made for a controller. On macOS a controller that is connected works as on the console, and the keyboard stands in for one:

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

- **The mouse is not used.** The controller layouts of the original have nothing for it, and the Mac version does not add anything yet.
- Shoulder buttons and triggers are those of the game's first controller layout. Its options offer five others, which exchange them; the keys follow.
- Pressing the left stick, which the game also uses for the serve, has no key yet.
- The keys work in the menus. Their column for a match is read from the game's code; matches have only been played by a test script so far, not with these keys.

On iPhone and iPad a controller is drawn on the screen as long as no real one is connected.

On macOS and iOS the options have a page "Graphics Settings", see [GRAPHICS.md](docs/apple/GRAPHICS.md).

## How the Work Is Done

1. **Read the original.** The PowerPC disassembly is the only authority. Pseudocode and recompiled code only help to read it.
2. **Find out what it is for,** from its callers, strings, RTTI and virtual tables, before writing anything.
3. **Write it as C++,** not as a translation of the instructions.
4. **Test it.** The function and the original run on the same inputs, and results, memory and calls are compared. Code that was only read is not called proven.
5. **Keep the address.** Every function names its address and size in the original, so anyone can check it.

Names come from the binary where possible (RTTI, strings, debug texts). Where it has none, the name is chosen to fit what the code does.

## Contributing

To compare code with the original you need **your own copy** of the game. Nothing that was taken out of it belongs in this repository: no disassembly, no recompiled code, no dumps, no shaders and no assets.

**A good contribution** has clear names and real types, no raw offsets or register names, no virtual calls by slot number, the address of each function, and a test against the original. The rules are in [CODING_STYLE.md](CODING_STYLE.md).

## What Is in This Repository

Source files, the tools that convert the shaders and assets of the game, and the build.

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
|`tools/assets/`|Converts your own copy of the game's files, once, before the game runs ([how](tools/assets/README.md))|
|`tools/XenosRecomp/`|Translates the shaders of the console to Metal ([how](docs/apple/SHADERS.md))|
|`tools/host/`|Placeholder files for a start without the game's files, and a test of the rounding|
|`gamefiles/`|Empty; your own copy of the game's files goes here|
|`docs/`|[Platforms](docs/PLATFORMS.md), [linking](docs/LINKING.md), [library code](docs/LIBRARY_CODE.md), [graphics](docs/apple/GRAPHICS.md), [shaders](docs/apple/SHADERS.md)|
|`CMakeLists.txt`|The build|
|`LICENSES/`|The licence of the parts that are not CC0|

## Community

- **Similar projects**: [re3](https://github.com/GTAmodding/re3), [reVC](https://github.com/GTAmodding/re-VC)
- **Discord**: [GC/Wii Decompilation](https://discord.gg/hKx3FJJgrV) (PowerPC architecture discussion)
- **Tools**: [objdiff](https://github.com/encounter/objdiff), [decomp.me](https://decomp.me)

## Legal

This project is for educational and preservation purposes. You must own a legal copy of Rockstar Presents Table Tennis to use this software. No game assets are included in this repository.

The code is under CC0, except `src/platform/apple/liberty_effects.metal` and `tools/assets/liberty_shadows.metal`, which come from LibertyRecomp and are under the [GPL version 3](LICENSES/GPL-3.0.txt). A program that contains them can only be passed on under the terms of the GPL.
