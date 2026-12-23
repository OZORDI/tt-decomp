/**
 * gd_char_emotion.hpp — how the players feel, and how much they sweat
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"

/** rage::atSingleton<gdCharEmotionManager>, object at *0x8271A2F0  [vtable @ 0x82059294], 0x34 bytes */
class gdCharEmotionManager : public pongMessageSink {
public:
    enum { PLAYER_COUNT = 2, MAX_EMOTION = 1000 };

    void OnMessage(const pongMessage* message) override;    // [1] @ 0x8240A720

    /** Forgets everything. @ 0x8240A570 */
    void Reset();
    /** Lets the sweat of players who do not swing go. @ 0x8240A600 */
    void Update(float seconds);

    struct Player {
        int32_t m_emotion = 0;          // +0x00  -MAX_EMOTION = furious, MAX_EMOTION = happy
        int32_t m_pointsInARow = 0;     // +0x04
        float m_sweat = 0.0f;           // +0x08  0 to 1
        float m_sweatBeforeReplay = 0.0f;   // +0x0C  a replay shows the recorded sweat
    };

    Player m_players[PLAYER_COUNT];             // +0x04
    float m_restTime[PLAYER_COUNT] = {};        // +0x24  seconds since the last swing
    float m_fadeTime[PLAYER_COUNT] = {};        // +0x2C  seconds since the sweat was last reduced

private:
    void OnPointScored(int winner);             // these two are part of OnMessage in the original
    void OnSwing(int player);
};

extern gdCharEmotionManager* g_pCharEmotionManager;     // @ 0x8271A2F0
