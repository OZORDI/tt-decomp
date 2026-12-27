# Converting the files of the game

The program on macOS and iOS does not read the files of the console. Everything is converted once, before the game runs, on the machine of a user who has the files of the game. The program does that itself at its first start ([docs/apple/INSTALLER.md](../../docs/apple/INSTALLER.md)); a player needs nothing from this folder. The scripts here do the same for developers, with checks, and are the reference for the code in `src/installer`: its rules and class layouts are written out of `rules.py` and `layout.py` when the program is built. What they write belongs into `converted/`, which git ignores. Never publish it: it is still the game.

## What is needed

- The files of the game in `gamefiles/`: the folders `assets` and `movies`
- Python 3.11 with numpy and pyelftools, and clang from Xcode
- `ffmpeg` and `ffprobe` for the movies, as separate programs; nothing of them goes into the game
- For the shaders: `docs/apple/SHADERS.md`

## How to run

| Command, in the folder of the project | Writes |
|-|-|
| `python3 -m tools.assets.install` | `~/Library/Application Support/TableTennis/`: everything below and the sound banks, ready to play |
| `python3 -m tools.assets.convert` | `converted/assets/`: models, levels, tables, Flash movies |
| `python3 -m tools.assets.movies` | `converted/movies/vN/`: the movies |
| `python3 -m tools.assets.shader_library` | `converted/shaders/`: one library for each of macOS and iOS |

Words behind `convert` and `movies` choose files by a part of their path. `--check` reads each result back and compares it with the original, `--list` only shows what there is. Files that have not changed are left alone. If one file fails, its name is printed, the others go on and the old result stays.

Each result holds the version of its converter, and the archives also hold a digest of the layout of every class in them. The program refuses other ones and says which command to run. After a change to a class that is in the files, build the program and convert again.

## What there is

| Kind | Files | Converted to | State |
|-|-|-|-|
| Resource files (`.xeck`) | 278 | the same objects as the host's compiler lays them out, textures without tiles | levels, tables, Flash movies, characters, portraits, props, ambients, crowds |
| Effects (`.fxc`) | 119 | Metal libraries; the lists of parameters stay as they are | done |
| Movies (`.bik`) | 69 | HEVC with lossless sound in QuickTime files | done |
| Sound banks (`.xwb`, `.xsb`, `.xgs`) | 199 | read as they are, by the game's own code, and decoded while they play | nothing to convert; the playing is in work |
| Loose textures (`.dds`) and the picture of saved games (`.png`) | 16 and 1 | read as they are: little-endian, in rows without tiles, BC1, BC3 or 32-bit colours, the levels of detail are in the file | nothing to convert; nothing that we know of reads `icons/hud.dds` |
| Models, skeletons, bounds, animations and text | about 1,500 | read as they are, by the game's own code | nothing to do |

A file that fails or whose kind is not known yet is left out of the archive and named at the end of the run. The game then says that it is missing: files that it loads at once end the program, files that it streams (characters, levels, portraits) are named once in the log.

A converted resource file may be a quarter larger than the original, because the game's buffers were made for the original and the host makes them so much larger. An archive may have up to 4 GB. Both limits are checked.

The conversion of a file also stops when it finds objects that no rule leads to, which happens if a rule in `rules.py` has too small a number for an array. The message names the class and the fields that lead to such objects.

## The files here

| File | What it does |
|-|-|
| `rpf.py` | reads the archives, also those inside others |
| `types.cpp`, `layout.py` | the classes in the files, and their layouts on the console and on the host out of the debug information of two compilers |
| `rules.py` | what each pointer leads to, how long the arrays are, and which class an object has; each entry with the address in the original |
| `resource.py` | walks through a resource file from its first object |
| `image.py` | writes the same objects for the host |
| `texture.py` | takes textures out of their tiles |
| `store.py` | the converted archives: pieces that are equal are stored once |
| `check.py`, `check_damage.py` | compare a result with the original through the game's own headers; the second one proves that the first finds damage |
| `check_tiles.py` | compares the order of the tiles with the original's own function |
| `shader_library.py`, `shaders/` | the shaders |
| `movies.py` | the movies |
| `export_tables.py` | writes the rules and the layouts as C++ tables for the installer in the program |
| `install_game.mm` | the installer without its window, to check it |
| `ffmpeg/build.sh` | builds the small FFmpeg with the decoders for the movies and sounds |

## Lossy steps

Only the picture of the movies: HEVC at quality 85. `movies --check` prints the difference for each file. Everything else keeps its values.

## What the checks cannot prove

- That the headers describe the console's classes rightly. A wrong member of a plain kind would be converted wrongly in the same way on both sides. The `static_assert`s of the headers and the tests of the game's code stand for that.
- That a rule in `rules.py` has the right length for an array if it is too short: the rest shows up only as bytes that nothing leads to, which `python3 -m tools.assets.resource` lists.
- That something is drawn rightly. That needs eyes.
- That the names in the motion clips are never needed: they are `std::string`s, which are empty on the host.
- That a pointer which is null on purpose is never needed. `--check` lists all of them as LEFT OUT.
