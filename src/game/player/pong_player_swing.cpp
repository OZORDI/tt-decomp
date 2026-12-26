/**
 * pong_player_swing.cpp — Swing input, target calculation and court bounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Guest structures are read as PPC32 overlays: pointer fields are 32-bit
 * guest addresses.
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_swing.hpp"

#include "game/creature/locomotion_controller.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/data/gd_game_data.hpp"

using namespace pongGuest;

vec3* pongMover_GetSpeedChangeDistance(vec3* out, const pongMover* mover, const vec3* fromVelocity,
                                       const vec3* toVelocity);              // @ 0x820CAF18

static constexpr float kZero               = 0.0f;   // @ 0x8202D110

/**
 * SwingPlan_CanHitBall @ 0x820D6AA0 | size: 0xEC
 *
 * True when the plan hits the ball:
 *   - it has a ball at contact, whose time (+0x80) is above zero
 *   - it is near enough (kNear) and neither a miss nor an abort
 *   - the swing need not have started yet (m_timeUntilStart, +0x120)
 *   - that ball is in reach and does not bounce on the table
 * NaN in either float gives false.
 */
bool SwingPlan_CanHitBall(void* locoState) {
    const auto* plan = static_cast<const SwingPlan*>(locoState);
    const uint8_t flags = plan->m_flags;

    return plan->m_snapshot.m_time > kZero
        && (flags & SwingPlan::kNear) != 0
        && plan->m_timeUntilStart >= kZero
        && plan->m_snapshot.m_isInReach != 0
        && plan->m_snapshot.m_isTableBounce == 0
        && (flags & SwingPlan::kMiss) == 0
        && (flags & SwingPlan::kAbort) == 0;
}

static const vec3& PositionOf(const pongCreature* creature) {
    return reinterpret_cast<const vec3&>(creature->m_instance->m_matrix.row[3]);
}

/**
 * pongMover_GetStopPosition @ 0x820CAB48 | size: 0x130
 *
 * Position of the creature of the mover, clamped to the player's side of the
 * court. Without a locomotion controller, adds the way it needs to stop, from
 * the velocity of the mover at +0x30/+0x34.
 */
void pongMover_GetStopPosition(vec3* out, void* physicsBound) {
    const pongMover* const mover = static_cast<const pongMover*>(physicsBound);
    const pongLocomotionController* const locomotion = pongMover_GetLocomotion(mover);

    if (locomotion) {
        *out = PositionOf(locomotion->m_creature);
    } else {
        const vec3 position = PositionOf(mover->m_creature);
        *out = position;

        const vec3 velocity = {mover->m_inputX, kZero, mover->m_inputZ, 0.0f};
        const vec3 origin = {};
        vec3 delta;
        pongMover_GetSpeedChangeDistance(&delta, mover, &velocity, &origin);

        out->x    = position.x    + delta.x;
        out->y    = position.y    + delta.y;
        out->z    = position.z    + delta.z;
        out->w = position.w + delta.w;
    }

    vec3 lower, upper;
    g_pGameData->GetPlayerArea(static_cast<int>(mover->m_playerIndex), &lower.x, &upper.x);

    out->x = ClampToRange(out->x, lower.x, upper.x);
    out->z = ClampToRange(out->z, lower.z, upper.z);
}
