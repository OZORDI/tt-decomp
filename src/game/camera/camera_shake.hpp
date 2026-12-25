/**
 * camera_shake.hpp — trembling of the match camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

/** One shake: a sine and noise about each axis. 0xA0 bytes */
struct cameraShakeLayer {
    cameraShakeLayer() = default;                         // @ 0x8216CFB8  size: 0xA4
    void LoadTuning();                                    // @ 0x8216D0C0
    /** Advances by the time step and returns how the camera is displaced. @ 0x8216D4B8 */
    rage::cmMatrix34 Update(float weight, float timeStep);
    /** Expanded inline in the original. */
    void Restart() {
        m_time = 0.0f;
        m_reservedFlag = false;
        m_rotationPhase = {};
        m_translationPhase = {};
    }

    rage::cmVec4 m_rotationAmplitude = {};                // +0x00
    rage::cmVec4 m_rotationFrequency = {};                // +0x10
    rage::cmVec4 m_rotationRandom = {};                   // +0x20
    rage::cmVec4 m_translationAmplitude = {};             // +0x30
    rage::cmVec4 m_translationFrequency = {};             // +0x40
    rage::cmVec4 m_translationRandom = {};                // +0x50
    float        m_stompTime = 0.0f;                      // +0x60  duration, unless it is continuous
    float        m_magnitude = 0.0f;                      // +0x64
    bool         m_isEnabled = false;                     // +0x68
    bool         m_isContinuous = false;                  // +0x69
    float        m_time = 0.0f;                           // +0x6C
    bool         m_reservedFlag = false;                  // +0x70  only cleared, purpose unknown
    rage::cmVec4 m_rotationPhase = {};                    // +0x80
    rage::cmVec4 m_translationPhase = {};                 // +0x90
};

/** cameraShake — the current shake and the one that takes over from it. vtable @ 0x820363F0, 0x160 bytes */
class cameraShake : public rage::datBase {
public:
    cameraShake() = default;                              // @ 0x8216D060

    /** Displaces the matrix of the camera. @ 0x8216D1E8 */
    void Update(rage::cmMatrix34* pMatrix, float timeStep);

    /** Expanded inline in the original. */
    void Reset() {
        m_current.Restart();
        m_next.Restart();
        m_isSmooth = false;
        m_blendDuration = 0.0f;
        m_blendTime = 0.0f;
    }

    cameraShakeLayer m_current;                           // +0x10
    cameraShakeLayer m_next;                              // +0xB0
    bool             m_isSmooth = false;                  // +0x150  or else the next one takes over at once
    float            m_blendDuration = 0.0f;              // +0x154
    float            m_blendTime = 0.0f;                  // +0x158
};
