/**
 * pong_ball_hit_data.cpp — Reading a shot from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that compute shots are in pong_player_shot.cpp.
 */

#include "game/data/xml_data_node.hpp"
#include "pong_ball.hpp"

// More type descriptors, used by address like those in xml_data_node.hpp.
extern void* g_vector2FieldType;     // @ 0x825CAF98
extern void* g_vectorFieldType;      // @ 0x825CAF9C
extern void* g_hitZoneFieldType;     // @ 0x825CB3E0
extern void* g_swingTypeFieldType;   // @ 0x825CB3E4

extern uint8_t g_pongBallHitDataIsServe;  // @ 0x8260648D  receives IsServe while an element is read

extern "C" void xmlNodeStruct_BaseInitialize(void* node);  // @ 0x821A8988

/**
 * pongBallHitData::OnFieldsLoaded @ 0x821D6900 | size: 0x30
 *
 * Replaces all flags by the IsServe that was read and kFlagLoaded.
 */
void pongBallHitData::OnFieldsLoaded() {
    m_flags = static_cast<uint16_t>((g_pongBallHitDataIsServe ? kFlagServe : 0) | kFlagLoaded);
    xmlNodeStruct_BaseInitialize(this);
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
