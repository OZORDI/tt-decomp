/**
 * pong_player_swing.cpp — Swing input, target calculation and court bounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Guest structures are read as PPC32 overlays: pointer fields are 32-bit
 * guest addresses.
 */

#include "pong_player_internal.hpp"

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
 * pongPlayer_IsLocoStateReady @ 0x820D6AA0 | size: 0xEC
 *
 * True when all of these hold:
 *   - the float at +0x80 is above zero
 *   - bit 0 of the flags at +0x138 is set, and bits 2 and 3 are both clear
 *   - the float at +0x120 is not negative
 *   - the byte at +0x8A is non-zero and the byte at +0x88 is zero
 * NaN in either float gives false.
 */
bool pongPlayer_IsLocoStateReady(void* locoState) {
    const auto* bytes = static_cast<const uint8_t*>(locoState);
    const uint8_t flags = bytes[0x138];

    return FieldAt<float>(locoState, 0x80) > kZero
        && (flags & 0x01) != 0
        && FieldAt<float>(locoState, 0x120) >= kZero
        && bytes[0x8A] != 0
        && bytes[0x88] == 0
        && (flags & 0x04) == 0
        && (flags & 0x08) == 0;
}

static const vec3& PositionOf(const pongCreature* creature) {
    return reinterpret_cast<const vec3&>(creature->m_instance->m_matrix.row[3]);
}

/**
 * pongPlayer_GetRacketPosition @ 0x820CAB48 | size: 0x130
 *
 * Position of the creature that a mover belongs to, clamped to the player's
 * side of the court. Without a locomotion controller, adds the way that the
 * mover needs to stop.
 */
void pongPlayer_GetRacketPosition(vec3* out, void* physicsBound) {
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
        out->_pad = position._pad + delta._pad;
    }

    vec3 lower, upper;
    g_pGameData->GetPlayerArea(static_cast<int>(mover->m_playerIndex), &lower.x, &upper.x);

    out->x = ClampToRange(out->x, lower.x, upper.x);
    out->z = ClampToRange(out->z, lower.z, upper.z);
}
