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
|Proven to do what the original does|9,126|76.8%|61.7%|
|Tested, but not thoroughly enough|1,416|11.9%|24.1%|
|Differ from the original in at least one test case, with no newer test or explanation|553|4.7%|10.0%|
|No valid proof yet|759|6.4%|3.9%|
|Standard library templates: only the original was checked, ours are those of the compiler|30|0.3%|0.2%|

A function counts as proven only if the present tester compared it with at least 30 inputs, the function had an effect in at least 10 of them (not asked of functions that only return a constant) and at least 90% of its code ran, or if there is other evidence that it is the same, such as a constant read from the image. Inputs that the original can never get are left out; for up to 669 of the proven functions that leaves 10 to 29 inputs, and these are being tested again. 20 of the proven functions have a known, explained deviation: a value that differs for an understood reason is left out of the comparison, and everything else agrees. Earlier versions of this page gave higher numbers, because they also counted old tests that did not record how they were made.

**What works**

- The whole program compiles and links on macOS (Apple Silicon) without undefined names.
- It runs through its start-up: managers, physics, all 14 game states and the front end, and keeps running frame after frame.

**What does not work yet**

- **It is not playable.** On macOS the title, the main menu with its movie and some of the pages behind it are drawn, if the files of the game have been converted ([tools](tools/README.md)). The menus have music and sound effects, still without the reverb and filters of the original. A match cannot start because the characters are not loaded ([details](docs/LINKING.md)).
- **Having code does not mean it is proven right.** Functions are compared with the original by running both on the same inputs. For 2,728 functions a valid proof is missing. Some still differ, for some the tester itself is at fault, and for others the test reaches too little of the code or has to be run again. The large functions are the ones most often missing.
- The original game files are in Xbox 360 format. They are converted ahead of time by separate scripts, which do not cover everything yet. The files themselves are not part of this repository.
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
- The keys work in the menus. A match cannot be started yet, so its column is read from the game's code and not tried out.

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

You need Node.js, an MCP client such as Claude Desktop or Claude Code, and **your own copy** of the game. The extracted image belongs in `orig/434C4803/basefile_extracted`; `orig/` is ignored by git.

1. Install the server:

```bash
cd tools/mcp-decomp
npm install
```

2. Add it to your client. For Claude Desktop on macOS the file is `~/Library/Application Support/Claude/claude_desktop_config.json`:

```json
{
  "mcpServers": {
    "tt-decomp": {
      "command": "node",
      "args": ["/absolute/path/to/tt-decomp/tools/mcp-decomp/server.js"]
    }
  }
}
```

3. Restart the client and ask, for example: "Decompile `pongPlayer_Update`".

The most useful of its 15 tools:

|Tool|Purpose|
|-|-|
|`get_function_info`|Address, size, class and source file of a function|
|`get_class_context`|Virtual table, fields and methods of a class|
|`get_function_recomp`|Recompiled code of a function|
|`get_function_pseudocode`|Pseudocode of a function|
|`find_callers`, `find_callees`|Who calls it, and what it calls|
|`search_symbols`|Search the symbols by name|
|`get_existing_source`|Code that is already decompiled|
|`suggest_unimplemented_func`|A function that still needs code|
|`write_source_file`|Write the finished C++|

The prompts for [decompiling](tools/mcp-decomp/SYSTEM_PROMPT.md), [naming](tools/mcp-decomp/SYSTEM_PROMPT_NAMING.md) and [code quality](tools/mcp-decomp/SYSTEM_PROMPT_QUALITY.md) are in `tools/mcp-decomp/`.

**A good contribution** has clear names and real types, no raw offsets or register names, no virtual calls by slot number, the address of each function, and a test against the original. The rules are in [CODING_STYLE.md](CODING_STYLE.md).

## Project Structure

```
tt-decomp/
├── src/
│   ├── game/          # Table Tennis itself: players, ball, matches, cameras, drills, network
│   ├── rage/          # The RAGE engine: memory, animation, audio, network, models
│   ├── physics/       # Collision, rigid bodies, breakable objects, cloth
│   ├── graphics/      # Rendering and effects
│   ├── ui/            # Front end, HUD and movies
│   ├── anim/          # Animation of the players
│   ├── platform/      # Host versions of Direct3D, sound and movies
│   └── xam/           # Host versions of Xbox system functions
├── include/           # Shared headers
├── config/434C4803/   # Symbols, virtual tables and class data of the original
├── docs/              # Linking, library code and research notes
├── tools/mcp-decomp/  # The MCP server and the prompts
└── CMakeLists.txt
```

Many files in `docs/` are notes from earlier stages and no longer match the code. The current ones are [LINKING.md](docs/LINKING.md) and [LIBRARY_CODE.md](docs/LIBRARY_CODE.md).

## Community

- **Similar projects**: [re3](https://github.com/GTAmodding/re3), [reVC](https://github.com/GTAmodding/re-VC)
- **Discord**: [GC/Wii Decompilation](https://discord.gg/hKx3FJJgrV) (PowerPC architecture discussion)
- **Tools**: [objdiff](https://github.com/encounter/objdiff), [decomp.me](https://decomp.me)

## Legal

This project is for educational and preservation purposes. You must own a legal copy of Rockstar Presents Table Tennis to use this software. No game assets are included in this repository.

The code is under CC0, except `src/platform/apple/liberty_effects.metal` and `tools/assets/liberty_shadows.metal`, which come from LibertyRecomp and are under the [GPL version 3](LICENSES/GPL-3.0.txt). A program that contains them can only be passed on under the terms of the GPL.
