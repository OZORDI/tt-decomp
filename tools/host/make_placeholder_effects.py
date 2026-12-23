#!/usr/bin/env python3
"""make_placeholder_effects.py GAME_FOLDER

Writes placeholder effects for the host build, so that the program can be started without the files of the game. They
have no shaders: with them nothing is ever drawn. See src/platform/fxl.cpp for their format. Existing files are kept.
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


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    folder = os.path.join(sys.argv[1], "assets", "tune", "shaders", "lib", "fxl_final")
    os.makedirs(folder, exist_ok=True)
    for name, text in EFFECTS.items():
        path = os.path.join(folder, name + ".fxc")
        if os.path.exists(path):
            print("kept", path)
            continue
        lines = ["TT-HOST-PLACEHOLDER-EFFECT"]
        lines += ["shared " + line for line in SHARED if line]
        lines += [line for line in text.split("\n") if line]
        with open(path, "w", newline="\n") as file:
            file.write("\n".join(lines) + "\nend\n\0")
        print("wrote", path)


if __name__ == "__main__":
    main()
