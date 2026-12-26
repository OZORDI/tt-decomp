/**
 * user.h - what a player has on this console
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Name of the folder for the content of a user who is signed in. It is another one for each account. */
void User_GetFolderName(uint32_t user, char (*name)[24]);

/** Stores what a player has achieved. Does nothing if he is not user 0 at the moment. */
void User_AddAchievements(uint64_t xuid, const uint32_t* ids, uint32_t count);
/** Of user 0. Returns how many there are. */
uint32_t User_GetAchievements(uint32_t* ids, uint32_t maxCount);
/** True while a screen of the system is open: then the controllers belong to it. */
bool User_IsScreenOpen(void);

#ifdef __cplusplus
}
#endif
