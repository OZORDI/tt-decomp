/**
 * pong_network_io.hpp — ball-hit state in network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Reads and writes the ball-hit state carried by HitDataMessage,
 * BallHitMessage and SpectatorBallHitMessage. `client` is the message's
 * rage::netBitBuffer, see net_io_bit_buffer.hpp.
 */
#pragma once

#include <cstdint>

/**
 * State of a ball hit as sent over the network. It has the same field at +0xB6
 * as pongBallHitData has at +0xC6, so it is probably that class without its
 * 16-byte header. Vectors are 16 bytes apart; the fourth component is not sent.
 */
struct netBallHitState {
    float    m_qualityAndForces[4];  // +0x00
    float    m_worldTargetPos[4];  // +0x10
    int32_t  m_kickPitchOffset;  // +0x20  sent as signed 8 bits
    uint8_t  m_pad24[12];     // +0x24
    float    m_spinAxis[4];   // +0x30
    float    m_spinNetworkingValue[4];  // +0x40
    float    m_ballPos[4];    // +0x50
    float    m_paddleVelocity[4];  // +0x60
    float    m_postHitSpeed;  // +0x70
    float    m_gamePace;      // +0x74
    float    m_serveMeterValue;  // +0x78  sent only with kHasExtraVectors
    float    m_elasticity;    // +0x7C
    float    m_extraCornerBounceAngle;  // +0x80
    float    m_gravity;       // +0x84
    uint32_t m_hitZone;       // +0x88  sent as 8 bits
    uint32_t m_swingType;     // +0x8C  sent as 8 bits
    float    m_serveHitVelocity[4];  // +0x90  sent only with kHasExtraVectors
    float    m_serveHitAngularVelocity[4];  // +0xA0  sent only with kHasExtraVectors
    uint16_t m_rallyCount;    // +0xB0
    int16_t  m_servesThisGame;  // +0xB2
    uint8_t  m_gameCount;     // +0xB4
    uint8_t  m_padB5;         // +0xB5
    uint16_t m_flags;         // +0xB6

    static constexpr uint16_t kHasExtraVectors = 0x1000;
};

static_assert(sizeof(netBallHitState) == 0xB8, "netBallHitState is overlaid on message fields");

// @ 0x821D51C8 — resets a netBallHitState to its defaults
void ResetBallHitState(void* ballHitState);

// @ 0x821D5738 / 0x821D5538
void WriteBallHitDataToNetwork(void* ballHitData, void* client);
void ReadBallHitDataFromNetwork(void* ballHitData, void* client);

// @ 0x821D9BB8 / 0x821D9B40 — three floats
void WriteVector3ToNetwork(void* client, void* vec3Data);
void ReadVector3FromNetwork(void* client, void* outVec3);

// Single float, see net_io_stream_names.cpp
void WriteFloatToNetworkStream(void* client, float value);
float ReadFloatFromNetworkStream(void* client);
