/**
 * pong_network_io.cpp — ball-hit state in network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_io.hpp"

#include <algorithm>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/ball/pong_ball.hpp"
#include "anim/pcr_swing.hpp"
#include "game/ball/pong_ball_hit_data.hpp"

using rage::datBitBuffer;


namespace {

// Reads by way of `value`. When the buffer has run out, the field gets the last
// value that was read, as in the original.
void ReadFloatField(datBitBuffer& buffer, float& value, float* field) {
    buffer.ReadFloat(&value);
    *field = value;
}

} // namespace

/**
 * ResetBallHitState @ 0x821D51C8 | size: 0xC8
 *
 * m_spinNetworkingValue, m_serveMeterValue and m_extraCornerBounceAngle are not touched.
 */
void ResetBallHitState(void* ballHitState) {
    auto* state = static_cast<netBallHitState*>(ballHitState);

    state->m_qualityAndForces[0] = 1.0f;
    state->m_qualityAndForces[1] = 0.0f;
    state->m_qualityAndForces[2] = 0.0f;
    for (float* vec : {state->m_worldTargetPos, state->m_spinAxis, state->m_ballPos, state->m_paddleVelocity,
                       state->m_serveHitVelocity, state->m_serveHitAngularVelocity}) {
        std::fill_n(vec, 4, 0.0f);
    }
    state->m_kickPitchOffset = 0;
    state->m_postHitSpeed = 0.0f;
    state->m_gamePace = 0.0f;
    state->m_elasticity = 1.0f;
    state->m_gravity = g_shotGravity;
    state->m_hitZone = HIT_ZONE_FH;
    state->m_swingType = pongBallHitData::SWING_NONE;
    state->m_rallyCount = 0;
    state->m_servesThisGame = -1;
    state->m_gameCount = 0;
    state->m_flags = 0;
}

/**
 * WriteVector3ToNetwork @ 0x821D9BB8 | size: 0x54
 */
void WriteVector3ToNetwork(void* client, void* vec3Data) {
    auto* buffer = static_cast<datBitBuffer*>(client);
    const float* vec = static_cast<const float*>(vec3Data);
    buffer->AppendFloat(vec[0]);
    buffer->AppendFloat(vec[1]);
    buffer->AppendFloat(vec[2]);
}

/**
 * ReadVector3FromNetwork @ 0x821D9B40 | size: 0x78
 */
void ReadVector3FromNetwork(void* client, void* outVec3) {
    auto* buffer = static_cast<datBitBuffer*>(client);
    float* vec = static_cast<float*>(outVec3);
    float value = 0.0f;
    ReadFloatField(*buffer, value, &vec[0]);
    ReadFloatField(*buffer, value, &vec[1]);
    ReadFloatField(*buffer, value, &vec[2]);
}

/**
 * WriteBallHitDataToNetwork @ 0x821D5738 | size: 0x1FC
 */
void WriteBallHitDataToNetwork(void* ballHitData, void* client) {
    auto* state = static_cast<netBallHitState*>(ballHitData);
    auto* buffer = static_cast<datBitBuffer*>(client);

    WriteVector3ToNetwork(client, state->m_qualityAndForces);
    WriteVector3ToNetwork(client, state->m_worldTargetPos);
    WriteVector3ToNetwork(client, state->m_spinAxis);
    WriteVector3ToNetwork(client, state->m_spinNetworkingValue);
    WriteVector3ToNetwork(client, state->m_ballPos);
    WriteVector3ToNetwork(client, state->m_paddleVelocity);
    buffer->AppendFloat(state->m_gamePace);
    buffer->AppendFloat(state->m_postHitSpeed);
    buffer->AppendSigned(static_cast<int8_t>(state->m_kickPitchOffset), 8);
    buffer->AppendFloat(state->m_elasticity);
    buffer->AppendFloat(state->m_extraCornerBounceAngle);
    buffer->AppendFloat(state->m_gravity);
    buffer->AppendUnsigned(static_cast<uint8_t>(state->m_hitZone), 8);
    buffer->AppendUnsigned(static_cast<uint8_t>(state->m_swingType), 8);
    buffer->AppendUnsigned(state->m_rallyCount, 16);
    buffer->AppendSigned(state->m_servesThisGame, 16);
    buffer->AppendUnsigned(state->m_gameCount, 8);
    buffer->AppendUnsigned(state->m_flags, 16);

    if ((state->m_flags & netBallHitState::kHasExtraVectors) != 0) {
        buffer->AppendFloat(state->m_serveMeterValue);
        WriteVector3ToNetwork(client, state->m_serveHitVelocity);
        WriteVector3ToNetwork(client, state->m_serveHitAngularVelocity);
    }
}

/**
 * ReadBallHitDataFromNetwork @ 0x821D5538 | size: 0x200
 *
 * Reads what WriteBallHitDataToNetwork wrote, in the same order.
 */
void ReadBallHitDataFromNetwork(void* ballHitData, void* client) {
    auto* state = static_cast<netBallHitState*>(ballHitData);
    auto* buffer = static_cast<datBitBuffer*>(client);
    float value = 0.0f;

    ReadFloatField(*buffer, value, &state->m_qualityAndForces[0]);
    ReadFloatField(*buffer, value, &state->m_qualityAndForces[1]);
    ReadFloatField(*buffer, value, &state->m_qualityAndForces[2]);
    ReadVector3FromNetwork(client, state->m_worldTargetPos);
    ReadVector3FromNetwork(client, state->m_spinAxis);
    ReadVector3FromNetwork(client, state->m_spinNetworkingValue);
    ReadVector3FromNetwork(client, state->m_ballPos);
    ReadVector3FromNetwork(client, state->m_paddleVelocity);
    ReadFloatField(*buffer, value, &state->m_gamePace);
    ReadFloatField(*buffer, value, &state->m_postHitSpeed);
    int8_t signedByte = 0;
    buffer->ReadS8(&signedByte);
    ReadFloatField(*buffer, value, &state->m_elasticity);
    ReadFloatField(*buffer, value, &state->m_extraCornerBounceAngle);
    ReadFloatField(*buffer, value, &state->m_gravity);
    uint8_t hitZone = 0;
    uint8_t swingType = 0;
    buffer->ReadU8(&hitZone, 8);
    buffer->ReadU8(&swingType, 8);
    buffer->ReadU16(&state->m_rallyCount, 16);
    buffer->ReadS16(&state->m_servesThisGame);
    buffer->ReadU8(&state->m_gameCount, 8);
    buffer->ReadU16(&state->m_flags, 16);

    if ((state->m_flags & netBallHitState::kHasExtraVectors) != 0) {
        ReadFloatField(*buffer, value, &state->m_serveMeterValue);
        ReadVector3FromNetwork(client, state->m_serveHitVelocity);
        ReadVector3FromNetwork(client, state->m_serveHitAngularVelocity);
    }

    state->m_hitZone = hitZone;
    state->m_swingType = swingType;
    state->m_kickPitchOffset = signedByte;
}
