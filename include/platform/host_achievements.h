/**
 * host_achievements.h - the achievements of the game in the host's own game service
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. On Apple's systems the service is Game Center, which is used for nothing else
 * (src/platform/apple/host_achievements.mm); other hosts have none (src/platform/desktop/host_achievements.c). See
 * docs/ACHIEVEMENTS.md. All functions may be called from any thread, and none of them waits.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Early; calls after the first do nothing. The service may show the player its own sign-in as soon as there is a window.
 *  The game goes on in the same way whether he signs in or not. */
void HostAchievements_Start(void);

/** The player has earned these; `ids` are those of the title on Xbox Live. They may be named again at any time. What cannot
 *  be sent now is stored and sent later, after another start too. */
void HostAchievements_Unlock(const uint32_t* ids, uint32_t count);

/** Opens the service's page of achievements over the game. False, and nothing is shown, if nobody is signed in. */
bool HostAchievements_ShowUI(void);

#ifdef __cplusplus
}
#endif
