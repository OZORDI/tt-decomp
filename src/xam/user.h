/**
 * user.h - where the saved games of a player are
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stdint.h>

/** Name of the folder for the content of a user who is signed in. It is another one for each account. */
void User_GetFolderName(uint32_t user, char (*name)[24]);
