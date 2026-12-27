/**
 * host_installer.c - no installer on this platform yet: TT_GAME_PATH names the folder with the files of the disc
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The parts that read the disc and convert it are ready for this platform (src/installer).
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_installer.h"

void hostInstaller_Run(void) {}

#endif /* TT_PLATFORM_DESKTOP */
