/**
 * pong_player_physics.cpp — Movement and collision helpers of the player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"

#include <cmath>

using namespace pongGuest;

extern uint32_t g_playerManagerPtr;       // @ 0x826065E4  guest address of an object

extern const vec3 g_kCourtBoxOuterMin;    // @ 0x82607210
extern const vec3 g_kCourtBoxOuterMax;    // @ 0x82607220
extern const vec3 g_kCourtBoxInnerMax;    // @ 0x82607230
extern const vec3 g_kCourtBoxInnerMin;    // @ 0x82607240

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
    return __builtin_fmaf(a, b, c);
}

vec3 Cross(const vec3& a, const vec3& b) {
    return {
        FusedAdd(-a.z, b.y, a.y * b.z),
        FusedAdd(-a.x, b.z, a.z * b.x),
        FusedAdd(-a.y, b.x, a.x * b.y),
        0.0f,
    };
}

// Zero for a vector without length. The original refines the reciprocal root
// estimate once, so the last bits can differ.
vec3 NormalizeOrZero(const vec3& v) {
    const float lengthSquared = v.x * v.x + v.y * v.y + v.z * v.z;
    if (lengthSquared == 0.0f)
        return {};
    const float scale = 1.0f / std::sqrt(lengthSquared);
    return { v.x * scale, v.y * scale, v.z * scale, 0.0f };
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
 * pongPlayer_99B0_g @ 0x820C99B0 | size: 0x60
 *
 * Moves a value towards a target by rate * timeStep without passing it.
 * Returns true once the target is reached.
 */
bool pongPlayer_99B0_g(float* value, float target, float rate, float timeStep) {
    if (*value < target) {
        *value = __builtin_fmaf(rate, timeStep, *value);
        if (*value > target)
            *value = target;
    } else if (*value > target) {
        *value = -__builtin_fmaf(rate, timeStep, -*value);
        if (*value < target)
            *value = target;
    }
    return *value == target;
}

/**
 * pongPlayer_B088_2hr @ 0x820CB088 | size: 0xA4
 *
 * Sets the requested X/Z velocity of a player bound. The previous request,
 * where it is not zero, is kept at +0x28/+0x2C. The new one is only stored if
 * bit 0 of +0x40 is set. A non-zero request also clears the alternate-input
 * byte of the player's swing data. Nothing happens while +0x85 is set.
 */
void pongPlayer_B088_2hr(void* physicsBound, float velocityX, float velocityZ) {
    if (FieldAt<uint8_t>(physicsBound, 0x85))
        return;

    float& requestedX = FieldAt<float>(physicsBound, 0x20);
    float& requestedZ = FieldAt<float>(physicsBound, 0x24);
    if (requestedX != 0.0f)
        FieldAt<float>(physicsBound, 0x28) = requestedX;
    if (requestedZ != 0.0f)
        FieldAt<float>(physicsBound, 0x2C) = requestedZ;
    if (FieldAt<uint8_t>(physicsBound, 0x40) & 1) {
        requestedX = velocityX;
        requestedZ = velocityZ;
    }

    if (std::fabs(velocityX) > 0.0f || std::fabs(velocityZ) > 0.0f) {
        if (pongSwingData* swingData = pongPlayer_GetBoundSwingData(physicsBound))
            swingData->m_bAlternateInput = 0;
    }
}

/**
 * pongPlayer_B208_g @ 0x820CB208 | size: 0x15C
 *
 * Moves the player that owns a bound. With clampToCourt set, an X or Z step
 * that leads out of the player's court area is dropped. The height always
 * comes from the geometry record. The object at *0x826065E4 is then told about
 * the change through its virtual function 11.
 */
void pongPlayer_B208_g(void* physicsBound, const vec3* movement, bool clampToCourt) {
    const int32_t playerIndex = FieldAt<int32_t>(physicsBound, 0x44);
    void* body = ReadGuestPtr<void>(ReadGuestPtr<void>(physicsBound, 0x70), 0xA4);
    vec3& position = FieldAt<vec3>(body, 0x40);

    vec3 lower, upper;
    gdGameData_GetPlayerArea(g_pGameData, playerIndex, &lower, &upper);

    vec3 step = *movement;
    if (clampToCourt) {
        const float newX = position.x + movement->x;
        const float newZ = position.z + movement->z;
        if ((newX < lower.x && movement->x < 0.0f) || (newX > upper.x && movement->x > 0.0f))
            step.x = 0.0f;
        if ((newZ < lower.z && movement->z < 0.0f) || (newZ > upper.z && movement->z > 0.0f))
            step.z = 0.0f;
    }

    const void* record = plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(playerIndex));
    const float height = FieldAt<float>(ReadGuestPtr<void>(record, 0x2C), 0xFC);
    position = { position.x + step.x, height, position.z + step.z, position._pad + step._pad };

    CallVirtual(GuestPtr<void>(g_playerManagerPtr), 11,
                static_cast<uint32_t>(FieldAt<uint16_t>(body, 0x08)));
}

/**
 * pongPlayer_TransformAndApplyVector @ 0x820CB130 | size: 0xD8
 *
 * Rotates a movement by the player's transform and applies it without the
 * court limits.
 */
void pongPlayer_TransformAndApplyVector(void* physicsBound, const vec3* movement) {
    const int32_t playerIndex = FieldAt<int32_t>(physicsBound, 0x44);
    const vec3* rows = static_cast<const vec3*>(
        static_cast<const void*>(MatchSlots()->m_pTransform[playerIndex]));

    const auto rotate = [movement](float x, float y, float z) {
        return FusedAdd(y, movement->y, FusedAdd(z, movement->z, x * movement->x));
    };
    const vec3 rotated = {
        rotate(rows[0].x, rows[1].x, rows[2].x),
        rotate(rows[0].y, rows[1].y, rows[2].y),
        rotate(rows[0].z, rows[1].z, rows[2].z),
        movement->_pad,
    };
    pongPlayer_B208_g(physicsBound, &rotated, false);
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
    gdGameData_GetPlayerArea(g_pGameData, playerIndex, &lower, &upper);

    const pongMatchSlots* slots = MatchSlots();
    const bool  mirrored = slots->m_side[playerIndex] != 0;
    const vec3& nearEdge = mirrored ? lower : upper;
    const vec3& farEdge  = mirrored ? upper : lower;

    const vec3& position = FieldAt<vec3>(slots->m_pTransform[playerIndex], 0x30);
    const float depth = (position.z - nearEdge.z) / (farEdge.z - nearEdge.z);
    const float width = position.x / farEdge.x;
    *outB = ClampToRange(depth, 0.0f, 1.0f);
    *outA = ClampToRange(width, -1.0f, 1.0f);
}

/**
 * pongPlayer_7358_g @ 0x820D7358 | size: 0x19C
 *
 * Copies everything from +0x10 on, except padding, between two objects with
 * the layout of pongRemoteState (pong_lerp_queue.hpp), not of pongPlayer.
 */
extern "C" void pongPlayer_7358_g(pongPlayer* dst, const pongPlayer* src) {
    const auto copyWords = [dst, src](uint32_t first, uint32_t end) {
        for (uint32_t offset = first; offset < end; offset += 4)
            FieldAt<uint32_t>(dst, offset) = FieldAt<uint32_t>(src, offset);
    };
    const auto copyBytes = [dst, src](uint32_t first, uint32_t count) {
        for (uint32_t offset = first; offset < first + count; ++offset)
            FieldAt<uint8_t>(dst, offset) = FieldAt<uint8_t>(src, offset);
    };

    copyWords(0x10, 0x28);
    copyWords(0x30, 0x70);
    copyWords(0x80, 0x88);
    copyBytes(0x88, 3);
    copyWords(0x90, 0x130);
    for (uint32_t offset = 0x130; offset < 0x138; offset += 2)
        FieldAt<uint16_t>(dst, offset) = FieldAt<uint16_t>(src, offset);
    copyBytes(0x138, 3);
}

/**
 * pongPlayer_8B90_fw @ 0x820D8B90 | size: 0x174
 *
 * Transforms the two corners of a player's court area by a 4x4 matrix and
 * swaps them if the first ends up beyond the second in X or Z. The player
 * index is the word at +0x190 of `self`.
 */
extern "C" void pongPlayer_8B90_fw(pongPlayer* self, void* srcTransform,
                                   vec3* outLower, vec3* outUpper) {
    *outLower = {};
    *outUpper = {};
    gdGameData_GetPlayerArea(g_pGameData, FieldAt<int32_t>(self, 0x190), outLower, outUpper);

    const vec3* rows = static_cast<const vec3*>(srcTransform);
    const auto transform = [rows](vec3* point) {
        const float x = point->x, y = point->y, z = point->z;
        point->x = FusedAdd(rows[0].x, x, FusedAdd(z, rows[2].x, y * rows[1].x)) + rows[3].x;
        point->y = FusedAdd(rows[2].y, z, FusedAdd(rows[0].y, x, rows[1].y * y)) + rows[3].y;
        point->z = FusedAdd(z, rows[2].z, FusedAdd(x, rows[0].z, y * rows[1].z)) + rows[3].z;
    };
    transform(outLower);
    transform(outUpper);

    if (outLower->x > outUpper->x || outLower->z > outUpper->z) {
        const vec3 previousLower = *outLower;
        *outLower = *outUpper;
        *outUpper = previousLower;
    }
}

/**
 * pongPlayer_C070_wrh @ 0x820DC070 | size: 0x128
 *
 * Builds a 4x4 matrix from a position (+0x30) and a direction (+0x40) of the
 * source: the direction becomes row 2, the position row 3, and rows 0 and 1
 * are unit vectors perpendicular to it. Row 0 is perpendicular to the world Y
 * axis as well.
 */
extern "C" void pongPlayer_C070_wrh(vec3* dst, const void* srcMatrix) {
    const vec3 worldUp = { 0.0f, 1.0f, 0.0f, 0.0f };  // @ 0x825CB810

    dst[2] = FieldAt<vec3>(srcMatrix, 0x40);
    dst[3] = FieldAt<vec3>(srcMatrix, 0x30);
    dst[0] = NormalizeOrZero(Cross(worldUp, dst[2]));
    dst[1] = NormalizeOrZero(Cross(dst[2], dst[0]));
}

/**
 * pongPlayer_8740_wrh @ 0x820E8740 | size: 0xEC
 *
 * Writes how far a point must move on each axis to enter a box, 0 where it
 * already lies inside. Returns true when it is inside on all three axes. The
 * original masks out the fourth lane, which it does not write.
 */
extern "C" bool pongPlayer_8740_wrh(const vec3* pos, const vec3* boundMin,
                                    const vec3* boundMax, vec3* outDelta) {
    outDelta->x = DistanceIntoRange(pos->x, boundMin->x, boundMax->x);
    outDelta->y = DistanceIntoRange(pos->y, boundMin->y, boundMax->y);
    outDelta->z = DistanceIntoRange(pos->z, boundMin->z, boundMax->z);
    return outDelta->x == 0.0f && outDelta->y == 0.0f && outDelta->z == 0.0f;
}

/**
 * pongPlayer_8E28_2h @ 0x820E8E28 | size: 0x144
 *
 * True for a point inside the inner box, or inside the outer box and below the
 * plane that falls from the top of the box at its minimum Z to zero at its
 * maximum Z.
 */
extern "C" bool pongPlayer_8E28_2h(const vec3* pos) {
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
 * pongPlayer_62C0_g @ 0x821962C0 | size: 0x88
 *
 * Finishes the reset that m_unk1989 marks as pending, then sets the byte at
 * +0x86 of the opponent's bound to `enable`. Enabling also clears the vector
 * at +0xD0 of that bound.
 */
extern "C" void pongPlayer_62C0_g(pongPlayer* self, uint8_t enable) {
    if (self->m_unk1989) {
        self->m_unk1989 = 0;
        self->m_unk1970 = 0.0f;
        self->m_unk1974 = 0.0f;
        self->m_unk19AC = 0.0f;
        FieldAt<uint8_t>(self->m_pOpponent->m_pPhysicsBound, 0x40) |= 1;
        self->m_unk19ED = 0;
    }

    if (!self->m_pOpponent)
        return;

    void* bound = self->m_pOpponent->m_pPhysicsBound;
    if (enable) {
        FieldAt<vec3>(bound, 0xD0) = {};
        FieldAt<uint8_t>(bound, 0x86) = 1;
    } else {
        FieldAt<uint8_t>(bound, 0x86) = 0;
    }
}
