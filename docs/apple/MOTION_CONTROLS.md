# Motion Controls on macOS and iOS

Game Options has a line "Motion Controls", in the main menu below Vibration and in the pause menu at the end. It is off at first. When it is on, a flick of the controller in a match does what the same flick of the right stick does:

|Flick of the controller|Spin|
|-|-|
|up|topspin|
|down|backspin|
|left|leftspin|
|right|rightspin|

Both a turn of the wrist and a quick push count. The direction stays held until the controller comes back, for 0.2 to 0.7 seconds, so a longer flick gives more spin. Buttons and sticks work as before, and the right stick goes first. The setting is in `saved/controls.txt` and counts for all controllers. Restore Defaults switches it off in the main menu; the one of the pause menu leaves it. `TT_MOTION=1` switches it on for one run.

The main menu can draw ten lines on a page and Game Options now has eleven, so the last one, Points per Serve, comes up when the selection goes on below the tenth line or above the first one.

## Apple's interface

[GCMotion](https://developer.apple.com/documentation/gamecontroller/gcmotion) of the GameController framework, the same on macOS 11 and iOS 14 or newer. It needs no permission and no key in `Info.plist` in the documentation or the headers.

- `sensorsRequireManualActivation` tells whether the program has to set `sensorsActive`. Apple recommends that only while the sensors are needed, because they use up the battery, so they are on only while a match runs.
- `acceleration` is used and not `userAcceleration`: `hasGravityAndUserAcceleration` is NO for some controllers. It contains gravity, points down at rest and is in g; what the hand adds has the opposite sign.
- `rotationRate` is in radians per second by the right hand rule.
- Axes: x to the right, y away from the player, z up out of the face of the controller, as Apple describes them for [GCDualSenseGamepad](https://developer.apple.com/documentation/gamecontroller/gcdualsensegamepad).

A controller without sensors has no `motion`. Drivers that imitate a controller can leave its numbers at 0; after three seconds of a match the log then says "sends no movement".

## Files

|File|For|
|-|-|
|`src/platform/apple/flick_detector.cpp`|finds the flicks, without any Apple framework|
|`src/platform/apple/host_input.mm`|reads the sensors and moves the right stick|
|`src/platform/apple/motion_controls.cpp`|the setting|
|`src/platform/apple/controls_page.cpp`|the line in the two menus|
