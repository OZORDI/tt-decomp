/**
 * host_player.c - a host without a game service: only the local player
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_player.h"

void hostPlayer_Start(bool mayAsk)
{
    (void)mayAsk;
}

uint32_t hostPlayer_GetChangeCount(void)
{
    return 0;
}

bool hostPlayer_Get(hostPlayer* player)
{
    (void)player;
    return false;
}

bool hostPlayer_ShowSignIn(void)
{
    return false;
}

bool hostPlayer_IsAsking(void)
{
    return false;
}

#endif
