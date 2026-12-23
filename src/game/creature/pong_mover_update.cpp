/**
 * pong_mover_update.cpp - One step of pongMover
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_mover.hpp"

#include "game/data/player_slots.hpp"
#include "game/player/pong_player_internal.hpp"
#include "pong_creature.hpp"

#include <cmath>

using namespace pongGuest;

uint8_t g_moverStopsAtAreaEdge = 0;  // @ 0x82606326

extern float ph_GetCapsuleRadius(void* object);                 // @ 0x820CB598  here the share of the steering, 0 to 1
extern float pongMover_GetMaxSpeed(const pongMover* mover);     // @ 0x820CB4D0
extern vec3* phBoundCapsule_A790_g(vec3* outVelocity, void* mover);  // @ 0x820CA790  to the target, through a callback if set
extern vec3* phBoundCapsule_A640_g(vec3* outVelocity, void* mover);  // @ 0x820CA640  to the target
extern void  game_A390(void* mover);                            // @ 0x820CA390  running or not
extern void  phBoundCapsule_A488_g(void* mover, float* x, float* z);  // @ 0x820CA488  slows down before the edges

namespace {

// Flags of pongMover; both make the target count alone.
constexpr uint8_t kFlagHoldsTarget   = 1 << 1;
constexpr uint8_t kFlagUsesCallback  = 1 << 4;
constexpr float   kLowSpeedSquared   = 25.0f;  // @ 0x825C9D64
constexpr float   kUnk85Time         = 25.0f;  // @ 0x825C9D64  seconds

}  // namespace

/**
 * phBoundCapsule_A080_g @ 0x820CA080 | size: 0x30C
 *
 * Mixes the velocity that the stick asks for (+0x20, +0x24) with the one that
 * leads to the target, and keeps the result at +0x30 and +0x34. The same
 * velocity as the player sees it, from his side of the table, goes to +0x38.
 */
void phBoundCapsule_A080_g(void* moverPtr) {
    pongMover* const mover = static_cast<pongMover*>(moverPtr);
    const vec3 position = FieldAt<vec3>(mover->m_creature->m_instance, 0x40);
    FieldAt<vec3>(mover, 0x60) = position;

    if (mover->m_flags & kFlagHoldsTarget) {
        float& timeLeft = FieldAt<float>(mover, 0x18);
        timeLeft -= g_cm_frameTime;
        if (timeLeft <= 0.0f)
            mover->m_flags &= ~kFlagHoldsTarget;
    }

    const float stickX = FieldAt<float>(mover, 0x20);
    const float stickZ = FieldAt<float>(mover, 0x24);
    const float stickShare = 1.0f - ph_GetCapsuleRadius(mover);
    const float limit = FieldAt<float>(mover, 0x48);
    const float speed = ClampToRange(pongMover_GetMaxSpeed(mover), -limit, limit);
    float x = stickX * speed * stickShare + 0.0f;
    float z = stickZ * speed * stickShare + 0.0f;

    const bool usesCallback = (mover->m_flags & kFlagUsesCallback) != 0;
    const float targetShare = ph_GetCapsuleRadius(mover);
    alignas(16) vec3 result;
    const vec3* const toTarget = usesCallback ? phBoundCapsule_A790_g(&result, mover)
                                              : phBoundCapsule_A640_g(&result, mover);
    x += toTarget->x * targetShare;
    z += toTarget->z * targetShare;

    game_A390(mover);
    mover->m_unk30 = x;
    mover->m_unk34 = z;
    if (g_moverStopsAtAreaEdge)
        phBoundCapsule_A488_g(mover, &mover->m_unk30, &mover->m_unk34);

    if (mover->m_unk74 && mover->m_unk30 * mover->m_unk30 + mover->m_unk34 * mover->m_unk34 <= kLowSpeedSquared)
        mover->m_unk84 = !(std::fabs(stickX) == 0.0f && std::fabs(stickZ) == 0.0f);

    const bool isMirrored = !MatchSlots()->m_side[mover->m_creature->m_playerIndex];
    mover->m_unk38[0] = isMirrored ? -mover->m_unk30 : mover->m_unk30;
    mover->m_unk38[1] = isMirrored ? -mover->m_unk34 : mover->m_unk34;

    if (mover->m_unk85 && mover->m_unk30 == 0.0f && mover->m_unk34 == 0.0f && mover->m_unk38[0] == 0.0f
        && mover->m_unk38[1] == 0.0f) {
        float& standingTime = FieldAt<float>(mover, 0x80);
        standingTime += g_cm_frameTime;
        if (standingTime > kUnk85Time) {
            standingTime = 0.0f;
            mover->m_unk85 = 0;
        }
    }
}
