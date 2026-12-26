/**
 * pong_player_physics.cpp — Movement and collision helpers of the player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_swing.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/player/player_char_data.hpp"
#include "physics/ph_level.hpp"
#include "game/data/gd_game_data.hpp"

#include <cmath>

using namespace pongGuest;


extern vec3 g_kCourtBoxOuterMin;    // @ 0x82607210
extern vec3 g_kCourtBoxOuterMax;    // @ 0x82607220
extern vec3 g_kCourtBoxInnerMax;    // @ 0x82607230
extern vec3 g_kCourtBoxInnerMin;    // @ 0x82607240

namespace {

// False for a NaN coordinate.
bool IsInsideBox(const vec3& point, const vec3& lower, const vec3& upper) {
    return point.x <= upper.x && point.x >= lower.x
        && point.y <= upper.y && point.y >= lower.y
        && point.z <= upper.z && point.z >= lower.z;
}

// rows[0] * x + rows[1] * y + rows[2] * z for one component. The original
// starts with the y product and adds the others with fused operations, whose
// order differs between callers.
float FusedAdd(float a, float b, float c) {
    return a * b + c;
}

// Only the first product of each component is rounded, and -0 comes out when both are the same (vnmsubfp).
vec3 Cross(const vec3& a, const vec3& b) {
    return {
        -FusedAdd(a.z, b.y, -(a.y * b.z)),
        -FusedAdd(a.x, b.z, -(a.z * b.x)),
        -FusedAdd(a.y, b.x, -(a.x * b.y)),
        0.0f,
    };
}

float DistanceIntoRange(float value, float lower, float upper) {
    if (value < lower)
        return lower - value;
    if (value > upper)
        return upper - value;
    return 0.0f;
}

}  // namespace

/**
 * Float_Approach @ 0x820C99B0 | size: 0x60
 *
 * Moves a value towards a target by rate * timeStep without passing it.
 * Returns true once the target is reached.
 */
bool Float_Approach(float* value, float target, float rate, float timeStep) {
    if (*value < target) {
        *value += rate * timeStep;
        if (*value > target)
            *value = target;
    } else if (*value > target) {
        *value -= rate * timeStep;
        if (*value < target)
            *value = target;
    }
    return *value == target;
}

/**
 * pongMover_SetStick @ 0x820CB088 | size: 0xA4
 *
 * Position of the stick that pongMover_UpdateVelocity makes a velocity from.
 * The last one, where it is not zero, is kept at +0x28/+0x2C. The new one is
 * only stored while the mover is switched on (bit 0 of +0x40). One that is not
 * zero also makes the locomotion controller follow the mover again. Nothing
 * happens while +0x85 is set.
 */
void pongMover_SetStick(void* physicsBound, float velocityX, float velocityZ) {
    pongMover* const mover = static_cast<pongMover*>(physicsBound);
    if (mover->m_isStickIgnored)
        return;

    float& requestedX = mover->m_stickX;
    float& requestedZ = mover->m_stickZ;
    if (requestedX != 0.0f)
        mover->m_lastStickX = requestedX;
    if (requestedZ != 0.0f)
        mover->m_lastStickZ = requestedZ;
    if (mover->m_flags & 1) {
        requestedX = velocityX;
        requestedZ = velocityZ;
    }

    if (std::fabs(velocityX) > 0.0f || std::fabs(velocityZ) > 0.0f) {
        if (pongLocomotionController* const locomotion = pongMover_GetLocomotion(mover))
            locomotion->m_isMoverIgnored = false;
    }
}

/**
 * pongMover_Move @ 0x820CB208 | size: 0x15C
 *
 * Moves the player that owns a bound. With clampToCourt set, an X or Z step
 * that leads out of the player's court area is dropped. The height always
 * comes from the geometry record. The object at *0x826065E4 is then told about
 * the change through its virtual function 11.
 */
void pongMover_Move(void* physicsBound, const vec3* movement, bool clampToCourt) {
    const int32_t playerIndex = static_cast<const pongMover*>(physicsBound)->m_playerIndex;
    pongCreatureInst* const body = static_cast<pongMover*>(physicsBound)->m_creature->m_instance;
    vec3& position = reinterpret_cast<vec3&>(body->m_matrix.row[3]);

    vec3 lower, upper;
    g_pGameData->GetPlayerArea(playerIndex, &lower.x, &upper.x);

    vec3 step = *movement;
    if (clampToCourt) {
        const float newX = position.x + movement->x;
        const float newZ = position.z + movement->z;
        if ((newX < lower.x && movement->x < 0.0f) || (newX > upper.x && movement->x > 0.0f))
            step.x = 0.0f;
        if ((newZ < lower.z && movement->z < 0.0f) || (newZ > upper.z && movement->z > 0.0f))
            step.z = 0.0f;
    }

    const float height = GetPlayerCharData(playerIndex).m_pCreature->m_rootPosY;
    position = { position.x + step.x, height, position.z + step.z, position.w + step.w };

    rage::phLevel_Current()->UpdateLocation(body->m_levelIndex);
}

/**
 * pongPlayer_TransformAndApplyVector @ 0x820CB130 | size: 0xD8
 *
 * Rotates a movement by the player's transform and applies it without the
 * court limits.
 */
void pongPlayer_TransformAndApplyVector(void* physicsBound, const vec3* movement) {
    const int32_t playerIndex = static_cast<const pongMover*>(physicsBound)->m_playerIndex;
    const vec3* rows = reinterpret_cast<const vec3*>(MatchSlots()->GetPlayerMatrix(playerIndex));

    const auto rotate = [movement](float x, float y, float z) {
        return FusedAdd(y, movement->y, FusedAdd(z, movement->z, x * movement->x));
    };
    const vec3 rotated = {
        rotate(rows[0].x, rows[1].x, rows[2].x),
        rotate(rows[0].y, rows[1].y, rows[2].y),
        rotate(rows[0].z, rows[1].z, rows[2].z),
        movement->w,
    };
    pongMover_Move(physicsBound, &rotated, false);
}

/**
 * pongPlayer_ComputeClampedPositions @ 0x821729F8 | size: 0xEC
 *
 * Position of a player inside its court area. outA is X as a fraction of the
 * area's half width, in [-1, 1]; outB is Z as a fraction of its depth, in
 * [0, 1]. Both run the other way for a player on the +Z side.
 */
void pongPlayer_ComputeClampedPositions(int playerIndex, float* outA, float* outB) {
    vec3 lower, upper;
    g_pGameData->GetPlayerArea(playerIndex, &lower.x, &upper.x);

    const gdGameData* slots = MatchSlots();
    const bool  mirrored = slots->m_bFarSide[playerIndex] != 0;
    const vec3& nearEdge = mirrored ? lower : upper;
    const vec3& farEdge  = mirrored ? upper : lower;

    const vec3& position = FieldAt<vec3>(slots->GetPlayerMatrix(playerIndex), 0x30);
    const float depth = (position.z - nearEdge.z) / (farEdge.z - nearEdge.z);
    const float width = position.x / farEdge.x;
    *outB = ClampToRange(depth, 0.0f, 1.0f);
    *outA = ClampToRange(width, -1.0f, 1.0f);
}

/**
 * SwingPlan_GetContactMatrix @ 0x820DC070 | size: 0x128
 *
 * Builds a 4x4 matrix from the contact point and the contact normal of the
 * plan's clips: the direction becomes row 2, the position row 3, and rows 0 and 1
 * are unit vectors perpendicular to it. Row 0 is perpendicular to the world Y
 * axis as well.
 */
extern "C" void SwingPlan_GetContactMatrix(vec3* dst, const void* plan) {
    const vec3 worldUp = { 0.0f, 1.0f, 0.0f, 0.0f };  // @ 0x825CB810

    const pcrSwingBlend& clips = static_cast<const SwingPlan*>(plan)->m_clips;
    dst[2] = clips.m_contactNormal;
    dst[3] = clips.m_contactPoint;
    const vec3 right = Cross(worldUp, dst[2]);
    dst[0] = NormalizeOrZero(right);
    dst[1] = NormalizeOrZero(Cross(dst[2], right));
}

/**
 * GetWayIntoBox @ 0x820E8740 | size: 0xEC
 *
 * Writes how far a point must move on each axis to enter a box, 0 where it
 * already lies inside. Returns true when it is inside on all three axes. The
 * original masks out the fourth lane, which it does not write.
 */
extern "C" bool GetWayIntoBox(const vec3* pos, const vec3* boundMin,
                                    const vec3* boundMax, vec3* outDelta) {
    outDelta->x = DistanceIntoRange(pos->x, boundMin->x, boundMax->x);
    outDelta->y = DistanceIntoRange(pos->y, boundMin->y, boundMax->y);
    outDelta->z = DistanceIntoRange(pos->z, boundMin->z, boundMax->z);
    return outDelta->x == 0.0f && outDelta->y == 0.0f && outDelta->z == 0.0f;
}

/**
 * IsInsideCourtBox @ 0x820E8E28 | size: 0x144
 *
 * True for a point inside the inner box, or inside the outer box and below the
 * plane that falls from the top of the box at its minimum Z to zero at its
 * maximum Z.
 */
extern "C" bool IsInsideCourtBox(const vec3* pos) {
    if (IsInsideBox(*pos, g_kCourtBoxInnerMin, g_kCourtBoxInnerMax))
        return true;

    const vec3& outerMax = g_kCourtBoxOuterMax;
    const vec3& outerMin = g_kCourtBoxOuterMin;
    if (!IsInsideBox(*pos, outerMin, outerMax))
        return false;

    const float fraction = outerMax.z == outerMin.z
        ? 1.0f
        : (pos->z - outerMax.z) / (outerMin.z - outerMax.z);
    return pos->y <= outerMax.y * fraction;
}

/**
 * pongPlayer_ForgetStick @ 0x821962C0 | size: 0x88
 *
 * Finishes the reset that m_isStickRemembered marks as pending, then sets
 * m_isStickForgotten of the creature's mover to `enable`. Enabling also clears
 * m_reservedVector of that mover.
 */
extern "C" void pongPlayer_ForgetStick(pongPlayer* self, uint8_t enable) {
    if (self->m_isStickRemembered) {
        self->m_isStickRemembered = 0;
        self->m_rememberedStickX = 0.0f;
        self->m_rememberedStickY = 0.0f;
        self->m_stickHoldTime = 0.0f;
        self->m_creature->m_mover->m_flags |= 1;
        self->m_isStickReleasable = 0;
    }

    if (!self->m_creature)
        return;

    pongMover* const mover = self->m_creature->m_mover;
    if (enable) {
        reinterpret_cast<vec3&>(mover->m_reservedVector) = {};
        mover->m_isStickForgotten = 1;
    } else {
        mover->m_isStickForgotten = 0;
    }
}
