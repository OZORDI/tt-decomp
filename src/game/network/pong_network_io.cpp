/**
 * pong_network_io.cpp — ball-hit state in network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_io.hpp"

#include <algorithm>

#include "game/network/net_io_bit_buffer.hpp"

using rage::netBitBuffer;

extern const float g_floatConstant4;  // @ 0x825C7600 = -11.85f

namespace {

// A float is left alone when the buffer has run out. The original stores an
// uninitialised stack slot in that case.
void ReadFloatField(netBitBuffer& buffer, float* field) {
    buffer.ReadFloat(field);
}

} // namespace

/**
 * ResetBallHitState @ 0x821D51C8 | size: 0xC8
 *
 * m_vec40, m_unk78 and m_unk80 are not touched.
 */
void ResetBallHitState(void* ballHitState) {
    auto* state = static_cast<netBallHitState*>(ballHitState);

    state->m_vec00[0] = 1.0f;
    state->m_vec00[1] = 0.0f;
    state->m_vec00[2] = 0.0f;
    for (float* vec : {state->m_vec10, state->m_vec30, state->m_vec50, state->m_vec60,
                       state->m_vec90, state->m_vecA0}) {
        std::fill_n(vec, 4, 0.0f);
    }
    state->m_unk20 = 0;
    state->m_unk70 = 0.0f;
    state->m_unk74 = 0.0f;
    state->m_unk7C = 1.0f;
    state->m_unk84 = g_floatConstant4;
    state->m_unk88 = 1;
    state->m_unk8C = 0;
    state->m_unkB0 = 0;
    state->m_unkB2 = -1;
    state->m_unkB4 = 0;
    state->m_flags = 0;
}

/**
 * WriteVector3ToNetwork @ 0x821D9BB8 | size: 0x54
 */
void WriteVector3ToNetwork(void* client, void* vec3Data) {
    auto* buffer = static_cast<netBitBuffer*>(client);
    const float* vec = static_cast<const float*>(vec3Data);
    buffer->AppendFloat(vec[0]);
    buffer->AppendFloat(vec[1]);
    buffer->AppendFloat(vec[2]);
}

/**
 * ReadVector3FromNetwork @ 0x821D9B40 | size: 0x78
 */
void ReadVector3FromNetwork(void* client, void* outVec3) {
    auto* buffer = static_cast<netBitBuffer*>(client);
    float* vec = static_cast<float*>(outVec3);
    ReadFloatField(*buffer, &vec[0]);
    ReadFloatField(*buffer, &vec[1]);
    ReadFloatField(*buffer, &vec[2]);
}

/**
 * WriteBallHitDataToNetwork @ 0x821D5738 | size: 0x1FC
 */
void WriteBallHitDataToNetwork(void* ballHitData, void* client) {
    auto* state = static_cast<netBallHitState*>(ballHitData);
    auto* buffer = static_cast<netBitBuffer*>(client);

    WriteVector3ToNetwork(client, state->m_vec00);
    WriteVector3ToNetwork(client, state->m_vec10);
    WriteVector3ToNetwork(client, state->m_vec30);
    WriteVector3ToNetwork(client, state->m_vec40);
    WriteVector3ToNetwork(client, state->m_vec50);
    WriteVector3ToNetwork(client, state->m_vec60);
    buffer->AppendFloat(state->m_unk74);
    buffer->AppendFloat(state->m_unk70);
    buffer->AppendSigned(static_cast<int8_t>(state->m_unk20), 8);
    buffer->AppendFloat(state->m_unk7C);
    buffer->AppendFloat(state->m_unk80);
    buffer->AppendFloat(state->m_unk84);
    buffer->AppendUnsigned(static_cast<uint8_t>(state->m_unk88), 8);
    buffer->AppendUnsigned(static_cast<uint8_t>(state->m_unk8C), 8);
    buffer->AppendUnsigned(state->m_unkB0, 16);
    buffer->AppendSigned(state->m_unkB2, 16);
    buffer->AppendUnsigned(state->m_unkB4, 8);
    buffer->AppendUnsigned(state->m_flags, 16);

    if ((state->m_flags & netBallHitState::kHasExtraVectors) != 0) {
        buffer->AppendFloat(state->m_unk78);
        WriteVector3ToNetwork(client, state->m_vec90);
        WriteVector3ToNetwork(client, state->m_vecA0);
    }
}

/**
 * ReadBallHitDataFromNetwork @ 0x821D5538 | size: 0x200
 *
 * Reads what WriteBallHitDataToNetwork wrote, in the same order.
 */
void ReadBallHitDataFromNetwork(void* ballHitData, void* client) {
    auto* state = static_cast<netBallHitState*>(ballHitData);
    auto* buffer = static_cast<netBitBuffer*>(client);

    ReadVector3FromNetwork(client, state->m_vec00);
    ReadVector3FromNetwork(client, state->m_vec10);
    ReadVector3FromNetwork(client, state->m_vec30);
    ReadVector3FromNetwork(client, state->m_vec40);
    ReadVector3FromNetwork(client, state->m_vec50);
    ReadVector3FromNetwork(client, state->m_vec60);
    ReadFloatField(*buffer, &state->m_unk74);
    ReadFloatField(*buffer, &state->m_unk70);
    int8_t signedByte = 0;
    buffer->ReadS8(&signedByte);
    ReadFloatField(*buffer, &state->m_unk7C);
    ReadFloatField(*buffer, &state->m_unk80);
    ReadFloatField(*buffer, &state->m_unk84);
    uint8_t byte88 = 0;
    uint8_t byte8C = 0;
    buffer->ReadU8(&byte88, 8);
    buffer->ReadU8(&byte8C, 8);
    buffer->ReadU16(&state->m_unkB0, 16);
    buffer->ReadS16(&state->m_unkB2);
    buffer->ReadU8(&state->m_unkB4, 8);
    buffer->ReadU16(&state->m_flags, 16);

    if ((state->m_flags & netBallHitState::kHasExtraVectors) != 0) {
        ReadFloatField(*buffer, &state->m_unk78);
        ReadVector3FromNetwork(client, state->m_vec90);
        ReadVector3FromNetwork(client, state->m_vecA0);
    }

    state->m_unk88 = byte88;
    state->m_unk8C = byte8C;
    state->m_unk20 = signedByte;
}

// Older name, still used by pong_network_classes.cpp.
void SinglesNetworkClient_51C8_g(void* ballHitState) {
    ResetBallHitState(ballHitState);
}
