/**
 * hud_live.hpp — what the display of a match shows about an online tournament
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/pong_context.hpp"

class hudHUD;
namespace rage {
class swfCONTEXT;
}

/** [vtable @ 0x82078FD4], 0x56C bytes. Writes the results of the other matches into the movie of hudHUD. */
class pongHUDLive : public pongMessageSink {
public:
    enum { MAX_GAMES = 8, PLAYER_COUNT = 2, NAME_SIZE = 0x20 };

    pongHUDLive() { RegisterMessageSink(this); }            // expanded inline in the original
    void Process(const pongMessage*) override {}          // [1]

    /** To be called once per frame. The movie must not be drawn meanwhile. @ 0x82421330 */
    void Update(hudHUD* hud);
    /** For a new match. Expanded inline in the original. */
    void Reset() { m_isSpectating = 0; }

private:
    void SendResults(int round);        // @ 0x82421470
    void UpdateTournament();            // @ 0x82421958

    uint8_t m_reservedBeforeNames[0x340];               // +0x004  purpose unknown
    char m_names[MAX_GAMES][PLAYER_COUNT][NAME_SIZE];   // +0x344  the movie keeps pointers to them
    uint8_t m_reservedAfterNames[0x20];                 // +0x544  purpose unknown
    rage::swfCONTEXT* m_pMovie = nullptr;               // +0x564  only set during Update
    int32_t m_isSpectating = 0;                         // +0x568
};

/** Which players of the round can be watched. The name is ours. */
struct WatchList {
    enum { MAX_PLAYERS = 16 };

    void Update(rage::swfCONTEXT* movie);   // @ 0x82312320
    int FindLocalMatch() const;             // @ 0x82312618
    /** Whether there is a match to watch. Expanded inline in the original. */
    bool CanWatch() const {
        for (bool canBeWatched : m_canBeWatched) {
            if (canBeWatched) {
                return true;
            }
        }
        return false;
    }

    int32_t m_playerCount;                  // +0x00
    int32_t m_players[MAX_PLAYERS];         // +0x04  two for each match
    bool m_canBeWatched[MAX_PLAYERS];       // +0x44
};
extern WatchList g_watchList;               // @ 0x8262F5F8
