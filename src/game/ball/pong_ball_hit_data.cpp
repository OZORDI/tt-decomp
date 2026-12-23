/**
 * pong_ball_hit_data.cpp — The data of a shot: spin, reset and reading from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that compute shots are in pong_player_shot.cpp.
 */

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_enum_types.hpp"
#include "rage/data/serialized_fields.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_network_io.hpp"
#include "pong_ball.hpp"

#include <cmath>
#include <cstring>
#include <new>

// More type descriptors, used by address like those in xml_data_node.hpp.

extern uint8_t g_pongBallHitDataIsServe;  // @ 0x8260648D  receives IsServe while an element is read

extern void* g_pCharDataMgr;         // @ 0x8271A2E4
extern void* g_pMatchConfig;         // @ 0x8271A32C
extern float g_spinTilt;             // @ 0x82606498  angle about X given to every spin, 0 in the image

extern "C" void xmlNodeStruct_BaseInitialize(void* node);  // @ 0x821A8988
extern int32_t pongPlayer_7CC0_g(void* matchConfig);       // @ 0x821E7CC0
extern void Vector_RotateX(float* vec, float angle);       // @ 0x8223AB00

extern void util_6470(void* to, const void* from);         // @ 0x821E6470  assignment of netBallHitData

namespace {
constexpr float kTwoPi = 6.28318548f;  // @ 0x8202C02C
}

/** pongBallHitData::Construct @ 0x821D5E70 | size: 0x100 (was game_5E70) */
pongBallHitData* pongBallHitData::Construct() {
    constexpr uint32_t kVtable = 0x8203E59C;

    m_pVtable = kVtable;
    std::memset(_pad004, 0, sizeof(_pad004));
    new (&m_quality) netBallHitData();  // +0x10 to +0xC8 are what is sent over the network

    m_unk0D0 = 0;
    m_isLocked = 0;
    m_isLockingEnabled = 0;
    m_bUseFixedTarget = 1;
    m_tableTargetError = {};
    m_tableTargetKick = {};
    m_tableTargetPos[0] = 0.0f;
    m_tableTargetPos[1] = 0.0f;
    m_unk110[0] = m_unk110[1] = m_unk110[3] = 0.0f;
    m_unk110[2] = 0.5f;
    m_fixedTarget = {};
    m_unk130 = 0.0f;
    m_hitElapsedTime = -1.0f;
    m_unk138 = 0;
    m_targetMaxError = 1.0f;
    m_unk148 = 1.134464f;  // @ 0x82079FC0
    m_unk14C = 0.0f;
    m_unk150[0] = m_unk150[1] = m_unk150[2] = 0;
    m_unk158 = 0.0f;
    m_unk15C = 0.0f;
    m_unk160 = 0;
    return this;
}

/** pongBallHitData::CopyFrom @ 0x821D3FC8 | size: 0x144 (was gdCharIntensityFactors_3FC8_p46) */
pongBallHitData* pongBallHitData::CopyFrom(const pongBallHitData& other) {
    std::memcpy(_pad004, other._pad004, sizeof(_pad004));
    util_6470(&m_quality, &other.m_quality);
    m_unk0D0           = other.m_unk0D0;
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
        m_unk110[i] = other.m_unk110[i];
    m_fixedTarget    = other.m_fixedTarget;
    m_unk130         = other.m_unk130;
    m_hitElapsedTime = other.m_hitElapsedTime;
    m_unk138         = other.m_unk138;
    m_unk13C         = other.m_unk13C;
    m_unk140         = other.m_unk140;
    m_targetMaxError = other.m_targetMaxError;
    m_unk148         = other.m_unk148;
    m_unk14C         = other.m_unk14C;
    for (int i = 0; i < 3; ++i)
        m_unk150[i] = other.m_unk150[i];
    m_unk154 = other.m_unk154;
    m_unk158 = other.m_unk158;
    m_unk15C = other.m_unk15C;
    m_unk160 = other.m_unk160;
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
    return isEqual(second->m_vec00, first->m_vec00) && isEqual(second->m_vec10, first->m_vec10)
        && second->m_unk20 == first->m_unk20
        && VectorPair_IsEqual(reinterpret_cast<const vec3*>(second->m_vec30),
                              reinterpret_cast<const vec3*>(first->m_vec30))
        && isEqual(second->m_vec50, first->m_vec50) && isEqual(second->m_vec60, first->m_vec60)
        && second->m_unk70 == first->m_unk70 && second->m_unk74 == first->m_unk74
        && second->m_unk78 == first->m_unk78 && second->m_unk7C == first->m_unk7C
        && second->m_unk80 == first->m_unk80 && second->m_unk84 == first->m_unk84
        && second->m_unk88 == first->m_unk88 && second->m_unk8C == first->m_unk8C
        && isEqual(second->m_vec90, first->m_vec90) && isEqual(second->m_vecA0, first->m_vecA0)
        && second->m_unkB0 == first->m_unkB0 && second->m_unkB2 == first->m_unkB2
        && second->m_unkB4 == first->m_unkB4 && ((second->m_flags ^ first->m_flags) & 0xF000) == 0;
}

/** pongBallHitData::pongBallHitData @ 0x821E6318 | size: 0x158 (was atSingleton_6318_w) */
pongBallHitData::pongBallHitData(const pongBallHitData& other) {
    memcpy(this, &other, sizeof(*this));
}

/** pongBallHitData::Reset @ 0x821D5F70 | size: 0xE0 (was pongPlayer_5F70_g) */
void pongBallHitData::Reset() {
    m_targetMaxError = 1.0f;
    m_unk0D0 = 0;
    m_isServeMeterLeft = 0;
    m_tableTargetError = {};
    m_tableTargetKick = {};
    m_tableTargetPos[1] = 0.0f;
    m_tableTargetPos[0] = 0.0f;
    m_unk110[0] = m_unk110[1] = m_unk110[3] = 0.0f;
    m_unk110[2] = 0.5f;
    m_fixedTarget = {};
    m_unk130 = 0.0f;
    m_hitElapsedTime = -1.0f;
    m_unk14C = 0.0f;
    ResetBallHitState(&m_quality);
    m_unk13C = 0.0f;
    m_unk154 = 0.0f;
    m_unk150[0] = 0;
    m_unk158 = 0.0f;
    m_unk150[2] = 0;
    m_unk15C = 0.0f;
    m_unk160 = 0;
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
    vector->_pad *= scale;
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

/**
 * gdSpin_GetRevolutions @ 0x8220E1B0 | size: 0x174 (was util_E1B0)
 *
 * Revolutions per second of a spin at full strength, from the settings at
 * +0x14 of the character data manager. Swings of type 8 and 9 share theirs,
 * and spin along either direction of Y is the same.
 */
float gdSpin_GetRevolutions(const void* settings, uint32_t direction, int32_t swingType, bool isServe) {
    const float* const rates = reinterpret_cast<const float*>(static_cast<const uint8_t*>(settings) + 0x10);
    // Index of the rate for each direction, one row per kind of shot.
    static const uint8_t kRateIndex[4][4] = {
        {9, 10, 11, 11},  // serves, +0x34 on
        {6, 7, 8, 8},     // type 10, +0x28 on
        {3, 4, 5, 5},     // types 8 and 9, +0x1C on
        {0, 1, 2, 2},     // other swings, +0x10 on
    };
    if (direction > pongBallHitData::SPIN_NEGATIVE_Y)
        return rates[0];
    const int row = isServe ? 0 : swingType == 10 ? 1 : swingType == 9 || swingType == 8 ? 2 : 3;
    return rates[kRateIndex[row][direction]];
}

/** pongBallHitData::GetAngularVelocity @ 0x821D5010 | size: 0x118 (was pongPlayer_5010_g) */
void pongBallHitData::GetAngularVelocity(const vec3* spinAxis, vec3* outVelocity, const pongBallHitData* shot,
                                         bool alongShot) {
    const void* settings = *reinterpret_cast<void**>(static_cast<uint8_t*>(g_pCharDataMgr) + 0x14);
    const float speed = gdSpin_GetRevolutions(settings, shot->GetSpinDirection(), shot->m_swingType,
                                               (shot->m_flags & kFlagServe) != 0) * kTwoPi;
    outVelocity->x = spinAxis->x * speed;
    outVelocity->y = spinAxis->y * speed;
    outVelocity->z = spinAxis->z * speed;
    outVelocity->_pad = spinAxis->_pad * speed;
    Vector_RotateX(&outVelocity->x, g_spinTilt);

    if (!(shot->m_ballPos.z > 0.0f)) {
        outVelocity->x = -outVelocity->x;
        outVelocity->y = -outVelocity->y;
        outVelocity->z = -outVelocity->z;
    }
    if (!static_cast<uint8_t>(pongPlayer_7CC0_g(g_pMatchConfig)))
        outVelocity->y = -outVelocity->y;
    if (alongShot)
        shot->TurnAlongShot(outVelocity);
}

/**
 * pongBallHitData::TurnAlongShot @ 0x82282E70 | size: 0x270 (was phBoundCapsule_2E70_fw)
 *
 * X of the spin becomes a rotation about the horizontal axis across the way
 * from the ball to its target; it turns the same way for both players. Y
 * stays. The original also computes the angle
 * between that way and the long axis of the table, and does not use it.
 */
void pongBallHitData::TurnAlongShot(vec3* spin) const {
    float wayX = m_worldTargetPos.x - m_ballPos.x;
    float wayZ = m_worldTargetPos.z - m_ballPos.z;
    const float lengthSquared = wayX * wayX + wayZ * wayZ;
    const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / std::sqrt(lengthSquared);
    wayX *= scale;
    wayZ *= scale;

    // The upward axis times the way, or the reverse for a shot from the far side.
    const float strength = m_ballPos.z > 0.0f ? -spin->x : spin->x;
    spin->x = wayZ * strength;
    spin->z = -wayX * strength;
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
