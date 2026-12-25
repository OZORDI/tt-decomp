# Platforms

The code of the game is written for the Xbox 360 and stays as the original has it. What the console's system and libraries do there is done by code of this project on other systems. This page says how the two are kept apart.

## Choice of the platform

`include/platform/platform.h` is the only file that looks at the macros of the compiler. Exactly one of these is 1:

|Macro|Meaning|
|-|-|
|`TT_PLATFORM_XBOX360`|A PowerPC compiler. Nothing of the host is compiled.|
|`TT_PLATFORM_MACOS`|macOS|
|`TT_PLATFORM_IOS`|iOS and iPadOS, devices and the simulator|
|`TT_PLATFORM_DESKTOP`|Everything else, with SDL2 and OpenGL|

`TT_PLATFORM_APPLE` is 1 for macOS and iOS. Ask with `#if TT_PLATFORM_X`, never with `#ifdef`.

## Rules

1. The game does not ask for the platform. It calls a small interface in `include/platform`, which is empty for the console.
2. Each interface has one implementation for each platform, in files of their own: `src/platform/apple` or `src/platform/desktop`. `CMakeLists.txt` picks the files, and each file is also inside its own `#if`.
3. No type of Apple's frameworks leaves `src/platform/apple`.
4. A change to a file of the original must not change its PowerPC code. Compile it before and after and compare the objects.
5. A function that does not do its work says so once with `HOST_NOT_IMPLEMENTED` (`src/platform/host_log.h`) and returns an error. It does not pretend to succeed.

## Interfaces

|File|For|macOS|iOS|Other|
|-|-|-|-|-|
|`host_renderer.hpp`|drawing, used by `d3d_device.cpp`|Metal, being written|planned, same code|nothing is drawn|
|`host_window.hpp`|window, events, end of a frame|SDL2 with a Metal layer|planned|SDL2 with OpenGL|
|`host_audio.h`|sound output for the game's mixer|AVAudioEngine|same code, not tested|SDL2|
|`host_xma.h`|decoder for the sounds|libavcodec|no decoder yet|libavcodec|
|`host_input.h`|controllers, keyboard|GameController, CoreHaptics|same code, not tested; controls on the screen planned|SDL2|
|`host_files.h`|folder that stands for the disc|yes|planned|yes|
|`host_assets.h`|converted archives|yes|planned, same code|no|
|`host_heap.h`, `host_thread.h`|memory in the 32-bit range, thread-local block|yes|not tested|yes|

The replacement of the console's libraries that all hosts share is in `src/platform` (Direct3D, effects, resource files) and `src/xam` (kernel, network, profiles).

## Files of the game

On Apple's systems the program reads only files that were converted ahead of time; nothing is converted while the game runs. The sound banks are the exception, see Sound. The converter is in `tools/assets`. The program refuses files of another converter version or with another layout of the classes and names the command to run. The shaders are described in [apple/SHADERS.md](apple/SHADERS.md).

|Variable|Meaning|
|-|-|
|`TT_GAME_PATH`|folder with the files of the disc|
|`TT_CONVERTED_PATH`|folder with the converted archives, `converted/assets` if it is not set|
|`TT_CACHE_PATH`|folder for everything the program writes|
|`TT_PICTURES`, `TT_PICTURE_PATH`|numbers of pictures to save, and where; for checks of the renderer|
|`TT_SOUND_FILE`|a WAV file (six channels, 48000 Hz) that the mixed sound is written to; the program itself is silent then; for checks of the sound|
|`TT_BUTTONS`|buttons pressed at certain pictures, like `1500:start,1700:down,1750:a`; for checks of the menus, see `src/platform/button_script.hpp`|

## Sound

The game's own engine, XACT, runs on every platform (`src/xdk/xact`). It reads the sound banks as they are on the disc, and they are decoded while they play. The host begins below it, where the console has XAudio and its hardware:

- `src/platform/xact_voices.cpp` and `audio.cpp` give the voices of XACT and of the game to the mixer, `xact_interface.cpp` connects the game's driver with XACT.
- `src/platform/host_mixer.cpp` mixes ahead of the output in a thread of its own. `sound_source.cpp` turns the packets of a voice into samples, with the loops of the bank.
- `include/platform/host_xma.h` is the decoder for XMA, the format of nearly all sounds. `src/platform/host_xma.c` uses libavcodec of FFmpeg, which CMake finds through pkg-config. Without it the program builds and runs, says so when it starts, and plays only the few sounds in PCM.

Still missing: the reverb and the other effects, sound from a direction, voice chat. Each says so in the log.

**License.** Homebrew's FFmpeg is built under the GPL. That is fine on the machine of a user, but a program that is given away needs a build of libavcodec under the LGPL, with only the decoders `xma1` and `xma2`. iOS needs such a build for the device and the simulator inside the app; until then its sounds in XMA are silent.

## What the host does differently

- The last bit of a float can differ. The build allows the compiler to join a product and a sum into one rounding step (`-ffp-contract=fast`), as the console does. In a sum of two products each compiler chooses for itself which product it joins. If matches between different machines ever have to agree to the bit, this needs an option of the host's compiler, not a change in the game code.

## Oldest systems

macOS 14 and iOS 17. The renderer needs addresses of buffers and identifiers of textures in shader memory (macOS 13, iOS 16). Pictures compressed as BC cannot be read by every iOS device; the program has to ask the device.

The allocator of the original fills new memory with 0xCD (`FillNewMemory` @ 0x821862A0), the host's memory is not filled. Filling it in `operator new` alone already leaves the menu empty, for a reason not yet found, so the one flag that needs it is set through `include/platform/new_memory.hpp`.
