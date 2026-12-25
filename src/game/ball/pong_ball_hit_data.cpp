/**
 * pong_ball_hit_data.cpp — The data of a shot: spin, reset and reading from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that compute shots are in pong_player_shot.cpp.
 */

#include "game/data/gd_char_data.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/data/xml_enum_types.hpp"
#include "rage/data/serialized_fields.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_network_io.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/table_dims.hpp"
#include "pong_ball.hpp"
#include "rage/math/refined_estimate.hpp"

#include <cmath>
#include <cstring>
#include <new>

// More type descriptors, used by address like those in xml_data_node.hpp.

extern uint8_t g_pongBallHitDataIsServe;  // @ 0x8260648D  receives IsServe while an element is read

extern void* g_pActiveCamera;        // @ 0x8271A32C
extern float g_spinTilt;             // @ 0x82606498  angle about X given to every spin, 0 in the image

extern "C" void xmlNodeStruct_BaseInitialize(void* node);  // @ 0x821A8988
float SafeAcos(float x);                 // @ 0x8227DD20
extern int32_t ActiveCamera_IsFirstShotSet(void* matchConfig);  // @ 0x821E7CC0 (was pongPlayer_7CC0_g)
extern void Vector_RotateX(float* vec, float angle);       // @ 0x8223AB00


namespace {
constexpr float kTwoPi = 6.28318548f;  // @ 0x8202C02C
}

/** pongBallHitData::Construct @ 0x821D5E70 | size: 0x100 (was game_5E70) */
pongBallHitData* pongBallHitData::Construct() {
    constexpr uint32_t kVtable = 0x8203E59C;

    m_pVtable = kVtable;
    std::memset(m_reservedAfterVtable, 0, sizeof(m_reservedAfterVtable));
    new (&m_quality) netBallHitData();  // +0x10 to +0xC8 are what is sent over the network

    m_swingState = 0;
    m_isLocked = 0;
    m_isLockingEnabled = 0;
    m_bUseFixedTarget = 1;
    m_tableTargetError = {};
    m_tableTargetKick = {};
    m_tableTargetPos[0] = 0.0f;
    m_tableTargetPos[1] = 0.0f;
    m_reservedAfterTableTargetPos[0] = m_reservedAfterTableTargetPos[1] = m_reservedAfterTableTargetPos[3] = 0.0f;
    m_reservedAfterTableTargetPos[2] = 0.5f;
    m_fixedTarget = {};
    m_forceIncrease = 0.0f;
    m_hitElapsedTime = -1.0f;
    m_reservedAfterHitElapsedTime = 0;
    m_targetMaxError = 1.0f;
    m_maxPitch = 1.134464f;  // @ 0x82079FC0
    m_pitch = 0.0f;
    m_isAimPushed = m_isSpecialtySwing = m_isFocusShot = 0;
    m_finalSpeed = 0.0f;
    m_pacedSpeed = 0.0f;
    m_isNetHit = 0;
    return this;
}

/** pongBallHitData::CopyFrom @ 0x821D3FC8 | size: 0x144 (was gdCharIntensityFactors_3FC8_p46) */
pongBallHitData* pongBallHitData::CopyFrom(const pongBallHitData& other) {
    std::memcpy(m_reservedAfterVtable, other.m_reservedAfterVtable, sizeof(m_reservedAfterVtable));
    SentData() = other.SentData();
    m_swingState       = other.m_swingState;
    m_isLocked         = other.m_isLocked;
    m_isLockingEnabled = other.m_isLockingEnabled;
    m_side             = other.m_side;
    m_isServeMeterLeft = other.m_isServeMeterLeft;
    m_bUseFixedTarget  = other.m_bUseFixedTarget;
    m_tableTargetError = other.m_tableTargetError;
    m_tableTargetKick  = other.m_tableTargetKick;
    m_tableTargetPos[0] = other.m_tableTargetPos[0];
    m_tableTargetPos[1] = other.m_tableTargetPos[1];
    for (int i = 0; i < 4; ++i)
        m_reservedAfterTableTargetPos[i] = other.m_reservedAfterTableTargetPos[i];
    m_fixedTarget    = other.m_fixedTarget;
    m_forceIncrease  = other.m_forceIncrease;
    m_hitElapsedTime = other.m_hitElapsedTime;
    m_reservedAfterHitElapsedTime         = other.m_reservedAfterHitElapsedTime;
    m_serveSpinFraction = other.m_serveSpinFraction;
    m_aimDistance    = other.m_aimDistance;
    m_targetMaxError = other.m_targetMaxError;
    m_maxPitch       = other.m_maxPitch;
    m_pitch          = other.m_pitch;
    m_isAimPushed = other.m_isAimPushed;
    m_isSpecialtySwing = other.m_isSpecialtySwing;
    m_isFocusShot = other.m_isFocusShot;
    m_distanceFactor = other.m_distanceFactor;
    m_finalSpeed = other.m_finalSpeed;
    m_pacedSpeed = other.m_pacedSpeed;
    m_isNetHit = other.m_isNetHit;
    return this;
}

/** Equality of two pairs of vectors. @ 0x821D4F80 | size: 0x90 (was gdBallPredictData_4F80_2hr) */
bool VectorPair_IsEqual(const vec3* first, const vec3* second) {
    const auto isEqual = [](const vec3& a, const vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    return isEqual(second[0], first[0]) && isEqual(second[1], first[1]);
}

/**
 * netBallHitData_IsEqual @ 0x821D5290 | size: 0x2A4 (was gdBallPredictData_5290_fw)
 *
 * Of the flags only the upper four count.
 */
bool netBallHitData_IsEqual(const netBallHitData* first, const netBallHitData* second) {
    const auto isEqual = [](const float (&a)[4], const float (&b)[4]) {
        return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
    };
    return isEqual(second->m_qualityAndForces, first->m_qualityAndForces) && isEqual(second->m_worldTargetPos, first->m_worldTargetPos)
        && second->m_kickPitchOffset == first->m_kickPitchOffset
        && VectorPair_IsEqual(reinterpret_cast<const vec3*>(second->m_spinAxis),
                              reinterpret_cast<const vec3*>(first->m_spinAxis))
        && isEqual(second->m_ballPos, first->m_ballPos) && isEqual(second->m_paddleVelocity, first->m_paddleVelocity)
        && second->m_postHitSpeed == first->m_postHitSpeed && second->m_gamePace == first->m_gamePace
        && second->m_serveMeterValue == first->m_serveMeterValue && second->m_elasticity == first->m_elasticity
        && second->m_extraCornerBounceAngle == first->m_extraCornerBounceAngle && second->m_gravity == first->m_gravity
        && second->m_hitZone == first->m_hitZone && second->m_swingType == first->m_swingType
        && isEqual(second->m_serveHitVelocity, first->m_serveHitVelocity) && isEqual(second->m_serveHitAngularVelocity, first->m_serveHitAngularVelocity)
        && second->m_rallyCount == first->m_rallyCount && second->m_servesThisGame == first->m_servesThisGame
        && second->m_gameCount == first->m_gameCount && ((second->m_flags ^ first->m_flags) & 0xF000) == 0;
}

/** pongBallHitData::pongBallHitData @ 0x821E6318 | size: 0x158 (was atSingleton_6318_w) */
pongBallHitData::pongBallHitData(const pongBallHitData& other) {
    memcpy(this, &other, sizeof(*this));
}

/** pongBallHitData::Reset @ 0x821D5F70 | size: 0xE0 (was pongPlayer_5F70_g) */
void pongBallHitData::Reset() {
    m_targetMaxError = 1.0f;
    m_swingState = 0;
    m_isServeMeterLeft = 0;
    m_tableTargetError = {};
    m_tableTargetKick = {};
    m_tableTargetPos[1] = 0.0f;
    m_tableTargetPos[0] = 0.0f;
    m_reservedAfterTableTargetPos[0] = m_reservedAfterTableTargetPos[1] = m_reservedAfterTableTargetPos[3] = 0.0f;
    m_reservedAfterTableTargetPos[2] = 0.5f;
    m_fixedTarget = {};
    m_forceIncrease = 0.0f;
    m_hitElapsedTime = -1.0f;
    m_pitch = 0.0f;
    ResetBallHitState(&m_quality);
    m_serveSpinFraction = 0.0f;
    m_distanceFactor = 0.0f;
    m_isAimPushed = 0;
    m_finalSpeed = 0.0f;
    m_isFocusShot = 0;
    m_pacedSpeed = 0.0f;
    m_isNetHit = 0;
    m_bUseFixedTarget = 1;
}

// ── Spin ────────────────────────────────────────────────────────────────────

/** Vector_ClampLength @ 0x821D4EA0 | size: 0xE0 (was pongPlayer_4EA0_g) */
void Vector_ClampLength(vec3* vector, float minimum, float maximum) {
    const float lengthSquared = vector->x * vector->x + vector->y * vector->y + vector->z * vector->z;
    float limit;
    if (lengthSquared > maximum * maximum) {
        limit = maximum;
    } else if (lengthSquared < minimum * minimum) {
        if (!(lengthSquared > 1e-12f)) {
            vector->x = 0.0f;
            vector->y = minimum;
            vector->z = 0.0f;
            return;
        }
        limit = minimum;
    } else {
        return;
    }
    const float scale = (lengthSquared == 0.0f ? 0.0f : 1.0f / std::sqrt(lengthSquared)) * limit;
    vector->x *= scale;
    vector->y *= scale;
    vector->z *= scale;
    vector->w *= scale;
}

/** pongBallHitData::GetSpinDirection @ 0x821D5998 | size: 0x140 (was fxBallSplash2D_5998_g). Equal strengths count as Y. */
pongBallHitData::SpinDirection pongBallHitData::GetSpinDirection() const {
    const float x = m_spinAxis.x;
    const float y = m_spinAxis.y;
    const bool hasX = std::fabs(x) > 0.0f;
    const bool hasY = std::fabs(y) > 0.0f;
    if (hasX && (!hasY || std::fabs(x) > std::fabs(y)))
        return x > 0.0f ? SPIN_POSITIVE_X : SPIN_NEGATIVE_X;
    if (hasY)
        return y > 0.0f ? SPIN_POSITIVE_Y : SPIN_NEGATIVE_Y;
    return SPIN_NEGATIVE_X;
}

/** pongBallHitData::Get5938 @ 0x821D5938 | size: 0x5C */
float pongBallHitData::Get5938() const {
    switch (m_swingType) {
    case 7:
    case 8:
    case 9:
        return 10.0f;  // @ 0x825C8A50
    case 10:
        return 7.5f;   // @ 0x825C75E8
    default:
        return 9.5f;   // @ 0x825C75DC
    }
}

/** pongBallHitData::GetAngularVelocity @ 0x821D5010 | size: 0x118 (was pongPlayer_5010_g) */
void pongBallHitData::GetAngularVelocity(const vec3* spinAxis, vec3* outVelocity, const pongBallHitData* shot,
                                         bool alongShot) {
    const float speed = g_pCharDataMgr->m_pLimits->GetRevolutions(
        shot->GetSpinDirection(), shot->m_swingType, (shot->m_flags & kFlagServe) != 0) * kTwoPi;
    outVelocity->x = spinAxis->x * speed;
    outVelocity->y = spinAxis->y * speed;
    outVelocity->z = spinAxis->z * speed;
    outVelocity->w = spinAxis->w * speed;
    Vector_RotateX(&outVelocity->x, g_spinTilt);

    if (!(shot->m_ballPos.z > 0.0f)) {
        outVelocity->x = -outVelocity->x;
        outVelocity->y = -outVelocity->y;
        outVelocity->z = -outVelocity->z;
    }
    if (!static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera)))
        outVelocity->y = -outVelocity->y;
    if (alongShot)
        shot->TurnAlongShot(outVelocity);
}

/**
 * a x b in all four lanes, as the vector unit does it: the second product is not rounded. The fourth lane is
 * the rounding error of a.w * b.w.
 */
static vec3 CrossInAllLanes(const vec3& a, const vec3& b) {
    return {
        __builtin_fmaf(-a.z, b.y, a.y * b.z),
        __builtin_fmaf(-a.x, b.z, a.z * b.x),
        __builtin_fmaf(-a.y, b.x, a.x * b.y),
        __builtin_fmaf(-a.w, b.w, a.w * b.w),
    };
}

/**
 * pongBallHitData::TurnAlongShot @ 0x82282E70 | size: 0x270 (was phBoundCapsule_2E70_fw)
 *
 * X of the spin becomes a rotation about the horizontal axis across the way
 * from the ball to its target; it turns the same way for both players. Y
 * stays.
 */
void pongBallHitData::TurnAlongShot(vec3* spin) const {
    vec3 axis = {m_worldTargetPos.x - m_ballPos.x, 0.0f, m_worldTargetPos.z - m_ballPos.z,
                 m_worldTargetPos.w - m_ballPos.w};
    const float scale = rage::RefinedInverseRoot(axis.x * axis.x + axis.z * axis.z);
    const vec3 way = {axis.x * scale, axis.y * scale, axis.z * scale, axis.w * scale};

    // The angle to the long axis of the table. The original asks for it and does not use the answer.
    const pongTableDims& table = *TableDims();
    const float quarter = table.m_extentZ * 0.25f;  // @ 0x825C8080
    const vec3 alongTable = {0.0f, table.m_surfaceY - table.m_surfaceY, -quarter - quarter, 0.0f};
    const float tableScale = rage::RefinedInverseRoot(alongTable.y * alongTable.y + alongTable.z * alongTable.z);
    SafeAcos(way.x * (alongTable.x * tableScale) + way.y * (alongTable.y * tableScale) +
             way.z * (alongTable.z * tableScale));

    axis.x = 0.0f;
    axis.y = 1.0f;
    axis.z = 0.0f;
    const vec3 across = m_ballPos.z > 0.0f ? CrossInAllLanes(way, axis) : CrossInAllLanes(axis, way);
    *spin = {across.x * spin->x, spin->y, across.z * spin->x, across.w * spin->x};
}

/** pongBallHitData::SetSpin @ 0x821D6360 | size: 0x84 (was pongPlayer_6360_g) */
void pongBallHitData::SetSpin(const float presses[4]) {
    m_spinAxis.x = presses[3] - presses[2];
    m_spinAxis.z = 0.0f;
    m_spinAxis.y = presses[0] - presses[1];
    Vector_ClampLength(&m_spinAxis, 0.0f, 1.0f);
    GetAngularVelocity(&m_spinAxis, &m_spinVelocity, this, true);
}

/** pongBallHitData::AddSpin @ 0x821D63E8 | size: 0x88 (was pongPlayer_63E8_g) */
void pongBallHitData::AddSpin(const float presses[4], float /*least*/, float most) {
    m_spinAxis.y += presses[0] - presses[1];
    m_spinAxis.x += presses[3] - presses[2];
    Vector_ClampLength(&m_spinAxis, 0.0f, most);
    GetAngularVelocity(&m_spinAxis, &m_spinVelocity, this, true);
}

/**
 * pongBallHitData::OnFieldsLoaded @ 0x821D6900 | size: 0x30
 *
 * Replaces all flags by the IsServe that was read and kFlagLoaded.
 */
void pongBallHitData::OnFieldsLoaded() {
    m_flags = static_cast<uint16_t>((g_pongBallHitDataIsServe ? kFlagServe : 0) | kFlagLoaded);
    ClearSerializedFields();
}

/** pongBallHitData::IsType @ 0x821D65C0 | size: 0x48 */
bool pongBallHitData::IsType(uint32_t typeId) {
    constexpr uint32_t kTypeBallHitData = 0x825C761C;
    return IsTypeOrBase(typeId, kTypeBallHitData);
}

/** pongBallHitData::GetKey @ 0x821D65B0 | size: 0xC */
const char* pongBallHitData::GetKey() {
    return "pongBallHitData";  // @ 0x8203E464
}

/**
 * pongBallHitData::RegisterFields @ 0x821D6608 | size: 0x2F8
 *
 * IsServe is a flag bit, so it is read and written through a global byte.
 */
void pongBallHitData::RegisterFields() {
    const auto add = [this](const char* name, void* field, const void* type) {
        RegisterSerializedField(this, name, field, type, 0);
    };
    add("Quality", &m_quality, &g_floatFieldType);
    add("Force", &m_force, &g_floatFieldType);
    add("HitForce", &m_hitForce, &g_floatFieldType);
    add("WorldTgtPos", &m_worldTargetPos, &g_vectorFieldType);
    add("KickPitchOffset", &m_kickPitchOffset, &g_xmlType_Int);
    add("BallPos", &m_ballPos, &g_vectorFieldType);
    add("PaddleVel", &m_paddleVelocity, &g_vectorFieldType);
    add("HitElapsedTime", &m_hitElapsedTime, &g_floatFieldType);
    add("PostHitSpeed", &m_postHitSpeed, &g_floatFieldType);
    add("GamePace", &m_gamePace, &g_floatFieldType);
    add("ServeMeterVal", &m_serveMeterValue, &g_floatFieldType);
    add("Elasticity", &m_elasticity, &g_floatFieldType);
    add("ExtraCornerBounceAngle", &m_extraCornerBounceAngle, &g_floatFieldType);
    add("Gravity", &m_gravity, &g_floatFieldType);
    add("HitZone", &m_hitZone, &g_hitZoneFieldType);
    add("SwingType", &m_swingType, &g_swingTypeFieldType);

    g_pongBallHitDataIsServe = (m_flags & kFlagServe) ? 1 : 0;
    add("IsServe", &g_pongBallHitDataIsServe, &g_boolFieldType);

    add("SpinAxis", &m_spinAxis, &g_vectorFieldType);
    add("ServeHitVel", &m_serveHitVelocity, &g_vectorFieldType);
    add("ServeHitAngVel", &m_serveHitAngularVelocity, &g_vectorFieldType);
    add("TableTgtPos", m_tableTargetPos, &g_vector2FieldType);
    add("TableTgtError", &m_tableTargetError, &g_vectorFieldType);
    add("TableTgtKick", &m_tableTargetKick, &g_vectorFieldType);
    add("TgtMaxError", &m_targetMaxError, &g_floatFieldType);
}
