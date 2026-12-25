/**
 * pong_hit_timing.hpp — How long hits take to get to the other machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/network/pong_net_averager.hpp"

/**
 * Part of a player from +0x1F8 on; the class has no RTTI. All values are in
 * seconds. pongPlayer_EstimateHitTime (0x821A6E40) adds the estimates.
 */
struct pongHitTiming {
    /** Estimates for one hit. */
    struct Estimates {
        FloatAverager<20> m_average;    // +0x00
        float m_maximum;                // +0xC4
        float m_minimum;                // +0xC8

        void Reset();
    };
    /** By how much the estimates were wrong. */
    struct Errors {
        FloatAverager<120> m_average;   // +0x000
        float m_minimum;                // +0x3E4
        float m_maximum;                // +0x3E8
    };

    FloatAverager<120> m_delay;             // +0x0000  time since the last packet, added in every update
    FloatAverager<120> m_hitDelay;          // +0x03E4  used in place of m_delay when it has an average
    FloatAverager<120> m_startSwingDelay;   // +0x07C8  like m_delay, added when a swing starts
    Estimates m_estimates;                  // +0x0BAC
    Estimates m_correctedEstimates;         // +0x0C78  with the average of m_errors added
    Errors m_errors;                        // +0x0D44
    Errors m_correctedErrors;               // +0x1130
    Estimates m_receivedEstimates;          // +0x151C
    float m_expectedHitTime;                // +0x15E8

    pongHitTiming();                        // @ 0x821A6D70
    void ResetReceived();                   // @ 0x821A7038
    void OnHit(float hitTime);              // @ 0x821A6F40
};

static_assert(sizeof(void*) != 4 || sizeof(pongHitTiming) == 0x15EC, "pongHitTiming is part of a player");
