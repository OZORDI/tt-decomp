# Motion Controls on macOS and iOS

Game Options has a line "Motion Controls", in the main menu below Vibration and in the pause menu at the end. It is off at first. When it is on, a flick of the controller in a match does what the same flick of the right stick does:

|Flick of the controller|Spin|
|-|-|
|up|topspin|
|down|backspin|
|left|leftspin|
|right|rightspin|

Both a turn of the wrist and a quick push count, however the controller is held. A flick of the wrist by about 30 degrees is enough, and drawing the wrist back before it is not: 4.2 radians per second or 2.2 g make a flick, or a part of each, and a movement that still gets faster counts 15 ms ahead. The direction stays held until the controller comes back, for 0.2 to 0.7 seconds, so a longer flick gives more spin. A backswing can be taken for the flick itself; when a movement that is 1.3 times as fast follows in another direction within half a second, that one takes its place. Buttons and sticks work as before, and the right stick goes first. The setting is in `saved/controls.txt` and counts for all controllers. Restore Defaults switches it off in the main menu; the one of the pause menu leaves it. `TT_MOTION=1` switches it on for one run.

The main menu can draw ten lines on a page and Game Options now has eleven, so the last one, Points per Serve, comes up when the selection goes on below the tenth line or above the first one.

## From the hand to the screen

|Part of the way|How long|What the program does|
|-|-|-|
|controller to Mac|a Joy-Con 2 sends every 30 ms over Bluetooth|nothing; GameController hands a reading on in less than 1 ms|
|reading to flick|with the first or second reading of a movement|`motion_reader.mm` gives each reading to the detector when it arrives, in a thread of its own with the highest priority|
|flick to swing|the next update|the game waits 50 ms whether a stick comes back, which means a soft shot. For a flick, or a full swipe on the screen, it does not (`hostMotion_IsFlick`)|
|update to picture|the updates, the drawing and the graphics chip once each|`host_latency.cpp` waits before the controllers are read, so that a picture does not wait behind two others. This helps buttons and sticks as well|

`TT_LATENCY=1` writes to the log how old the input is when its picture is handed to the screen, `TT_LATENCY=0` does the same without the waiting.

## Apple's interface

[GCMotion](https://developer.apple.com/documentation/gamecontroller/gcmotion) of the GameController framework, the same on macOS 11 and iOS 14 or newer. It needs no permission and no key in `Info.plist` in the documentation or the headers.

- `sensorsRequireManualActivation` tells whether the program has to set `sensorsActive`. Apple recommends that only while the sensors are needed, because they use up the battery, so they are on only while a match runs.
- `acceleration` is used and not `userAcceleration`: `hasGravityAndUserAcceleration` is NO for some controllers. It contains gravity, points down at rest and is in g; what the hand adds has the opposite sign.
- `rotationRate` is in radians per second by the right hand rule.
- `valueChangedHandler` gets every reading. It comes in the controller's `handlerQueue`, which is the main one at first.
- Axes: x to the right, y away from the player, z up out of the face of the controller, as Apple describes them for [GCDualSenseGamepad](https://developer.apple.com/documentation/gamecontroller/gcdualsensegamepad).

A controller without sensors has no `motion`. Drivers that imitate a controller can leave its numbers at 0; after three seconds of a match the log then says "sends no movement".

## Files

|File|For|
|-|-|
|`src/platform/apple/flick_detector.cpp`|finds the flicks, without any Apple framework|
|`src/platform/apple/motion_reader.mm`|reads the sensors|
|`src/platform/apple/host_input.mm`|moves the right stick|
|`src/platform/apple/motion_controls.cpp`|the setting|
|`src/platform/apple/controls_page.cpp`|the line in the two menus|
