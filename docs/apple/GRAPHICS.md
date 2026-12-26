# Graphics settings on macOS and iOS

Options, "Graphics Settings". The page exists only on Apple's systems. It borrows the page of the audio options in the game's menu movie and gives it other lines (`src/platform/apple/graphics_page.cpp`). The values are saved in `saved/graphics.txt` when the page is left.

|Setting|Values|Default|
|-|-|-|
|Resolution|Auto, 720p, 900p, 1080p, 1440p, 2160p|Auto: the pixels of the window or screen; no 2160p on iOS|
|Aspect ratio|Auto, 16:9, 16:10, 21:9, 4:3|Auto: the shape of the window or screen, up to its edges|
|VSync|Off, On|On; not shown on iOS, where it is always on|
|Anti-aliasing|Off, TAA, MetalFX|MetalFX, or TAA where there is no MetalFX|
|MetalFX upscaling|Native, Quality, Balanced, Performance|Native; needs MetalFX anti-aliasing|
|Frame generation|Off, On|Off; needs macOS 26 or iOS 26 and a screen with 100 Hz or more|
|Motion blur, depth of field, bloom|Off, Original, Modern|Modern|
|Shadows|Original, PCSS Low, PCSS Medium, PCSS High: how soft they get|PCSS Medium|

The multisampling of the game is never used on these systems.

The brightness is in the options of the game, not on this page. The game turns it into a curve for the screen of the console; here the last shader puts the curve on the finished picture (`hostRenderer_SetGammaRamp`). The middle value is not neutral: the game brightens the picture with a gamma of 1.36 there. `TT_PICTURES` saves pictures without the curve.

`TT_GRAPHICS` sets values for one run without saving them, like `aa=1,dof=2`. The names are resolution, aspect, vsync, aa, upscaling, framegen, motionblur, dof, bloom and pcss; the numbers count from 0 in the order of the table. `TT_WINDOW_SIZE=1600x686` sets the size of the window on macOS.

The same file adds the line "Quit Game" to the main menu on macOS. iOS has none, because a program does not end itself there.

## Files

|File|For|
|-|-|
|`include/platform/host_display.hpp`|the shape of the picture: cameras, movies and menus|
|`include/platform/host_scene.hpp`|what replaces the effects of the game on the finished court|
|`include/platform/host_shadows.hpp`|the lamps and planes of the shadows|
|`include/platform/host_graphics_page.hpp`|the page|
|`src/platform/apple/metal_effects.mm`|all effects on the court|
|`src/platform/apple/scene_shaders.metal`|the movement of each pixel, modern motion blur|
|`src/platform/apple/liberty_effects.metal`|TAA, depth of field and bloom from LibertyRecomp|
|`tools/assets/liberty_shadows.metal`, `soft_shadows.py`|PCSS from LibertyRecomp, put into the shaders of the game when the library is made|

For the console the four interfaces are empty, and the changed files of the original compile to the same PowerPC code as before.

## Soft shadows

Players: 19 shaders of the game compare 8 taps of two shadow maps with the depth of the surface. `soft_shadows.py` lets each tap give the result of one PCSS instead: a search for what hides the lamp, a penumbra from its distance, then 48 taps of that size. The number of comparisons is checked, so another shader stops the script.

Table and floor: the game draws the players flat on the plane, one colour channel for each lamp. Now the channel also has the height of the caster above the plane, so the blur can grow with it.

## License

`liberty_effects.metal` and `liberty_shadows.metal` are changed copies from LibertyRecomp and are under the GPL version 3 (`LICENSES/GPL-3.0.txt`), not under the CC0 of this project. A program that contains them can only be passed on under the terms of the GPL.

## Controls on the screen

On iPhone and iPad `src/platform/apple/touch_controls.mm` draws a controller as long as no real one is connected. The left half of the screen is the left stick, and tapping twice and holding presses it. The right side has A, B, X and Y, and a finger can slide from one to the next. The shoulder buttons and triggers are in the upper corners. `TT_TOUCH=1` shows the controls also next to a controller and logs what they do.

The simulator has no tables of textures (argument buffers of tier 2), which the renderer needs: it shows the controls and shapes without textures, but not the picture of the game. That needs a device.
