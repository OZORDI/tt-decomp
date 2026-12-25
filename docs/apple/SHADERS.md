# Shaders on macOS and iOS

The effects of the game hold shaders for the graphics chip of the console. They are translated and compiled once, ahead of time, on the machine of each user who has the files of the game. No shader is compiled from source while the game runs.

Never publish the results. The folders `shaders/`, `build_xenos/`, `tools/XenosRecomp/` and `converted/` are ignored by git for that reason.

## What is needed

- The files of the game in `gamefiles/`
- Xcode with the Metal compiler and the SDKs for the wanted platforms
- CMake and Python 3
- XenosRecomp, the translator of the hedge-dev project (MIT license), in `tools/XenosRecomp`, with its submodules

## Steps

1. Apply the changes for this game in `tools/XenosRecomp`: `patch -p1 < ../assets/shaders/xenos_recomp.patch`. The patch was made against the copy this project started with; its exact upstream revision was not recorded, so a newer one may need small corrections by hand.
2. Build the translator: `cmake -S tools/XenosRecomp -B build_xenos` and `cmake --build build_xenos`.
3. Make the libraries in the root of the project: `python3 -m tools.assets.shader_library`. With `macos`, `ios` or `simulator` as arguments it makes only these.

The result is `converted/shaders/shaders-macos.metallib`, `shaders-ios.metallib` and `shaders-simulator.metallib`. A compiled shader is used again only if its translated text is the same. The script stops if the translator is older than its sources.

## Version

Every library holds an empty function with the version in its name. The program looks for it and refuses a library with another version or without one, says which command makes a new one, and draws nothing of the game. After a change to the translator that changes its results, raise `VERSION` in `tools/assets/shader_library.py` and `kLibraryVersion` in `src/platform/apple/metal_pipelines.mm` together.

## What the patch changes

- The elements of a vertex: this game stores them with a usage, an index and a group. Group 4 means that the shader computes the index itself, as for the matrices of the bones; such elements are read through an address.
- Constants that the compiler of the console put into the shader itself are written into the translated text.
- Inputs with 10, 10, 10 and 2 bits as integers are multiplied back, because Metal can only read them divided by 511.
- The position is scaled as well as moved, for drawing without a viewport.

## How the program and the shaders meet

- A function is called `vs_` or `ps_` and the first 16 digits of the SHA-256 of the original shader as it is in the effect.
- Buffers 0 to 4 are lists of 2D textures, arrays, 3D textures, cube textures and samplers. The shaders read an index for each slot from the shared constants.
- Buffer 8 has three addresses: vertex constants, pixel constants, shared constants. `SharedConstants` in `metal_renderer.mm` has the layout.
- Vertex streams are the buffers from 16 on. Buffer 30 gives 0, 0, 0, 1 for inputs that a vertex format does not have, as on the console.
- Function constant 0 holds the alpha test.

The renderer's own shaders (copies between targets, clears, the picture in the window) are in `src/platform/apple/host_shaders.metal`. The build compiles them and puts them into the program.

Apple's page on libraries made ahead of time: https://developer.apple.com/documentation/metal/shader-library-and-archive-creation
