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
    void OnMessage(const pongMessage*) override {}          // [1]

    /** To be called once per frame. The movie must not be drawn meanwhile. @ 0x82421330 */
    void Update(hudHUD* hud);
    /** For a new match. Expanded inline in the original. */
    void Reset() { m_isSpectating = 0; }

private:
    void SendResults(int round);        // @ 0x82421470
    void UpdateTournament();            // @ 0x82421958

    uint8_t m_unk004[0x340];                            // +0x004
    char m_names[MAX_GAMES][PLAYER_COUNT][NAME_SIZE];   // +0x344  the movie keeps pointers to them
    uint8_t m_unk544[0x20];                             // +0x544
    rage::swfCONTEXT* m_pMovie = nullptr;               // +0x564  only set during Update
    int32_t m_isSpectating = 0;                         // +0x568
};
