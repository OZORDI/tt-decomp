/**
 * pong_announcer.hpp — the announcer, who calls the score and introduces the players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/random_order.hpp"
#include "rage/audio/aud_control.hpp"

/** 0x24 bytes. The original class name is not known. */
class pongAnnouncer {
public:
    pongAnnouncer();                                                    // @ 0x821B2C98
    ~pongAnnouncer() {  // inlined in the original
        delete m_pControl;
        m_pControl = nullptr;
    }
    pongAnnouncer(const pongAnnouncer&) = delete;
    pongAnnouncer& operator=(const pongAnnouncer&) = delete;

    void SayMatchIntroduction();                                        // @ 0x821B2DA8
    void SayGameWon(int32_t player, bool isMatch, bool isMatchSilent);  // @ 0x821B2FA8
    void SayTournamentResult();                                         // @ 0x821B3118
    void SayBeforeServe(int32_t player, bool sayServer);                // @ 0x821B3240
    void SayPoint(int32_t player);                                      // @ 0x821B3718
    void SayScore(int32_t player);                                      // @ 0x821B3810
    void SayBoredom(int32_t cue);                                       // @ 0x821B39A8
    void Stop();                                                        // @ 0x821B3A10
    bool IsBusy() const;                                                // @ 0x821B3A70

    bool Play(const char* pCue);                                        // @ 0x821B3AE0
    void Update();                                                      // inlined in the original
    bool PlayEntry(rage::audBankEntry* pEntry);                         // @ 0x821B3B68

    aRandomizer         m_boredomCues;            // +0x00
    rage::audControl*   m_pControl;               // +0x14
    rage::audBankEntry* m_pPendingEntry = nullptr;  // +0x18  plays after m_delay
    float               m_delay = 0.0f;           // +0x1C  seconds
    bool                m_hasSaidScore = false;   // +0x20  since the last SayBeforeServe
    bool                m_hasSaidBothScores = false;  // +0x21  the same from the view of the other player
    bool                m_hasSaidDeuce = false;   // +0x22  in the current game
};
