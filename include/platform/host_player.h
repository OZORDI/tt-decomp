/**
 * host_player.h - the account of the host's own game service
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. On Apple's systems the service is Game Center (src/platform/apple/host_player.mm), other
 * hosts have none (src/platform/desktop/host_player.c). src/xam/user.c makes the console's users of it. All functions
 * may be called from any thread.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { kHostPlayerNameSize = 16 };      /* a gamertag has 15 characters */

typedef struct hostPlayer {
    uint64_t m_accountHash;             /* always the same for an account; its id cannot be read from it */
    bool m_canPlayOnline;               /* false if a parent or the system forbids matches */
    bool m_canTalk;
    char m_name[kHostPlayerNameSize];   /* letters, digits and spaces only; empty if nothing of the name is left */
} hostPlayer;

/** Once, early. The service may need the player to answer; `mayAsk` lets it do so without waiting for ShowSignIn. */
void hostPlayer_Start(bool mayAsk);

/** Another number each time that the account, its rights or its name have changed. Starts at 0. */
uint32_t hostPlayer_GetChangeCount(void);
/** False if nobody is signed in to the service. */
bool hostPlayer_Get(hostPlayer* player);

/** Lets the player sign in. False if the service cannot be used, then nothing is shown. */
bool hostPlayer_ShowSignIn(void);
/** True while the player is asked. Never stays true if the service does not answer. */
bool hostPlayer_IsAsking(void);

#ifdef __cplusplus
}
#endif
