/**
 * post_point_mgr.hpp — what the game shows after a point
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "pong_context.hpp"

/** Whether one of the things is shown. */
struct postPointDecision {
    bool    m_isMade = false;                // +0x00
    bool    m_isChosen = false;              // +0x01
    int32_t m_player = -1;                   // +0x04  whom it shows
    bool    m_isFinal = false;               // +0x08
    bool    m_hasStarted = false;            // +0x09
    bool    m_isTooLate = false;             // +0x0A

    void Reset() {
        m_isMade = m_isChosen = false;
        m_isFinal = m_hasStarted = m_isTooLate = false;
        m_player = -1;
    }
    void Set(bool isChosen, int32_t player) {
        if (!m_isFinal) {
            m_isMade = true;
            m_isChosen = isChosen;
            m_player = player;
            m_isFinal = false;
        }
    }
    /** It has been chosen, but nothing has come of it so far. */
    bool IsPending() const { return m_isMade && m_isChosen && !m_hasStarted && !m_isTooLate; }
};

/** postPointMgr — vtable @ 0x8203CEC4, at *0x8271A2FC. */
class postPointMgr : public pongMessageSink {
public:
    void OnMessage(const pongMessage* pMessage) override;    // [1]  @ 0x821D6AA8

    /** Makes the decisions that are still open and tells the game. @ 0x821D6958 */
    static void FinishDecisions();

    void ResetAll();                         // expanded inline

    /** Whether the point deserves an emotion of a player. Expanded inline in the original, like the next. */
    static bool IsEmoteWanted();
    /** By chance: the winner of the point and not the loser shows his emotion, two times out of three. */
    static bool IsWinnerShown();

    postPointDecision m_miniEmote;           // +0x04
    postPointDecision m_emote;               // +0x10
    postPointDecision m_replay;              // +0x1C
    postPointDecision m_anticipation;        // +0x28  the player who is shown before the next serve
};

extern postPointMgr* g_pPostPointMgr;           // @ 0x8271A2FC
