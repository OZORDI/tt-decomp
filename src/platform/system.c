/**
 * system.c - small functions of the console's system for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces library code, see docs/LIBRARY_CODE.md. The names are those that the callers use.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "platform/host_log.h"

/* src/ui/movie_players.cpp asks for these names. On Apple's systems they are the usual ones of C, elsewhere they are not. */
uint32_t XamOverrideUserMusic(void) __asm__("_XamOverrideUserMusic");
uint32_t XamRestoreUserMusic(void) __asm__("_XamRestoreUserMusic");

/** XamOverrideUserMusic @ 0x82566710 - nobody can play music in the background, so there is nothing to stop. */
uint32_t XamOverrideUserMusic(void) { return 0; }

/** XamRestoreUserMusic @ 0x825667E8 */
uint32_t XamRestoreUserMusic(void) { return 0; }

/** @ 0x82567100 - fails; the caller handles that. */
uint32_t ActivateCustomBanner(void* texture, uint32_t flags)
{
    (void)texture;
    (void)flags;
    HOST_NOT_IMPLEMENTED("the system's picture for a banner");
    return 0x32;    /* ERROR_NOT_SUPPORTED */
}

/** KeGetCurrentProcessType @ 0x82585E9C - 1 is a game, 2 the system. */
int KeGetCurrentProcessType(void) { return 1; }

/** DbgBreakPoint @ 0x82566B70 - without a debugger this ends the program on the console, too. */
void thunk_DbgBreakPoint(void)
{
    fprintf(stderr, "[host] The program has found an error of its own (DbgBreakPoint).\n");
    abort();
}
