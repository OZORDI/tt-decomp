/**
 * host_installer.h - brings the files of the game onto this computer before the game starts
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/** Returns when the game can start; at once if everything is there. On the thread of the game. */
void hostInstaller_Run(void);

#ifdef __cplusplus
}
#endif
