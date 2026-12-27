/**
 * app_files.hpp — where the files of the app are
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

/** The folder with the converted archives; the shaders and movies are beside it. TT_CONVERTED_PATH goes first. */
const char* appFiles_GetConvertedFolder();
/** The folder that the installer fills, "" if this start uses other files: those of the project, or of an app that brings
 *  its own. */
const char* appFiles_GetInstallFolder();
/** The folder into which the player puts changed files of the game, "" without an install folder. */
const char* appFiles_GetModsFolder();
