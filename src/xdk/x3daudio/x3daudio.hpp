/**
 * x3daudio.hpp — X3DAudio: how loud a sound with a position is in each speaker
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library. The names of the fields follow its public description, their use was read from the code.
 */
#pragma once

#include <cstdint>

namespace rage {

struct x3dVector {
    float x, y, z;
};

/** Emitters are louder in front of them than behind. Between the two angles the volume changes in a straight line. */
struct x3dCone {
    float m_innerAngle;    // +0x00
    float m_outerAngle;    // +0x04
    float m_innerVolume;   // +0x08
    float m_outerVolume;   // +0x0C
    float m_innerLowPass;  // +0x10
    float m_outerLowPass;  // +0x14
    float m_innerReverb;   // +0x18
    float m_outerReverb;   // +0x1C
};

struct x3dCurvePoint {
    float m_distance;  // +0x00  divided by the emitter's m_curveDistanceScaler
    float m_value;     // +0x04
};

struct x3dDistanceCurve {
    const x3dCurvePoint* m_pPoints;  // +0x00
    uint32_t             m_count;    // +0x04
};

enum x3dCurveKind {
    kX3dCurveVolume,
    kX3dCurveLowFrequency,
    kX3dCurveLowPassDirect,
    kX3dCurveLowPassReverb,
    kX3dCurveReverb,
    kX3dNumCurves,
};

struct x3dListener {
    x3dVector m_front;     // +0x00
    x3dVector m_top;       // +0x0C
    x3dVector m_position;  // +0x18
    x3dVector m_velocity;  // +0x24
};

struct x3dEmitter {
    const x3dCone* m_pCone;                         // +0x00
    x3dVector      m_front;                         // +0x04
    x3dVector      m_top;                           // +0x10
    x3dVector      m_position;                      // +0x1C  set by the game
    x3dVector      m_velocity;                      // +0x28
    uint32_t       m_channelCount;                  // +0x34
    float          m_channelRadius;                 // +0x38
    const float*   m_pChannelAzimuths;              // +0x3C
    const x3dDistanceCurve* m_apCurves[kX3dNumCurves];  // +0x40  null: a straight line that ends at the distance 1
    float          m_curveDistanceScaler;           // +0x54
    float          m_dopplerScaler;                 // +0x58
};

struct x3dDspSettings {
    float*   m_pMatrix;               // +0x00  volume for each speaker
    float*   m_pDelayTimes;           // +0x04
    uint32_t m_sourceChannels;        // +0x08
    uint32_t m_destinationChannels;   // +0x0C
    float    m_lowPassDirect;         // +0x10
    float    m_lowPassReverb;         // +0x14
    float    m_reverbLevel;           // +0x18
    float    m_dopplerFactor;         // +0x1C
    float    m_distance;              // +0x20  between emitter and listener
    float    m_emitterVelocity;       // +0x24  towards the listener
    float    m_listenerVelocity;      // +0x28  away from the emitter
};

enum x3dCalculateFlags : uint32_t {
    kX3dCalculateMatrix        = 0x01,
    kX3dCalculateDelay         = 0x02,
    kX3dCalculateLowPassDirect = 0x04,
    kX3dCalculateLowPassReverb = 0x08,
    kX3dCalculateReverb        = 0x10,
    kX3dCalculateDoppler       = 0x20,
};

/** One bit for each speaker, in the order of the channels; the low frequencies have bit 3. */
void x3dInitialize(uint32_t speakers, float speedOfSound);
void x3dCalculate(const x3dListener* listener, const x3dEmitter* emitter, uint32_t flags, x3dDspSettings* settings);

}  // namespace rage
