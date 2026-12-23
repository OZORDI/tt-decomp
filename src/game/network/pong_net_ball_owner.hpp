/**
 * pong_net_ball_owner.hpp — which machine decides about the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace pongnet {

/**
 * Part of LogicNetworkClient, 0x10 bytes. Its own name is not known. The hits of the
 * owner count; the other machine uses what it receives.
 *
 * Reset() locks the object and nothing found so far unlocks it. So after the first
 * serve of a match neither machine is the owner and all events here do nothing.
 */
struct NetBallOwner {
    enum Event : int32_t {
        kNoEvent = -1,
        kServeOfOther = 0,       // the other player serves
        kOwnServe = 1,
        kServeReceived = 2,      // ServeStartedMessage
        kServeAcknowledged = 3,
        kSwingStarted = 4,       // game event 0x380F
        kUnk5 = 5,               // 0x381A
        kHitUpdated = 6,         // 0x3810
        kUnk7 = 7,               // 0x3819
        kUnk8 = 8,               // 0x3811
        kHitAcknowledged = 9,    // the last HitDataMessage of a hit
        kUnk10 = 10,             // 0x3812
        kEventCount = 11,
    };

    /** Makes this machine the owner or not, depending on the event. @ 0x823D23A0 */
    void OnEvent(int event);
    /** Inlined in the original. */
    void Reset();

    int32_t m_lastEvent = kNoEvent;       // +0x00
    float   m_ownerSince = -1.0f;         // +0x04  match time
    float   m_notOwnerSince = -1.0f;      // +0x08
    bool    m_isOwner = false;            // +0x0C
    bool    m_isLocked = false;           // +0x0D
};

} // namespace pongnet
