/**
 * pong_ball_audio.hpp — The sounds of the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/audio/aud_control.hpp"
#include "rage/data/dat_base.hpp"

struct vec3;

/** pongBallAudio  [vtable @ 0x82057CDC] */
class pongBallAudio : public rage::datBase {
public:
    pongBallAudio();                       // @ 0x8228A7D8
    ~pongBallAudio() override;             // [0] @ 0x8228ABE0 (body 0x8228AC30)

    /** Plays the sound of a contact; `collision` is a pongBallCollision. False if there is none. */
    bool PreImpact(float impactSquared, int32_t collision, const vec3* position, int32_t material);  // @ 0x8228AD58
    void PlayPaddle(const vec3* position, int32_t slot);                    // @ 0x8228B6D0
    void PlayRobotLaunch(const vec3* position);                             // @ 0x8228BC88
    void PlaceSpin(int32_t slot, const vec3* position, bool isAfterLaunch);  // @ 0x8228BD58

    rage::audControl3d m_impactSound;      // +0x010
    rage::audControl3d m_paddleSound;      // +0x0B0
    rage::audControl   m_focusSound;       // +0x150  replaces m_paddleSound for the focused player
    rage::audControl3d m_rollSound;        // +0x1A0  many contacts one after the other
    rage::audControl3d m_spinSound;        // +0x240
    float    m_minimumDistance = 6.0f;     // +0x2E0  of all sounds but the spin
    float    m_maximumDistance = 15.0f;    // +0x2E4
    float    m_spinMinimumDistance = 5.0f;  // +0x2E8
    float    m_spinMaximumDistance = 25.0f;  // +0x2EC
    float    m_spinRolloff = 2.0f;         // +0x2F0
    float    m_smashImpact = 9.0f;         // +0x2F4  1/10000 of it is the least impact for this sound, as for the next two
    float    m_hardImpact = 5.0f;          // +0x2F8
    float    m_mediumImpact = 3.5f;        // +0x2FC
    float    m_reservedDistance = 24.0f;   // +0x300  never read, purpose unknown
    float    m_reservedHardLimit = 10.0f;  // +0x304  never read, purpose unknown
    float    m_reservedMediumLimit = 6.0f; // +0x308  never read, purpose unknown
    float    m_reservedSoftLimit = 1.0f;   // +0x30C  never read, purpose unknown
    float    m_playerImpact = 16.0f;       // +0x310  1/10000 of it is the least impact for the loud player cue
    float    m_spinOffset = 0.0f;          // +0x314  along X, from the ball to the sound of its spin
    int32_t  m_materialCount = 0;          // +0x318
    char**   m_materialNames = nullptr;    // +0x31C  owned, from ballsounds.list
    int32_t  m_highContacts = 0;           // +0x320  above the table: contacts right after the last one
    bool     m_isRolling = false;          // +0x324
    int32_t  m_tableContacts = 0;          // +0x328  since the last contact with something else
    int32_t  m_contactFrame = 0;           // +0x32C  last contact with the table or the level
    uint32_t m_netFrame = 0;               // +0x330  last contact with the net
    uint32_t m_playerFrame = 0;            // +0x334  last contact with a player
    bool     m_isRollSoundTracked = true;  // +0x338
};
static_assert(sizeof(void*) != 4 || offsetof(pongBallAudio, m_spinSound) == 0x240, "pongBallAudio layout");
static_assert(sizeof(void*) != 4 || offsetof(pongBallAudio, m_playerImpact) == 0x310, "pongBallAudio layout");
static_assert(sizeof(void*) != 4 || offsetof(pongBallAudio, m_isRollSoundTracked) == 0x338, "pongBallAudio layout");
static_assert(sizeof(void*) != 4 || sizeof(pongBallAudio) == 0x340, "pongBallAudio size");
