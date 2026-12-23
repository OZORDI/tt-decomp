/**
 * pong_player_helpers.cpp — Small functions on other objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol map files these functions under pongPlayer, but the object each
 * works on is some other type, described in its comment where it is known.
 */

#include "pong_player_internal.hpp"

#include "game/pong_lerp_queue.hpp"

using namespace pongGuest;

extern const float g_kFloatMinusOne;                         // @ 0x825C5938  -1.0

namespace pongnet { void FormatTime(char* text, float seconds); }        // @ 0x8239BE30

namespace {

void* BallObject() {
    return ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

}  // namespace

/**
 * pongNet_GetTimeText @ 0x82391510 | size: 0x5C (was pongPlayer_1510_g)
 *
 * The network time as text, for log lines. It is kept in the clock at +0x0C,
 * whose virtual function 2 returns the time.
 */
void* pongNet_GetTimeText(void* self) {
    uint8_t* inner = ReadGuestPtr<uint8_t>(self, 0x0C);
    const float seconds = CallVirtual<float>(inner, 2);
    FieldAt<float>(inner, 0x0C) = seconds;
    pongnet::FormatTime(reinterpret_cast<char*>(inner + 0x10), seconds);
    return inner + 0x10;
}

/**
 * IsStretchedHit @ 0x821D6050 | size: 0xB0 (was pongPlayer_6050_p46)
 *
 * True for the hit zones 2, 3, 5, 7 and 8 and for those 8 higher.
 */
bool IsStretchedHit(int32_t shotType) {
    switch (shotType) {
    case 2: case 3: case 5: case 7: case 8:
    case 10: case 11: case 13: case 15: case 16:
        return true;
    default:
        return false;
    }
}

/**
 * pongBall_GetSample @ 0x820D9420 | size: 0xD4 (was pongPlayer_9420_wrh)
 *
 * Fills a snapshot of the ball: the match clock, its position and its velocity
 * (slot 4), with no angular velocity. The rotation is left alone.
 */
bool pongBall_GetSample(void* /*unused*/, void* outSnapshot) {
    vec3 velocity = {};
    CallVirtual(BallObject(), 4, &velocity);

    pongLerpEntry* snapshot = static_cast<pongLerpEntry*>(outSnapshot);
    snapshot->m_time            = FieldAt<float>(g_pongMatchTiming, 0x30);
    snapshot->m_position        = static_cast<const pongBallInstance*>(BallObject())->m_position;
    snapshot->m_velocity        = velocity;
    snapshot->m_angularVelocity = {};
    snapshot->m_unk08 = 0;
    snapshot->m_unk09 = 0;
    snapshot->m_unk0A = 0;
    return true;
}

/**
 * TimedBitSet_Copy @ 0x821D6D90 | size: 0x88 (was pongPlayer_6D90_p46)
 *
 * Copies the bits of one bit set to another (words at +0x00, bit count of the
 * destination at +0x06) and the float at +0x08.
 */
void TimedBitSet_Copy(void* destination, const void* source) {
    const int bitCount = FieldAt<uint16_t>(destination, 0x06);
    uint32_t*       to   = ReadGuestPtr<uint32_t>(destination, 0x00);
    const uint32_t* from = ReadGuestPtr<uint32_t>(source, 0x00);

    for (int bit = 0; bit < bitCount; ++bit) {
        const uint32_t mask = 1u << (bit & 31);
        const int      word = bit >> 5;
        to[word] = (to[word] & ~mask) | (from[word] & mask);
    }
    FieldAt<float>(destination, 0x08) = FieldAt<float>(source, 0x08);
}
