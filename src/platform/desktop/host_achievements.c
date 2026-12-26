/**
 * host_achievements.c - a host without a game service: achievements stay in the game's own profile
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. These functions do nothing on purpose.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_achievements.h"

void HostAchievements_Start(void)
{
}

void HostAchievements_Unlock(const uint32_t* ids, uint32_t count)
{
    (void)ids;
    (void)count;
}

bool HostAchievements_ShowUI(void)
{
    return false;
}

#endif
