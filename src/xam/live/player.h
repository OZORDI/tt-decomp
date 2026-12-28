/**
 * player.h - the player's account on the online service, for the parts of the system that are in C
 * Rockstar Presents Table Tennis
 *
 * The service is a server that runs tools/tt-server; see docs/ONLINE.md. Without one there is only the local player of
 * src/xam/user.c. All functions may be called from any thread, and only livePlayer_Leave waits for the server.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { kLiveNameSize = 16 };            /* a gamertag has 15 characters */

typedef struct livePlayer {
    uint64_t m_xuid;
    bool m_isOnline;                    /* false while the server cannot be reached; he keeps his saved games then */
    char m_name[kLiveNameSize];
} livePlayer;

/** Once, early. Connects in the background if the player has signed in before. */
void livePlayer_Start(void);

/** Tells the server at the end of the program that the player has gone. Takes a second at most. */
void livePlayer_Leave(void);

/** Another number each time that the account or its connection has changed. Starts at 0. */
uint32_t livePlayer_GetChangeCount(void);
/** False if there is no account. */
bool livePlayer_Get(livePlayer* player);

/** Lets the player sign in. False if there is no screen for that, then nothing is shown. */
bool livePlayer_ShowSignIn(void);
/** True while the player is asked. */
bool livePlayer_IsAsking(void);
/** Opens a page of the server in the browser, about a player if `xuid` is not 0. False if nobody is online. */
bool livePlayer_ShowPage(const char* tab, uint64_t xuid);

/** What the service has told. The numbers count up from 0. */
typedef enum liveNews { LIVE_NEWS_FRIENDS, LIVE_NEWS_MUTES, LIVE_NEWS_INVITE, LIVE_NEWS_COUNT } liveNews;
uint32_t livePlayer_GetNewsCount(liveNews news);

/** So that other consoles can read them. Nothing happens if nobody is online. */
void livePlayer_SendSettings(const uint32_t* ids, const int32_t* values, uint32_t count);
void livePlayer_SendAchievements(const uint32_t* ids, uint32_t count);

#ifdef __cplusplus
}
#endif
