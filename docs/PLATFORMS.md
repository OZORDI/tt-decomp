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
|`host_input.h`|controllers, keyboard|GameController, CoreHaptics|same code, not tested; controls on the screen planned|SDL2|
|`host_files.h`|folder that stands for the disc|yes|planned|yes|
|`host_assets.h`|converted archives|yes|planned, same code|no|
|`host_heap.h`, `host_thread.h`|memory in the 32-bit range, thread-local block|yes|not tested|yes|

The replacement of the console's libraries that all hosts share is in `src/platform` (Direct3D, effects, resource files) and `src/xam` (kernel, network, profiles).

## Files of the game

On Apple's systems the program reads only files that were converted ahead of time; nothing is converted while the game runs. The converter is in `tools/assets`. The program refuses files of another converter version or with another layout of the classes and names the command to run. The shaders are described in [apple/SHADERS.md](apple/SHADERS.md).

|Variable|Meaning|
|-|-|
|`TT_GAME_PATH`|folder with the files of the disc|
|`TT_CONVERTED_PATH`|folder with the converted archives, `converted/assets` if it is not set|
|`TT_CACHE_PATH`|folder for everything the program writes; settings and saved games are in its folder `saved`|
|`TT_PICTURES`, `TT_PICTURE_PATH`|numbers of pictures to save, and where; for checks of the renderer|
|`TT_BUTTONS`|buttons pressed at certain pictures, like `1500:start,1700:down,1750:a`; for checks of the menus, see `src/platform/button_script.hpp`|

## Player and saved games

One player is signed in from the start, locally and not to Xbox Live: user 0, "Player 1", with a random id that is made at the first start. The name is a fixed one, because other players see it in a match over the network. "Sign in" tells the game that the console's screen has opened and closed, as if the player had left it; there is no other account.

|Folder or file below `saved`|Content|
|-|-|
|`player1.txt`|the player's id and the settings of his console profile, such as vibration|
|`content/player1/00000001/NAME/`|a saved game, the file as the game writes it|
|`content/shared/00000003/NAME/`|the settings of the game, which belong to no player|
|`NAME.title`, `NAME.png`|what the console shows for a package: its name (UTF-16) and its picture|

There is one storage device, so the game never has to ask which one.

## Memory

The game's heap is one piece of 768 MB below 8 GB, because the game keeps addresses in 32 bits. On Apple's systems it is an empty segment of the program (`src/platform/host_heap.c`), which the system maps before any library runs. Looking for a free piece at the start failed about once in ten starts on macOS (4 of 40), because the system's `malloc` puts blocks at random places; with the segment 60 of 60 starts had all of it.

For iOS nothing has been measured yet. Documented by Apple:

- [Extended Virtual Addressing](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.kernel.extended-virtual-addressing) (iOS 14): a larger address space, meant also for games that map files. The page does not say how large the space is without it.
- [Increased Memory Limit](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.kernel.increased-memory-limit) (iOS 15): more memory, only on some devices. The app must work without it and can ask `os_proc_available_memory`.

Open: whether a device maps a program with a segment of 768 MB without the first entitlement, where the segment lies there, and how much of the heap a match uses. This has to be measured on a device; the simulator runs as a process of the Mac.

## What the host does differently

- The last bit of a float can differ. The build allows the compiler to join a product and a sum into one rounding step (`-ffp-contract=fast`), as the console does. In a sum of two products each compiler chooses for itself which product it joins. If matches between different machines ever have to agree to the bit, this needs an option of the host's compiler, not a change in the game code.

## Oldest systems

macOS 14 and iOS 17. The renderer needs addresses of buffers and identifiers of textures in shader memory (macOS 13, iOS 16). Pictures compressed as BC cannot be read by every iOS device; the program has to ask the device.
