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
    # The code sets most of these textures and vectors without asking whether they are there.
    "pong_postfx": """
texture FullResMap
texture RenderMap
texture RenderMapLinear
texture DepthMap
texture ToneMap
texture AdaptedLuminanceMap
float4 TexelSize
float4 ColorCorrect
float4 ConstAdd
float4 DOF_PARAMS
float4 DOF_PROJ
float4 FOG_PARAMS
float4 FOG_COLOR
""" + "\n".join("technique " + name for name in """
CrossFade GaussianBlur OnlyColorFilters CopyRT ScaledCopyRT Exposure DownSampleRT SampleAverageLuminance
ReSampleAverageLuminance ReSampleAverageLuminanceExp CalculateAdaptedLuminance GaussX GaussY BrightPass ToneMap
ToneMapSepia ToneMapAntiAlias ToneMapRadialBlur DownSampleDepth4RT DownSampleDepth2RT DownSampleDepthAndBloom2RT
DOFGaussianBlur DepthCopy DepthMask CrossBlend FBRestore ToneMapDOF DOFAlone DOFAndBloom DebugDOFAndBloom StencilSet
KawaseScaleBuffer KawaseBloom KawaseBloomFinal KawaseScreenblit
""".split()),
}
EFFECTS["pong_motionblur"] = "texture FrameBufferTex\nfloat blurScale\ntechnique draw"
# Without parameters of its own: the code does not set what it did not find.
for name in ["pong_shadowdepth", "pong_shadowmap", "pong_itztrail", "pong_lightshaft", "rage_bink",
             "rmptx"]:
    EFFECTS[name] = "technique draw"

# The drawing order in pong_draw_bucket.cpp has this many buckets. Which of them the game calls "UI" and "Effects" is not
# known here: the two positions are arbitrary.
BUCKETS = ["PLACEHOLDER%d" % i for i in range(23)]
BUCKETS[19] = "UI"
BUCKETS[13] = "Effects"

# The code asks for the first and the last by name, and starts with number 4.
LEVELS = ["frontend", "placeholder1", "placeholder2", "placeholder3", "lvl_training"]

# Path in assets: contents
# The sizes of the buffers for resource files, in MB, only need to hold our stand-ins.
SCENE_NODES = ["pongCameraMgr", "plrPropMgr", "plrPlayerMgr", "fxSpecialFx", "fxAmbientMgr",
               "pongInlineCinematics", "pongCSReplayDirector"]
# The nodes with a physics object need a name, and a shape file of that name in the folder bound.
LEVEL_NODE = '  <lvlLevelMgr LevelBufferSize="1.0" FELvlBufferSize="1.0" TableBufferSize="1.0" />\n'
BALL_NODE = '  <gmBallNode name="placeholder_ball" />\n'
CHARACTER = """  <gdCharData TournamentLevel="lvl_training" ArenaLevel="lvl_training" HomeLevel="lvl_training">
    <gdCrData%s PaddleAssetName="NAME" FEIdleAnim="NAME" FEReadyAnim="NAME" CVIdleAnim="NAME" />
    <gdPlyrAttr />
    <powerZoneAttr>
%s    </powerZoneAttr>
    <gdAudData />
    <gdCharEmoFactors />
    <gdCharSweatFactors />
    <gdCharIntensityFactors />
  </gdCharData>
""" % ("".join(' ModelNameLod%d%s="NAME"' % (lod, "Var%d" % (i + 1)) for lod in range(2) for i in range(5)),
       "      <powerZoneData />\n" * 4)
TEXTS = {
    "versions.xml": "<assetVersions>\n</assetVersions>\n",
    "versions_char.xml": "<assetVersionsChar>\n</assetVersionsChar>\n",
    # Without this file a folder stays on the stack, as in the original
    "tune/intensity/intensity.tune": "\n",
    # Some effects are only found because they are in this list.
    "tune/shaders/lib/preload.list": "".join(name + ".fx\n" for name in EFFECTS if name != "rage_im"),
    "level/levels.xml": "<gdLevelDataRoot>\n" + "".join(
        '  <gdLevelData LevelName="%s" FriendlyName="PLACEHOLDER" TableName="placeholder" JudgeName="placeholder"%s />\n' %
        (name, ' IsSelectable="true"' if name.startswith("placeholder") else "") for name in LEVELS) + "</gdLevelDataRoot>\n",
    # No tiers. The code takes the first element for this class without a check.
    "tune/tourney/ladder_common_data.xml": "<gdLadderCommonData>\n</gdLadderCommonData>\n",
    # The code needs one element of these classes. They have no attributes, so their values are those of the code.
    "tune/stats/list.xml": "<root>\n<List />\n</root>\n",
    "tune/stats/stats.xml": "<root>\n<Thresholds />\n</root>\n",
    # One node of each class that has a global pointer. Which nodes the real file has, and their order, is not known.
    "scenegraph.xml": "<sgNode>\n" + "".join("  <%s />\n" % name for name in SCENE_NODES) + LEVEL_NODE + BALL_NODE + "</sgNode>\n",
    # A sphere with the radius of a table tennis ball in metres. The code skips the word before the number. No material.
    "bound/placeholder_ball.bnd": "version: 1.10\ntype: SPHERE\nradius: 0.02\n",
    # Board and net with the measures of the rules of the sport in metres, with the origin on the floor. The thickness of
    # both is a guess. No material.
    "bound/tabletop.bnd": "version: 1.10\ntype: COMPOSITE\nNumBounds: 2\n"
                          "bound: 0\nversion: 1.10\ntype: BOX\nsize: 1.525 0.03 2.74\nposition: 0 0.745 0\n"
                          "bound: 1\nversion: 1.10\ntype: BOX\nsize: 1.83 0.1525 0.01\nposition: 0 0.83625 0\n",
    # The rules of the sport let a ball that falls from 30 cm jump about 23 cm high. The ball and the table have the same
    # material here, and the game multiplies the two values: 0.936 * 0.936 = sqrt(23 / 30). The friction is the code's.
    "tune/materials/materials.list": "default\n",
    "tune/materials/default.mtl": "mtl default {\n\telasticity: 0.936\n\tfriction: 0.5\n}\n",
    # The sets that the code asks for. Their only shot does not exist, which the game reports and leaves the camera alone.
    "tune/camera/shots.xml": "<root>\n" + "".join(
        '  <gdShotSet Name="%s">\n    <gdShotName Name="placeholder" />\n  </gdShotSet>\n' % name
        for name in ("Frontend", "OnePlayer", "TwoPlayer", "Replay", "CutScene")) + "</root>\n",
    "tune/settings/bucket.cfg": "BucketCount: %d\nDefaultBucket: 0\n" % len(BUCKETS) + "".join(
        "DrawBucket: %s {\n  BucketSize: 64\n}\n" % name for name in BUCKETS),
    # Characters with the values that the code gives them when the file says nothing. They have no models. The code has
    # lists for eleven, and starts with numbers 4 and 3.
    "characters/characters.xml": "<root>\n  <gdPlyrLimits />\n" + "".join(CHARACTER.replace("NAME", "placeholder%d" % i)
                                                                          for i in range(11)) + "</root>\n",
    # The paddles that the characters name. There are no files for them, so nobody holds one.
    "props/props.xml": "<root>\n" + "".join('  <gdPropData AssetName="placeholder%d" EntityName="placeholder%d" />\n' % (i, i)
                                            for i in range(11)) + "</root>\n",
    # One empty group of each type, see kGroupTypeNames
    "tune/unlockables/unlockables.xml": "<root>\n" + "".join('  <UnlockGroup Type="%s" />\n' % name for name in
        ['GROUP_CHARACTERS', 'GROUP_LEVELS', 'GROUP_OUTFITS', 'GROUP_VIEWER', 'GROUP_GAME_MODES', 'GROUP_TRAINING_DRILLS', 'GROUP_ACHIEVEMENTS']) + "</root>\n",
}

# Files of data without any entry
EMPTY = [
    "tune/credits/credits.xml",
    "tune/credits/fonts.xml",
    "tune/helptips/helptips.xml",
    "tune/dialogs/dialogs_en.xml",
    "tune/charviewer/settings.xml",
    "tune/frontend/settings.xml",
    "tune/unlockables/rules.xml",
    "tune/camera/clips.xml",
    "anim/motionrange.xml",
    "anim/ballfudge.xml",
    "tune/input/vibration.xml",
]
EMPTY += ["tune/level/%s_light_shafts.xml" % name for name in LEVELS]

# Flash movies, see src/platform/resource_files.cpp
MOVIES = ["boot", "LadderLoad", "trainingLoad", "legals", "leaderboard", "list", "TrainingMode", "pongUI_001", "controller", "unlockable",
          "Pong_HUD_001", "charviewer", "shell", "credits", "TrainingHUD", "Pong_Popups_001", "pongPause_001"]
# The arrays that the game reads or fills in any of the movies; [] is an array of arrays
MOVIE_ARRAYS = """
BEST_TOURNEY GLOBAL_CHARACTER GLOBAL_CHARACTER_FADEIN GLOBAL_CHARACTER_LOCKED GLOBAL_CHARACTER_VISIBLE
GLOBAL_CHAR_LOADING GLOBAL_CHAR_SELECT GLOBAL_CONTROLLER GLOBAL_CONTROLLERS_CONNECTED GLOBAL_LEVEL_IDS
GLOBAL_LEVEL_SELECT_LOCKED GLOBAL_OUTFIT_SELECT Gamertags LIGHT_RING LIST_CONTROLLER[] LIST_DESCRIPTION NEXT_ITEM
NEXT_PAGE audioOptions charNames characterStats[] circuitLevel dataRank dataTitleLong finalGames flagList gameOptions
gameSelection iButtonActive iButtonPressed iMatchScores matchup_portraits matchup_position portraits positionA positionB
sPlayerNames spectatorJoinFlag standings_losses standings_portraits standings_rank standings_ties standings_wins t_labels
tourneyGame_matchups tourneyGame_names tourneyGame_standings data0 data1 data2 data3 data4 data5 data6 data7
Gamertag1 Gamertag2 CTRL_CFG_SCRN controllers[] GLOBAL_CHARACTER_IDS GLOBAL_CHARACTER_SELECT_LOCKED
GLOBAL_VARIANT_STATES_0 GLOBAL_VARIANT_STATES_1 GLOBAL_VARIANT_COLORS_0 GLOBAL_VARIANT_COLORS_1 audioSelection
LIST_iPAUSE_MAIN[] LIST_MAIN[] LIST_MEDALS[] tourneyGame_scores tourneyGame_scores0 cells[]
LIST_JESPER LIST_JUERGEN LIST_KUMI LIST_HALEY LIST_LIU_PING LIST_LUC LIST_SOLAYMAN LIST_KARMEN LIST_JUNG_SOO
LIST_MARK LIST_CASSIDY
""".split()


# What the movie of the menu says when a player has chosen a match. The stand-in says it at once, with --start-match.
START_MATCH = ["GLOBAL_START_GAME=1"]


# Numbers that the game reads from the movies of the loading screens without asking whether they are there: no panel is
# open and no tip is wanted. The others say that the player wants to go on and that the movie is at its end.
LOADING_NUMBERS = ["current_info_state=0", "tip_action=0", "ReadyToContinue=1", "StartUnLoadMovie=1", "loadTransitionDone=1"]


# The sound engine asks for an effect by its number and does not notice if there is none: two of the kind Delay and six of the
# kind Biquad, after a mastering effect and a global one. The other settings of the sound are 0, but for the number of songs:
# the game sometimes leaves out song 1 and then looks for another one until it finds it.
SOUND_EFFECTS = ["Delay"] * 2 + ["Biquad"] * 6
SOUND_SETTINGS = [2] + [0] * 7 + [0] + list(range(len(SOUND_EFFECTS)))


def get_files(starts_match=False):
    files = dict(TEXTS)
    files["audio/effects.list"] = "\n".join(["MASTER 0", "GLOBAL none", "COUNT %d" % len(SOUND_EFFECTS)]
                                            + ["EFFECT " + name for name in SOUND_EFFECTS]) + "\n"
    files["tune/audio/global.data"] = "".join("VALUE %d\n" % value for value in SOUND_SETTINGS + [0] * 300)
    files.update((name, "<root>\n</root>\n") for name in EMPTY)
    files.update(("resource/flash/%s.xeck" % name, "TT-HOST-PLACEHOLDER-MOVIE".ljust(31) + "\n" + "\n".join(MOVIE_ARRAYS) + "\n")
                 for name in MOVIES)
    # Levels without parts, see src/platform/stand_in_objects.cpp
    files.update(("resource/level/%s.xeck" % name, "TT-HOST-OBJECT level\n") for name in LEVELS)
    # Portraits without pictures
    files.update(("resource/portraits/characters/placeholder%d.xeck" % i, "TT-HOST-OBJECT portrait\n") for i in range(11))
    files.update(("resource/portraits/levels/%s.xeck" % name, "TT-HOST-OBJECT portrait\n") for name in LEVELS)
    for name in ("LadderLoad", "trainingLoad"):
        files["resource/flash/%s.xeck" % name] += "\n".join(LOADING_NUMBERS) + "\n"
    if starts_match:
        files["resource/flash/pongUI_001.xeck"] += "\n".join(START_MATCH) + "\n"
    for name, text in EFFECTS.items():
        lines = ["TT-HOST-PLACEHOLDER-EFFECT"]
        lines += ["shared " + line for line in SHARED if line]
        lines += [line for line in text.split("\n") if line]
        files["tune/shaders/lib/fxl_final/%s.fxc" % name] = "\n".join(lines) + "\nend\n\0"
    return files


def main():
    arguments = [argument for argument in sys.argv[1:] if argument != "--start-match"]
    if len(arguments) != 1:
        sys.exit(__doc__)
    for name, text in sorted(get_files("--start-match" in sys.argv).items()):
        path = os.path.join(arguments[0], "assets", *name.split("/"))
        if os.path.exists(path):
            print("kept", path)
            continue
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="\n") as file:
            file.write(text)
        print("wrote", path)


if __name__ == "__main__":
    main()
