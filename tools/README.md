# Tools

Nothing here belongs to the game itself, and nothing that was taken out of the game may be put here.

| Folder or file | What it is for |
|-|-|
| `assets/` | converts the files of the game for macOS and iOS, once, before the game runs. Start with its README |
| `assets/shaders/` | the changes to the shader translator as a patch, and the first scripts that took single shaders apart |
| `XenosRecomp/` | translates the shaders of the console to Metal; an open-source program (MIT license) with changes for this game. See `docs/apple/SHADERS.md` |
| `host/` | small files that stand in for those of the game, for a start without them, and a test of the rounding |
| `mcp-decomp/` | gives the information about the original program to the agents that decompile it |
| `gen_headers_v3.py` | made the first headers out of the names of the classes |

All files of the game, converted for macOS, from the folder of the project:

```bash
python3 -m tools.assets.convert
python3 -m tools.assets.movies
python3 -m tools.assets.shader_library
```

The sounds need no conversion: the game reads its own sound banks and decodes them while they play.
