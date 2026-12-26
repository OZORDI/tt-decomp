# Achievements

The game awards its 29 achievements (1000 points) itself. On macOS and iOS they can also appear in Game Center, which is used for nothing else. The rest of the program knows only `include/platform/host_achievements.h`:

|Function|What it does|
|-|-|
|`HostAchievements_Start`|asks Game Center who is signed in. It may show its own sign-in once; the game does not wait for the answer|
|`HostAchievements_Unlock`|reports achievements as complete, with the banner of Game Center|
|`HostAchievements_ShowUI`|opens Game Center's page of achievements; false if nobody is signed in|

|File|Content|
|-|-|
|`src/platform/apple/host_achievements.mm`|all calls of GameKit, on the main thread|
|`src/platform/apple/achievement_queue.cpp`|what has not been sent yet, without GameKit|
|`src/platform/apple/achievement_list.inc`|the list: number, key, points, texts|
|`src/platform/desktop/host_achievements.c`|other systems: nothing, on purpose|

## What happens to an achievement

- It is first written to `unsent_achievements.txt` beside the saved games, and leaves the file when Game Center has accepted it. So it survives a start without a network, without a player or without Game Center.
- After an error it is sent again after 30 seconds, then after twice the time, up to half an hour; also when a player signs in, and at the next start.
- When a player signs in, the game first asks Game Center which achievements he has. Only the others are sent, also those that he earned on another computer or before Game Center was switched on.
- Each one is sent on its own, because GameKit refuses a whole list for one unknown identifier.
- The file belongs to no player: what is earned while nobody is signed in goes to the next one who signs in to Game Center. That is not necessarily the player of the game's profile.
- A program without the entitlement does not call GameKit at all on macOS. On iOS GameKit answers with an error. In both cases the game runs as usual and the file keeps the achievements for a later, signed build. The variable `TT_GAME_CENTER` overrides the check, see [PLATFORMS.md](PLATFORMS.md).

GameKit has a single place for the handler that signs the player in (`authenticateHandler`). No other file may set it.

## Identifiers

The identifier is the bundle identifier with `_` for `-`, a dot and the key of the list: `local.table-tennis` gives `local.table_tennis.graduate`. App Store Connect asks for alphanumeric identifiers of at most 100 characters, and they can never be changed. So choose `TT_APPLE_BUNDLE_ID` first, and leave the keys alone afterwards.

Apple allows 100 points for one achievement and 1000 for all ([reference](https://developer.apple.com/help/app-store-connect/reference/game-center/achievements/)). The game's own points fit without a change: the highest are 100 (The Hall of Famer, The G.O.A.T.), the sum is 1000.

## Setting them up in App Store Connect

Needs the paid membership and the app record, see "Switching it on" in [PLATFORMS.md](PLATFORMS.md). This prints everything that has to be typed in, and sends nothing:

```bash
python3 -m tools.achievements.app_store_connect --bundle-id BUNDLE
python3 -m tools.achievements.app_store_connect --bundle-id BUNDLE --format csv > achievements.csv
```

App Store Connect also wants a picture for each one (1024 x 1024). They have to be your own; none are in this repository. No achievement is marked as hidden. That is a choice of this project, the game's own marks have not been looked up.

There is no GameKit configuration file (`.gamekit`) for tests in Xcode: Apple does not describe its format, so it should be made in Xcode itself.

## Test

Checks the list, the queue and its file with a pretended Game Center:

```bash
cmake --build BUILD_FOLDER --target test_achievements
BUILD_FOLDER/test_achievements SOME_FOLDER
```

`test_achievements --list` prints the identifiers that the program uses.

Not tried, because it needs the membership: a real sign-in, a real report with its banner, and the page of achievements.
