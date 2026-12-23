#!/usr/bin/env python3
"""make_placeholder_files.py GAME_FOLDER

Writes placeholder files for the host build into GAME_FOLDER/assets, so that the program can be started without the files
of the game. They are NOT files of the game and hold nothing of it: the lists in them are empty and the numbers 0, only
what the code needs to get past the loading of a file. The effects have no shaders, see src/platform/fxl.cpp; with them
nothing is ever drawn. Existing files are kept.
"""

import os
import sys

# The names that the game looks up, see grcEffect::LookupVar, LookupGlobalVar and LookupTechnique.
SHARED = """
matrix World
matrix WorldInverseTranspose
matrix WorldView
matrix WorldViewProjection
matrix ViewInverse
""".split("\n")

# Name in tune/shaders/lib: parameters and techniques
EFFECTS = {
    "rage_im": """
texture DiffuseTex
technique draw
technique unlit_draw
technique drawskinned
technique unlit_drawskinned
technique drawblit
""",
}

# Path in assets: contents
TEXTS = {
    "versions.xml": "<assetVersions>\n</assetVersions>\n",
    "versions_char.xml": "<assetVersionsChar>\n</assetVersionsChar>\n",
    # The two levels that the code asks for by name
    "level/levels.xml": '''<gdLevelDataRoot>
  <gdLevelData LevelName="frontend" FriendlyName="PLACEHOLDER" TableName="placeholder" JudgeName="placeholder" />
  <gdLevelData LevelName="lvl_training" FriendlyName="PLACEHOLDER" TableName="placeholder" JudgeName="placeholder" />
</gdLevelDataRoot>
''',
    "tune/level/frontend_light_shafts.xml": "<root>\n</root>\n",
    "tune/level/lvl_training_light_shafts.xml": "<root>\n</root>\n",
}


def get_files():
    files = dict(TEXTS)
    for name, text in EFFECTS.items():
        lines = ["TT-HOST-PLACEHOLDER-EFFECT"]
        lines += ["shared " + line for line in SHARED if line]
        lines += [line for line in text.split("\n") if line]
        files["tune/shaders/lib/fxl_final/%s.fxc" % name] = "\n".join(lines) + "\nend\n\0"
    return files


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for name, text in sorted(get_files().items()):
        path = os.path.join(sys.argv[1], "assets", *name.split("/"))
        if os.path.exists(path):
            print("kept", path)
            continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="\n") as file:
            file.write(text)
        print("wrote", path)


if __name__ == "__main__":
    main()
