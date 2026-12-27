# The installer

At its first start on macOS and iOS the program asks for your own copy of the Xbox 360 game and converts it. No Python, Xcode or Homebrew is needed for that. If the game is installed already, it starts at once.

You need one of these:

- a disc image (`.iso`) of the edition for the USA and Europe. The kinds with other data in front of the game's part work too.
- a folder with the files of the disc. `default.xex` must be in it, or up to two folders further down.

The program compares the SHA-256 of `default.xex` with that of the edition it was made from, and says so if it is another game, another edition, or if files are missing.

## What happens

|Files of the disc|Result|
|-|-|
|278 resource files (`.xeck`): players, arenas, tables, menus|converted for this processor|
|119 effects (`.fxc`) with 308 shaders|translated to Metal and compiled on the device. The effects stay in `assets.rpf`, because the game reads their parameters|
|69 movies (`.bik`)|HEVC with lossless sound|
|the other small files in the archives|unchanged, in the converted archives|
|the sound banks|copied; the game decodes them while it plays|
|`default.xex`|only checked|

Each file goes from the disc image through memory into its new form. Nothing in the format of the console is unpacked to the disk, so there are never two copies. The result has about 4.1 GB. On an M1 Pro it took two to three minutes, most of it for the shaders.

The installation can be paused or interrupted at any time and goes on where it was. In the end the program offers to delete the disc image; without your answer it stays.

## Folders

|System|Folder|
|-|-|
|macOS|`~/Library/Application Support/TableTennis`|
|iOS|the app Files, "On My iPhone", "Table Tennis": `Game`, `Mods`, `Saves`|

`installing.txt` is there while an installation is not finished, `installed.json` afterwards. To install again, delete `converted` and `game`; the saved games are in another folder.

A later version of the program can need the files converted again. Then it asks for the disc image, because the original files are not kept. New shaders do not need it.

## Mods

Put changed files into the folder `Mods`. They have the format of the disc, as for a console:

|What|Name|
|-|-|
|a whole archive|`table.rpf`, `characters.rpf`, `char_austria.rpf`, `X360Banks.rpf`, ...|
|a single file|`paddle_uk.xeck`, or any other name that the game has only once|
|a single file with a name that is there several times|in folders with the names of the disc: `portraits.rpf/characters/char_austria.xeck`|
|a movie|`attract_movie.bik`, or `attract_movie.mov` in HEVC|

At its next start the program converts what differs from the game, also new shaders, and lays it over the game. Take the files out and the original is back. A file can only take the place of one that the game has. A converted file must not be larger than the largest one of its kind, because the game has no more room for it. What cannot be used is in `problems.txt`.

## For developers

- `src/installer` is portable: disc image, archives, resource files, shader translation, the steps, mods. The disc image reader is after [xdvdfs](https://github.com/antangelo/xdvdfs) (MIT).
- `src/platform/apple` has what needs the system: `device_shaders.mm`, `movie_converter.mm`, and the screens `installer_*.mm`. The screens use none of the game's pictures, letters or sounds. Everything is drawn or made in code, with the fonts Squada One and Urbanist (Open Font License).
- `tools/assets` does the same in Python and is the reference. `export_tables.py` writes its rules and the layouts of the classes into the program, so they are only in one place.
- `tools/assets/ffmpeg/build.sh macos` (or `ios`) makes the small FFmpeg with the decoders for the movies and sounds.
- `ninja install_game` builds an installer without a window: `TT_DATA_PATH=FOLDER build/install_game DISC_IMAGE`.

|Variable|Meaning|
|-|-|
|`TT_DATA_PATH`|another folder in place of the one above|
|`TT_INSTALL_SOURCE`|the file that is taken without asking; for checks, with `TT_BUTTONS`|
