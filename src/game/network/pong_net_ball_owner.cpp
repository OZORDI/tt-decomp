/**
 * pong_net_ball_owner.cpp — which machine decides about the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_ball_owner.hpp"

#include "game/network/pong_net_game_access.hpp"

namespace pongnet {

namespace {

/** What an event changes: whether this machine becomes or stops being the owner. */
struct OwnerRule {
    bool m_acquires;
    bool m_releases;
};

// @ 0x825D16C8, rows of an event number and one action for each value of m_isOwner
constexpr OwnerRule kRules[NetBallOwner::kEventCount] = {
    {true, false},    // kServeOfOther
    {false, true},    // kOwnServe
    {true, false},    // kServeReceived
    {false, false},   // kServeAcknowledged
    {true, false},    // kSwingStarted
    {false, true},    // kRemoteSwingStarted
    {false, false},   // kHitUpdated
    {false, true},    // kRemoteSwingCharging
    {false, false},   // kSwingFinalizedSent
    {false, true},    // kHitAcknowledged
    {true, true},     // kSwingFinalizedReceived
};

} // namespace

/** NetBallOwner::OnEvent @ 0x823D23A0 | size: 0x114 */
void NetBallOwner::OnEvent(int event) {
    if (m_isLocked) {
        return;
    }
    m_lastEvent = event;
    const OwnerRule& rule = kRules[event];
    if (m_isOwner && rule.m_releases) {
        m_isOwner = false;
        m_notOwnerSince = GetFrameTime();
    } else if (!m_isOwner && rule.m_acquires) {
        m_isOwner = true;
        m_ownerSince = GetFrameTime();
    }
}

void NetBallOwner::Reset() {
    *this = NetBallOwner();
    m_isLocked = true;
}

} // namespace pongnet
