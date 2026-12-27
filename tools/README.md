# Tools

Nothing here belongs to the game itself, and nothing that was taken out of the game may be put here.

| Folder or file | What it is for |
|-|-|
| `achievements/` | the table for setting up the achievements in App Store Connect, and a test of their queue. See `docs/ACHIEVEMENTS.md` |
| `assets/` | converts the files of the game for macOS and iOS, for developers; the program has its own installer. Also builds FFmpeg. Start with its README |
| `assets/shaders/` | the changes to the shader translator as a patch, and the first scripts that took single shaders apart |
| `XenosRecomp/` | translates the shaders of the console to Metal; an open-source program (MIT license) with changes for this game. See `docs/apple/SHADERS.md` |
| `tt-server/` | a server for the online features of the game, in the place of Xbox Live. See its README and `docs/ONLINE.md` |
| `host/` | small files that stand in for those of the game, for a start without them, and a test of the rounding |

All files of the game, converted for macOS, from the folder of the project:

```bash
python3 -m tools.assets.convert
python3 -m tools.assets.movies
python3 -m tools.assets.shader_library
```

The sounds need no conversion: the game reads its own sound banks and decodes them while they play.
