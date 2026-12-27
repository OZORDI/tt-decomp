# Graphics settings on macOS and iOS

Options, "Graphics Settings" and "Visual Settings". The two pages exist only on Apple's systems. They borrow the page of the audio options in the game's menu movie and give it other lines (`src/platform/apple/graphics_page.cpp`). The values are saved in `saved/graphics.txt` when a page is left.

## Graphics Settings

|Setting|Values|Default|
|-|-|-|
|Resolution|Auto, 720p, 900p, 1080p, 1440p, 2160p|Auto: the pixels of the window or screen; no 2160p on iOS|
|Aspect ratio|Auto, 16:9, 16:10, 21:9, 4:3|Auto: the shape of the window or screen, up to its edges, also beside the camera housing. The others stay below it on the Mac|
|VSync|Off, On|On, as many pictures as the screen shows; not shown on iOS, where it is always on. Off: as many as the graphics chip draws|
|Anti-aliasing|Off, FXAA, SMAA 1x, TAA, MetalFX|MetalFX, or TAA where there is no MetalFX|
|MetalFX upscaling|Native, Quality, Balanced, Performance|Native; needs MetalFX anti-aliasing|
|Frame generation|Off, On|Off; needs a screen with 100 Hz or more|
|Shadows|Original, PCSS Low, PCSS Medium, PCSS High: how soft they get|PCSS Medium|
|Ambient occlusion|Off, GTAO|GTAO|
|Reflections|Original, SSR, Cubemaps: on the floor and the table|SSR|

## Visual Settings

|Setting|Values|Default|
|-|-|-|
|Motion blur, depth of field, bloom|Off, Original, Modern|Modern|
|Eye adaptation|Off, On|Off|
|HDR|Off, Auto HDR, Native HDR|Off; only on a screen that can show more than white|
|HDR peak|Auto, 2x, 3x, 4x, 6x, 8x: the brightest light of Native HDR, times white|Auto: what the screen can show now, at most 8x|
|Sepia, radial blur, chromatic aberration|Off, On|Off|

The multisampling of the game is never used on these systems.

The brightness is in the options of the game, not on this page. The game turns it into a curve for the screen of the console; here the last shader puts the curve on the finished picture (`hostRenderer_SetGammaRamp`). The middle value is not neutral: the game brightens the picture with a gamma of 1.36 there. `TT_PICTURES` saves pictures without the curve.

`TT_GRAPHICS` sets values for one run without saving them, like `antialiasing=1,dof=2`. The names are resolution, aspect, vsync, antialiasing, upscaling, framegen, pcss, gtao, reflections, motionblur, dof, bloom, adaptation, hdr, peak, sepia, radialblur and aberration; the numbers count from 0 in the order of the tables. Files from the time before FXAA and SMAA have the name `aa` instead: 0 for Off, 1 for TAA, 2 for MetalFX. `TT_WINDOW_SIZE=1600x686` sets the size of the window on macOS.

The same file adds the line "Quit Game" to the main menu on macOS. iOS has none, because a program does not end itself there.

## HDR

Auto HDR takes the finished picture, which ends at white, and makes its bright parts brighter with the curve of PumboAutoHDR.

Native HDR draws the court, its reflections and what comes on top with floating point numbers, so nothing is cut at white. `sceneFinish` brings the light down to what the screen can show now: up to the middle tones the picture is the same as without HDR, and the bright part gets the room up to the headroom of the screen, with its hue kept. With a headroom of 1 this is the normal film curve. Texts and menus are drawn afterwards and end at the white of the system. The brightness of the game's options changes only what is not brighter than white.

The game itself has very little light above white. In the four courts that were measured it is less than 0.01 % of a picture in play, nearly all of it the ball, which its shader lights up to 5 times white. Native HDR therefore:

- gives the middle of the lamps that the levels define (see host_lights.cpp), and what is painted white there, up to 19 times their light. This grows with the headroom and is nothing at a headroom of 1. The floor and the table reflect it with SSR.
- holds the ball in play at 1.1 times white, because it is no lamp. Not solved: in close-ups of a serve it still gets up to 2 times white.

White walls, shirts, textures and movies stay as bright as they are; nothing of theirs above white was ever stored.

The layer has linear light in Display P3 with an extended range and no tone mapping by the system. macOS turns that into the signal of the screen, also for a TV on HDMI, where "High Dynamic Range" has to be on in the settings of the display. The headroom is read for each picture, so the brightness keys, another screen or a TV that is plugged in take effect at once. From macOS 26 on the system asks an app that is not in front to hold its HDR back; Native HDR then ends at white until the game is in front again. A TV can report more than it shows; if lamps look flat, lower HDR peak until they do not, and use the game mode of the TV or HGIG.

Checks: with HDR on, `TT_PICTURES` also writes `shownN.npy`, the light that the screen gets, and with Native HDR `courtN.npy`, the court as the game draws it. NumPy reads both. The `.bmp` files are cut at white.

## Frame generation

The game draws both pictures into textures, and a thread of its own puts them on the screen, because the game must not wait for the screen twice per picture. The generated one comes halfway between two real ones, whatever the speed of the game is at the moment. There are none for movies and menus without a scene.

The generated picture is made by `interpolate_shaders.metal`, from the last two pictures and the movement of each pixel, which the game knows. Which movement goes through a place is searched for in the size of that movement, as this takes most of the time; the colours are then taken in full size. A place chooses between up to eight movements: its own, those a little way beside it, and the longest and shortest one near it. Movements that nearly agree count as one. The best one is the one that both pictures have at its ends, with the same colours. If the movement of the place itself fits well and the longest one near it does not, the others are not looked at; where everything moves alike, nothing is searched for. Where one picture hides the place, the other one is used alone. What moves without a movement of its own, such as a shadow or a reflection, takes one near it if the colours fit, and is otherwise mixed from both pictures.

This takes 1 to 5 ms on an M1 Pro at 2560 x 1440, more the more moves, measured while other programs used the graphics chip as well. MetalFX took 13 ms for the same on a free chip and 17 to 28 ms under that load, two thirds of it for a search for the movement in the pictures, which cannot be turned off; that is why it is not used here. In ten moments of a match, with every second picture left out and made again, MetalFX is slightly closer to the real picture: 47.9 dB, this one 47.6 dB.

The game computes the vertices of the shirts for each picture and gives its own blur only the movement of the camera for them. The velocity pass therefore draws them once more with the vertices of this picture and of the last one, which the renderer keeps.

The game draws no more than half of what the screen can show then, 60 real pictures per second at 120 Hz. They are never left out to save time. Where the graphics chip is the limit, each real picture comes later by what the generated one takes, so there are a few less real ones, but the screen shows more: if a real one takes 17 ms and a generated one 5 ms, 46 real pictures per second instead of 60, and 92 on the screen. The slower the real ones are, the less it matters: in a match on a chip that other programs kept busy, turned on and off every 60 pictures, there were 6.7 real ones per second without and 6.6 with them.

## Game Mode

Both apps ask for Apple's Game Mode with `LSSupportsGameMode`. macOS turns it on for an app in full screen, so the app starts in full screen; Control-Command-F leaves it. macOS keeps a window in full screen below the camera housing, so with the aspect ratio "Auto" the picture is in a second window over all of the screen (`UpdateCover` in `host_window_macos.mm`). A program that is not an app starts in a window and gets no Game Mode. `cmake -B build_app -DTT_APPLE_BUNDLE=ON` makes the app; where it looks for the files of the game is in [../PLATFORMS.md](../PLATFORMS.md).

## Files

|File|For|
|-|-|
|`include/platform/host_display.hpp`|the shape of the picture: cameras, movies and menus|
|`include/platform/host_scene.hpp`|what replaces the effects of the game on the finished court|
|`include/platform/host_shadows.hpp`|the lamps and planes of the shadows|
|`include/platform/host_graphics_page.hpp`|the page|
|`src/platform/apple/metal_effects.mm`|all effects on the court|
|`src/platform/apple/interpolate_shaders.metal`|the picture between two others|
|`src/platform/apple/metal_presenter.mm`|a thread that shows real and generated pictures in turn|
|`src/platform/apple/host_lights.cpp`|the fog, beams and lamps of the level for the light in the air|
|`src/platform/apple/host_surroundings.cpp`|the pictures in five directions for Cubemaps|
|`src/platform/apple/scene_shaders.metal`|the movement of each pixel, motion blur, the air, the colours|
|`src/platform/apple/smaa_shaders.metal`, `smaa_tables.hpp`|SMAA 1x|
|`src/platform/apple/liberty_effects.metal`|FXAA, TAA, depth of field, bloom, GTAO, SSR and Auto HDR from LibertyRecomp|
|`tools/assets/liberty_shadows.metal`, `soft_shadows.py`|PCSS from LibertyRecomp, put into the shaders of the game when the library is made|

For the console the four interfaces are empty, and the changed files of the original compile to the same PowerPC code as before.

## Always replaced

These have no setting. For the finished court the depth is known, so what the game draws flat has a place in the air here.

|The game|Here|
|-|-|
|fog: a colour that grows with the distance|a haze in a grid of 160 x 90 x 64 voxels in front of the camera, uneven, drifting and thicker near the floor; it takes the light of beams and lamps|
|light shafts: a few planes with a pattern|the light along the view ray through the beam, up to the first surface|
|lamp glows: squares that face the camera|light around the lamp, also behind and in front of people|
|colours: correction, saturation and contrast with 8 bits|the same values of the level with 16 bits, a film curve for bright light, and noise against steps|
|trail of a strong shot: bends the wrong place of the picture on a Mac|bends what is behind it, each colour a little differently|
|blur behind menus: a quarter of the size|a smooth blur over several sizes|

The colours, sepia, radial blur, chromatic aberration and eye adaptation are one last pass (`sceneFinish`). The old tone mapping of the game, which no level uses, is not revived; eye adaptation measures the picture and makes it at most 3 times as bright, so a dark court stays darker than the others.

## Chromatic aberration

As in a real lens, the pictures of the colours have slightly different sizes. `sceneFinish` does it after MetalFX and depth of field, so the anti-aliasing never sees the fringes, and before the film curve; texts and menus come later and stay clean.

- The fringe grows with the third power of the distance from the middle: 0.8 % of the way from the middle to the corner there, about 9 pixels at 1080 lines, and less than one pixel in the inner third.
- It is a spectrum of 3 to 12 taps, one for every two pixels, mixed as light. The weights are divided by their sum, so an even surface keeps its colour. The taps do not change from picture to picture, so nothing flickers.
- Green stays in its place, red goes outwards and blue inwards.

The idea of taps with the weights of a spectrum is that of INSIDE by Playdead, which Unity's HDRP uses as well.

## FXAA and SMAA

Both look only at the finished court, in its full size: no other pictures, no movement, so nothing smears, but small things flicker more than with TAA or MetalFX. Texts and menus come later and stay sharp. Upscaling needs MetalFX and is off then.

|Setting|Way|
|-|-|
|FXAA|one pass (`libertyFxaa`): finds edges in the brightness, follows them for up to 25 pixels and moves the pixel towards the other side|
|SMAA 1x|three passes (`smaaEdges`, `smaaWeights`, `smaaBlend`): edges, their shape from a table, then the mix with the neighbours; corners and texts keep their shape|

Both began as those of LibertyRecomp and differ from them:

- FXAA reads the pixels around with four gathers of two colours, searches in eight steps instead of five, and mixes the two pixels as light.
- SMAA compares all colours, not the brightness, and needs only half the difference where one thing is in front of another, which the depth shows. It mixes light from 3 pixels instead of 8, and has only the part of its table that SMAA 1x uses.
- A lamp that is brighter than white does not swallow the edge around it.

Compared with a picture of 64 samples for each pixel (random shapes and lines, 1920 x 1080; three pictures):

|Way|Peak signal-to-noise ratio|Time for 2239 x 1447 on an M1 Pro|
|-|-|-|
|none|38.0 to 38.5 dB|-|
|FXAA of LibertyRecomp|41.1 to 42.6 dB|0.23 ms|
|FXAA|42.9 to 44.5 dB|0.22 ms|
|SMAA of LibertyRecomp|42.3 to 45.1 dB|0.46 ms|
|SMAA 1x|46.6 to 47.2 dB|0.40 ms|

## Reflections

The game draws the court a second time, mirrored, for the floor and the table, in 320 x 180 pixels, and blurs that down to 160 x 90. The levels have pieces for this that stand on their heads below the floor.

Here the mirrored court has the size in which the court itself is rendered, so it follows Resolution and Upscaling. The reflections of floor and table are joined in one picture that has its own depth and movement, and this picture gets the anti-aliasing that is chosen: FXAA, SMAA, TAA or MetalFX. It has at most 1080 lines, because MetalFX would otherwise need as long for it as for half the court. Instead of the fixed blur, a reflection gets softer with the distance between the thing and the floor.

SSR follows the mirrored view ray through the last picture. Where it finds nothing, the mirrored scene of the game is shown, so nothing is missing at the edge of the picture. The camera sees only the upper side of the table, so a ray that comes from the floor below the table ends there in the dark; the mirrored scene has the legs of the table, but not its top. Cubemaps draws the surroundings in five directions, one direction in each picture, and looks them up with the distance of each pixel, so walls and lamps stay in their places. Then only the players and the ball are drawn mirrored. With MetalFX both are computed in half the size and scaled up by it.

An effect file says with an annotation ("ResourceName") which texture of the program belongs to a parameter. `platform/fxl.cpp` has to read these, or the floor and the table do not find their reflections.

## Ambient occlusion

GTAO (Jimenez et al. 2016) in half the size of the scene, with two directions of four samples to each side. It reads a copy of the depth in that size, and smaller levels of it for samples that are far away, so that the graphics chip finds them in its cache. Sixteen pixels beside each other look in sixteen directions, and a blur that stops at edges takes the mean of them. That takes 1.7 ms instead of 5.6 ms for three directions in the full depth, at 2227 x 1253 on an M1 Pro that other programs used as well, and it has no streaks.

## Hair and the net

Both are drawn with "alpha to mask": the console makes a pattern of samples from the alpha value. Here the alpha is tested instead, so that a strand covers only its own pixels in the depth. The movement of the hair is drawn with that of the players; anti-aliasing would smear it otherwise.

Hair is drawn several times over itself: the depth of the strands first, then their colour where the depth is the same, and short hair in up to twenty shells. The vertex shaders differ between these passes, so the converted shaders are compiled with `-fpreserve-invariance`. Without it Metal rounds the positions differently from pass to pass, and the hair gets holes that change with every picture.

The depth of the first layer hides all hair behind it, and its colour is blended with what is there. That would be the court, so a net post was seen through a braid. Therefore all layers are blended once before the depth is drawn (`hostScene_BeginHairBehind`), without depth and alpha. The ends of the hair stay soft.

## Soft shadows

Players: 19 shaders of the game compare 8 taps of two shadow maps with the depth of the surface. `soft_shadows.py` lets each tap give the result of one PCSS instead: a search for what hides the lamp, a penumbra from its distance, then taps of that size. The taps, 18 and 24, are taken in three rounds that each cover the whole disk; where the first round finds only light or only shadow, the others are left out. The number of comparisons is checked, so another shader stops the script.

Table and floor: the game draws the players flat on the plane, one colour channel for each lamp. Now the channel also has the height of the caster above the plane, so the blur can grow with it.

## License

The curve of Auto HDR in `liberty_effects.metal` is that of PumboAutoHDR (MIT). `liberty_effects.metal` and `liberty_shadows.metal` are changed copies from LibertyRecomp and are under the GPL version 3 (`LICENSES/GPL-3.0.txt`), not under the CC0 of this project. `smaa_shaders.metal` and `smaa_tables.hpp` come from SMAA by Jorge Jimenez and others, under the terms at their beginning, which allow every use. A program that contains them can only be passed on under the terms of the GPL.

## Controls on the screen

They are for iPhone and iPad, and appear only while somebody can play and neither a keyboard nor a controller is connected. `touch_input.mm` decides that, `touch_controls.mm` draws them and reads the fingers.

|Finger|What it does|
|-|-|
|anywhere in the left half|the left stick, with its middle where the finger came down; it follows a thumb that goes beyond the edge|
|swipe in the right half|the right stick: up topspin, down backspin, left and right sidespin. Held for more spin; for a serve, swipe, hold and lift|
|"Focus", held by another finger of the left hand|each swipe meanwhile is a focus shot|
|"Full Focus", a tap or held|uses the whole meter|
|very short flick in the moment of the swing|a soft shot, like a stick that comes back at once|
|tap on the score, also that of a drill|the pause menu|

The two buttons lie on an arc around the left thumb (a middle, a radius and an angle for each) and do not block the stick. A finger that comes down on one while the stick is in use is the button at once. As the first finger on the left side it becomes the stick when it moves more than 12 points; until then "Full Focus" waits 0.1 s for it to rest, so that a stick never uses the meter by accident. A stick that is drawn across a button does not press it.

Whether somebody can play comes from the game (`host_play.cpp`): the program is in the state of a match, no transition and no replay runs, and the rules are between "before the serve" and "return", or in a drill of the training, there also between two balls. The keyboard and controllers are asked for every 100 ms and only then; one look takes less than half a microsecond. Notifications of the system make the next look come at once. The sizes and times are constants at the beginning of `touch_controls.mm`.

For checks, `TT_TOUCH=1` acts as if nothing were connected and logs what the controls do, and `TT_TOUCH=1,5300,5500` as if a controller were connected from picture 5300 to 5500. `TT_TAPS` lets fingers touch without a person (`touch_script.hpp`), and `TT_SAFE_AREA=59,0,59,21` gives the window on the Mac the margins of an iPhone (left, top, right, bottom).

The renderer needs tables of textures (argument buffers of tier 2). The program for iOS is only compiled so far; a picture needs a device.

## Mouse and trackpad

They work in the menus on the Mac and on an iPad, and do nothing while somebody plays. A click takes the same way as a finger (`touch_menus.mm`), so there is no second list of places.

|Mouse|What it does|
|-|-|
|moves over a line|selects it. Only a real movement counts, so a resting mouse leaves the selection of a controller alone|
|click|accepts the line that is lit, or presses the prompt, arrow or portrait below the pointer|
|wheel, two fingers on a trackpad|the next or last line|
|right button|back, where a prompt for it is seen, but not in a dialog|

On the Mac the pointer hides after two seconds of rest (`pointer_rest.mm`, which knows nothing of the game). It uses `setHiddenUntilMouseMoves:`, which needs no second call to show it again. On an iPad the pointer is left to the system.
