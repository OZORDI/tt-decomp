# Shaders on macOS and iOS

The effects of the game hold shaders for the graphics chip of the console. They are translated and compiled once, ahead of time, on the machine of each user who has the files of the game. No shader is compiled from source while the game runs.

The installer in the program does that at the first start, without Xcode ([INSTALLER.md](INSTALLER.md)): it has the same translator built in (`src/installer/shader_translator.cpp`), gives each text to Metal and saves the compiled result, one file for each shader, in `converted/shaders/macos-v3` or `ios-v3`. If the system cannot save a compiled shader, the text is kept and compiled at the start. The rest of this page is for developers. If there is a library from the steps below, the program takes it first.

Never publish the results. The folders `shaders/`, `build_xenos/` and `converted/` are ignored by git for that reason.

## What is needed

- The files of the game in `gamefiles/`
- Xcode with the Metal compiler and the SDKs for the wanted platforms
- CMake and Python 3
- The libraries of the translator, see below

## Steps

1. Put the libraries of the translator into `tools/XenosRecomp/thirdparty`, once.
2. Build the translator: `cmake -S tools/XenosRecomp -B build_xenos` and `cmake --build build_xenos`.
3. Make the libraries in the root of the project: `python3 -m tools.assets.shader_library`. With `macos` or `ios` as argument it makes only that one.

The result is `converted/shaders/shaders-macos.metallib` and `shaders-ios.metallib`. A compiled shader is used again only if its translated text is the same. The script stops if the translator is older than its sources.

## The tools

|Place|What it is|
|-|-|
|`tools/XenosRecomp`|the translator of the hedge-dev project (MIT license, see `LICENSE.md` there), with the changes for this game already in it|
|`tools/assets/shader_library.py`|takes the shaders out of the effects, translates them and makes the libraries|
|`tools/assets/soft_shadows.py`, `liberty_shadows.metal`|soft shadows for 22 of the shaders, see [GRAPHICS.md](GRAPHICS.md)|
|`tools/assets/shaders/xenos_recomp.patch`|the changes for this game alone, as a record. `patch -R -p1` in `tools/XenosRecomp` takes them out again. The copy this project started with had other changes to the original project before that; its exact revision was not recorded|
|`tools/assets/shaders/*.py`|the first scripts, which took single shaders apart to study them|

The translator needs these libraries, which are too large for this repository (about 230 MB):

|Folder in `thirdparty`|From|Version used here|
|-|-|-|
|`fmt`|https://github.com/fmtlib/fmt|11.0.2|
|`zstd`|https://github.com/facebook/zstd|1.5.7|
|`xxHash`|https://github.com/Cyan4973/xxHash|0.8.3|
|`smol-v`|https://github.com/aras-p/smol-v|not recorded|
|`dxc-bin`|https://github.com/renderbag/dxc-bin|not recorded|

## Version

Every library holds an empty function with the version in its name. The program looks for it and refuses a library with another version or without one, says which command makes a new one, and draws nothing of the game. After a change to the translator that changes its results, raise `VERSION` in `tools/assets/shader_library.py` and `kLibraryVersion` in `src/platform/apple/metal_pipelines.mm` together.

## What the patch changes

- The elements of a vertex: this game stores them with a usage, an index and a group. Group 4 means that the shader computes the index itself, as for the matrices of the bones; such elements are read through an address.
- Constants that the compiler of the console put into the shader itself are written into the translated text.
- Inputs with 10, 10, 10 and 2 bits as integers are multiplied back, because Metal can only read them divided by 511.
- The position is scaled as well as moved, for drawing without a viewport.
- The numbers of the bones are fractions. The vertices hold them as a colour, so the shader gets a byte divided by 255; 33 of the 37 shaders with bones multiply it by 255.002 themselves, and the other four have the wrong scale for a colour in the original as well. This change is in the source of the translator only, not in the patch file.

## How the program and the shaders meet

- The positions are marked `[[invariant]]`, which Metal only heeds with `-fpreserve-invariance`. Libraries made before that option still work, but hair has holes in them; `python3 -m tools.assets.shader_library` makes them again.
- A function is called `vs_` or `ps_` and the first 16 digits of the SHA-256 of the original shader as it is in the effect.
- Buffers 0 to 4 are lists of 2D textures, arrays, 3D textures, cube textures and samplers. The shaders read an index for each slot from the shared constants.
- Buffer 8 has three addresses: vertex constants, pixel constants, shared constants. `SharedConstants` in `metal_renderer.mm` has the layout.
- Vertex streams are the buffers from 16 on. Buffer 30 gives 0, 0, 0, 1 for inputs that a vertex format does not have, as on the console.
- Function constant 0 holds the alpha test.

The renderer's own shaders (copies between targets, clears, the picture in the window) are in `src/platform/apple/host_shaders.metal`, those of the effects in `scene_shaders.metal`, `interpolate_shaders.metal`, `smaa_shaders.metal` and `liberty_effects.metal`. The build compiles them and puts them into the program.

Apple's page on libraries made ahead of time: https://developer.apple.com/documentation/metal/shader-library-and-archive-creation
