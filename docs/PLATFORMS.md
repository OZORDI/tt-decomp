# Platforms

The code of the game is written for the Xbox 360 and stays as the original has it. What the console's system and libraries do there is done by code of this project on other systems. This page says how the two are kept apart.

## Choice of the platform

`include/platform/platform.h` is the only file that looks at the macros of the compiler. Exactly one of these is 1:

|Macro|Meaning|
|-|-|
|`TT_PLATFORM_XBOX360`|A PowerPC compiler. Nothing of the host is compiled.|
|`TT_PLATFORM_MACOS`|macOS|
|`TT_PLATFORM_IOS`|iOS and iPadOS|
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
|`host_renderer.hpp`|drawing, used by `d3d_device.cpp`|Metal|same code, not tested|nothing is drawn|
|`host_window.hpp`|window, events, end of a frame|SDL2 with a Metal layer|UIKit, not tested|SDL2 with OpenGL|
|`host_audio.h`|sound output for the game's mixer|AVAudioEngine|same code, not tested|SDL2|
|`host_xma.h`|decoder for the sounds|libavcodec|no decoder yet|libavcodec|
|`host_input.h`|controllers, keyboard|GameController, CoreHaptics|the same and controls on the screen|SDL2|
|`host_files.h`|folders for the disc, the cache and saved data|yes|same code, not tested|yes|
|`host_assets.h`|converted archives|yes|same code, not tested|no|
|`host_player.h`|the account that counts as signed in to Xbox Live|Game Center, see below|same code, not tested|none|
|`host_display.hpp`, `host_scene.hpp`, `host_shadows.hpp`, `host_graphics_page.hpp`|shape of the picture, effects, soft shadows and their page in the options, see [apple/GRAPHICS.md](apple/GRAPHICS.md)|yes|same code|empty|
|`host_controls_page.hpp`|the line Motion Controls in the game options, see [apple/MOTION_CONTROLS.md](apple/MOTION_CONTROLS.md)|yes|same code, not tested|empty|
|`host_heap.h`, `host_thread.h`|memory in the 32-bit range, thread-local block|yes|not tested|yes|

The replacement of the console's libraries that all hosts share is in `src/platform` (Direct3D, effects, resource files) and `src/xam` (kernel, network, profiles).

Code that is not the game's own stands in four folders:

|Folder|What belongs there|
|-|-|
|`src/xdk`|functions of the console's libraries, written after the original: Direct3D, XACT, XAudio, X3DAudio, the movie player, voice chat|
|`src/crt`|functions of the C and C++ runtime, written after the original|
|`src/xam`|what takes the place of the kernel and of XAM on a host|
|`src/platform`|what else a host needs: window, picture, sound, files|

Which addresses belong to which library is in [LIBRARY_CODE.md](LIBRARY_CODE.md).

## Files of the game

On Apple's systems the program reads only files that were converted ahead of time; nothing is converted while the game runs. The sound banks are the exception, see Sound. The converter is in `tools/assets`. The program refuses files of another converter version or with another layout of the classes and names the command to run. The shaders are described in [apple/SHADERS.md](apple/SHADERS.md).

|Variable|Meaning|
|-|-|
|`TT_GAME_PATH`|folder with the files of the disc|
|`TT_CONVERTED_PATH`|folder with the converted archives, `converted/assets` if it is not set|
|`TT_CACHE_PATH`|folder for everything the program writes; settings and saved games are in its folder `saved`|
|`TT_PLAYERS`|on Apple's systems, players who sign in and out at certain pictures instead of Game Center: `1500:Anna,2000:-,ask:Zoe`; `-` is nobody, `ask` is who comes out of the sign-in screen|
|`TT_GAME_CENTER`|1 uses GameKit without the entitlement, to see its errors; 0 never uses it|
|`TT_PICTURES`, `TT_PICTURE_PATH`|numbers of pictures to save, and where; for checks of the renderer. They have the brightness of the window|
|`TT_SOUND_FILE`, `TT_SOUND_SECONDS`|a WAV file (six channels, 48000 Hz) that the mixed sound is written to, for 60 seconds or another time; the program itself is silent then; for checks of the sound|
|`TT_SOUND_TEST`|1 plays the sounds of a match in the menu: the ball from eight sides, the hall, the crowd, the announcer; see `src/platform/host_sound_test.cpp`|
|`TT_BUTTONS`|buttons pressed at certain pictures, like `1500:start,1700:down,1750:a*30`, or `1500:a*30/200` for every 200 pictures. Keyboard and controllers do not count then, and the window stays in the background; for checks of the menus, see `src/platform/button_script.hpp`|
|`TT_MOTION`|0 or 1 switches Motion Controls for one run, on Apple's systems|
|`TT_FIXED_STEP`|how far the game goes on with each picture. 0: by the time that has passed, as usual. 1: by 1/60 s, as on the console, so that the same buttons at the same pictures give the same game; `TT_BUTTONS`, `TT_PICTURES` and `TT_BALL_TEST` do that by themselves. A larger number: that many pictures per second, all of the same length; for checks of the game at other rates|
|`TT_GRAPHICS`, `TT_WINDOW_SIZE`, `TT_TOUCH`|see [apple/GRAPHICS.md](apple/GRAPHICS.md)|

The console shows 60 pictures per second, and the game counts on it: each one is 1/60 s of the game. On a host there are as many as it can draw, and the game goes on by the time that has passed (`include/platform/host_frame_time.hpp`). What the game adds or takes away once per picture goes through the functions `hostFrameTime_` there; for the console they return what they get. New code must not count pictures either. Below 30 pictures per second the game gets slower instead of taking longer steps.

On macOS everything the game needs and writes is in one folder, `~/Library/Application Support/TableTennis`. `python3 -m tools.assets.install` fills it from the files of the disc, and again after a change of the converter:

|Folder|Contents|
|-|-|
|`game`|files of the disc that stay as they are: the sound banks|
|`converted`|the converted archives, movies and shaders|
|`saves`|profiles, settings and saved games|
|`cache`|what the game writes to its cache partition; may be deleted|
|`logs`|messages of each start, if the starter writes them there|

The program uses this folder unless it is started in a folder that has `gamefiles/assets`, `converted/assets` or `assets`, such as that of the project, or one of the variables above names another. An app may bring `game` and `converted` among its resources. On iOS the cache is in `Library/Caches/TableTennis`.

## Sound

The game's own engine, XACT, runs on every platform (`src/xdk/xact`). It reads the sound banks as they are on the disc, and they are decoded while they play. The host begins below it, where the console has XAudio and its hardware:

- `src/platform/xact_voices.cpp` and `audio.cpp` give the voices of XACT and of the game to the mixer, `xact_interface.cpp` connects the game's driver with XACT.
- `src/platform/host_mixer.cpp` mixes ahead of the output in a thread of its own. `sound_source.cpp` turns the packets of a voice into samples, with the loops of the bank.
- `include/platform/host_xma.h` is the decoder for XMA, the format of nearly all sounds. `src/platform/host_xma.c` uses libavcodec of FFmpeg, which CMake finds through pkg-config. Without it the program builds and runs, says so when it starts, and plays only the few sounds in PCM.
- `src/platform/sound_effects.cpp` creates the game's own effects (compressor, delay, filters) and lets the mixer run them.
- `src/platform/reverb.cpp` is the reverb of the arenas. It belongs to XAudio and not to the game, so it is written anew after the original's code: the same network, lengths and factors.

Still missing: voice chat. It says so in the log.

**License.** Homebrew's FFmpeg is built under the GPL. That is fine on the machine of a user, but a program that is given away needs a build of libavcodec under the LGPL, with only the decoders `xma1` and `xma2`. iOS needs such a build for the device inside the app; until then its sounds in XMA are silent.

## Player and saved games

User 0 is signed in from the start, nobody else is. Without Game Center he is the local player: "Player 1", signed in locally and not to Xbox Live, with a random id that is made at the first start. The name is a fixed one, because other players see it in a match over the network. He can play everything that needs no network service.

|Folder or file below `saved`|Content|
|-|-|
|`player1.txt`|the player's id and the settings of his console profile, such as vibration|
|`content/player1/00000001/NAME/`|a saved game, the file as the game writes it|
|`0009….txt`, `content/0009…/`|the same for a player of Game Center|
|`content/shared/00000003/NAME/`|the settings of the game, which belong to no player|
|`NAME.title`, `NAME.png`|what the console shows for a package: its name (UTF-16) and its picture|

There is one storage device, so the game never has to ask which one.

## Game Center

The game's own sign-in screen ("Sign-In Now", Xbox Live) opens Game Center, and its player becomes user 0, signed in to Xbox Live. `src/xam/user.c` knows only `include/platform/host_player.h`; GameKit is in `src/platform/apple/host_player.mm`.

|Console|Here|
|-|-|
|online id|`0009` and 48 bits of the SHA-256 of `gamePlayerID`; the plain id is neither stored nor printed|
|gamertag|the alias in Latin letters, digits and spaces, 15 characters; "Player 1" if nothing is left of it|
|right to play matches, to talk|`isMultiplayerGamingRestricted`; `isPersonalizedCommunicationRestricted` and `isUnderage`|
|the console's screen opens and closes|Game Center's panel; the game waits at most 10 seconds for it|
|another player signs in|`GKPlayerAuthenticationDidChange`|

- GameKit gets its handler at the start. Its panel opens by itself once, at the first start, as Apple asks for, and afterwards only from the game's sign-in screen.
- An account that plays for the first time gets a copy of the local player's saved games and settings. The local player keeps his.
- Without Game Center (not signed for it, no network, declined, game not registered) the local player goes on, and the game shows its own text that he may not play online. The log says why.
- An id that GameKit calls not persistent (`scopedIDsArePersistent`) is not used, since its saved games could not be found again.
- There is no replacement for Xbox Live's sessions yet, so searching for a match online ends with the game's own error.

### Switching it on

The normal build has neither a team nor the entitlement, because macOS does not start a program that claims it without a profile. It only needs the two values of the steps below, no change of the code. Game Center is part of the paid Apple Developer Program: in Apple's tables of capabilities for [iOS](https://developer.apple.com/help/account/reference/supported-capabilities-ios/) and [macOS](https://developer.apple.com/help/account/reference/supported-capabilities-macos/) it is marked for "ADP" only, not for a free account and not for Developer ID. So a Mac program that is given away outside the App Store cannot have it, and there everybody plays as the local player.

1. Join the [Apple Developer Program](https://developer.apple.com/programs/enroll/) ("Start your enrollment"; 99 USD per year when this was written; an Apple Account with two-factor authentication).
2. Choose a bundle ID of your own, like `com.your-domain.table-tennis`. On the developer page, "Certificates, Identifiers & Profiles": "Identifiers", "+", "App IDs", "Continue", "Explicit App ID", mark "Game Center", "Continue", "Register" ([help](https://developer.apple.com/help/account/manage-identifiers/register-an-app-id/)).
3. In App Store Connect: "Apps", "+", "New App", with iOS and macOS and this bundle ID, "Create" ([help](https://developer.apple.com/help/app-store-connect/create-an-app-record/add-a-new-app/)). Then choose the version in the sidebar and mark "Game Center" ([help](https://developer.apple.com/help/app-store-connect/configure-game-center/manage-an-app-version-for-game-center/)).
4. In Xcode, add your Apple Account to the settings for accounts.
5. Make the project with your team ID, which is on the developer page under the details of your membership, and open it in Xcode:

   ```
   cmake -G Xcode -B build_app -DTT_APPLE_TEAM_ID=TEAM -DTT_APPLE_BUNDLE_ID=BUNDLE
   cmake -G Xcode -B build_app_ios -DCMAKE_SYSTEM_NAME=iOS -DTT_APPLE_TEAM_ID=TEAM -DTT_APPLE_BUNDLE_ID=BUNDLE
   ```
6. The tab "Signing & Capabilities" of the target shows Game Center, and on the Mac "App Sandbox" with "Incoming Connections" and "Outgoing Connections". Nothing has to be added there.
7. Start it. To try features without App Store Connect: "Product > Scheme > Edit Scheme", "Options", "GameKit Configuration", "Enable Debug Mode", then "Debug > GameKit > Manage Game Progress" (a real device, iOS 18.4 or macOS 15.4).

Not tried, because it needs steps 1 to 4: a real sign-in, the real panel, a restricted account, and the signed builds themselves.

### Proposal for matches over the internet, not started

`GKMatch` could take the place of Xbox Live's sessions, without a server of our own. The game's session calls (`src/xam/session.c`) would become a `GKMatchRequest` for 2 players, with the kind of match as `playerGroup`; `chooseBestHostingPlayer` names the host. The game's own network code stays: `src/xam/network.c` gives each `GKPlayer` a made-up address and sends its UDP packets with `sendData` in the mode without repetition. Open are the size of the packets, spectators, ranked matches (leaderboards) and speech: `GKVoiceChat` is deprecated, so the game's own voice packets would have to be used. It needs the membership and two accounts for the first test. Apple's pages: [GKMatch](https://developer.apple.com/documentation/gamekit/gkmatch), [GKMatchRequest](https://developer.apple.com/documentation/gamekit/gkmatchrequest).

### Apple's pages

This follows [Authenticating a player](https://developer.apple.com/documentation/gamekit/authenticating-a-player), [Initializing and configuring Game Center](https://developer.apple.com/documentation/gamekit/initializing-and-configuring-game-center), [gamePlayerID](https://developer.apple.com/documentation/gamekit/gkplayer/gameplayerid), [GKDialogController](https://developer.apple.com/documentation/gamekit/gkdialogcontroller), [Human Interface Guidelines, Game Center](https://developer.apple.com/design/human-interface-guidelines/game-center), [the entitlement](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.game-center).

## Memory

The game's heap is one piece of 768 MB below 8 GB, because the game keeps addresses in 32 bits. On Apple's systems it is an empty segment of the program (`src/platform/host_heap.c`), which the system maps before any library runs. Looking for a free piece at the start failed about once in ten starts on macOS (4 of 40), because the system's `malloc` puts blocks at random places; with the segment 60 of 60 starts had all of it.

For iOS nothing has been measured yet. Documented by Apple:

- [Extended Virtual Addressing](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.kernel.extended-virtual-addressing) (iOS 14): a larger address space, meant also for games that map files. The page does not say how large the space is without it.
- [Increased Memory Limit](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.developer.kernel.increased-memory-limit) (iOS 15): more memory, only on some devices. The app must work without it and can ask `os_proc_available_memory`.

Open: whether a device maps a program with a segment of 768 MB without the first entitlement, where the segment lies there, and how much of the heap a match uses. This has to be measured on a device.

## What the host does differently

- The last bit of a float can differ. The build allows the compiler to join a product and a sum into one rounding step (`-ffp-contract=fast`), as the console does. In a sum of two products each compiler chooses for itself which product it joins. If matches between different machines ever have to agree to the bit, this needs an option of the host's compiler, not a change in the game code.

## Oldest systems

macOS 14 and iOS 17. The renderer needs addresses of buffers and identifiers of textures in shader memory (macOS 13, iOS 16). Pictures compressed as BC cannot be read by every iOS device; the program asks the device and unpacks them itself if it must.

The allocator of the original fills new memory with 0xCD (`FillNewMemory` @ 0x821862A0), the host's memory is not filled. Filling it in `operator new` alone already leaves the menu empty, for a reason not yet found, so the one flag that needs it is set through `include/platform/new_memory.hpp`.
