/**
 * xact2_sound.hpp — sound effects and streams of the mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The x3d structures are those of the X3DAudio library; their field names follow its public description, and only the
 * ones with a comment were checked against the code.
 */
#pragma once

#include "aud_driver.hpp"
#include "xact2_types.hpp"

namespace rage {

struct x3dVector {
    float x, y, z;
};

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

struct x3dListener {
    x3dVector m_front;     // +0x00
    x3dVector m_top;       // +0x0C
    x3dVector m_position;  // +0x18
    x3dVector m_velocity;  // +0x24
};

struct x3dEmitter {
    const x3dCone* m_pCone;                // +0x00
    x3dVector      m_front;                // +0x04
    x3dVector      m_top;                  // +0x10
    x3dVector      m_position;             // +0x1C  set by the game
    x3dVector      m_velocity;             // +0x28
    uint32_t       m_channelCount;         // +0x34
    float          m_channelRadius;        // +0x38
    const float*   m_pChannelAzimuths;     // +0x3C
    const void*    m_apCurves[5];          // +0x40
    float          m_curveDistanceScaler;  // +0x54
    float          m_dopplerScaler;        // +0x58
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
    float    m_emitterVelocity;       // +0x24
    float    m_listenerVelocity;      // +0x28
};

/** X3DAudioInitialize @ 0x824807A8 */
void x3dInitialize(uint32_t speakers, float speedOfSound);
/** X3DAudioCalculate @ 0x82481920 */
void x3dCalculate(const x3dListener* listener, const x3dEmitter* emitter, uint32_t flags, x3dDspSettings* settings);

extern x3dListener g_xact2Listener;  // @ 0x825EE258

/** A sound effect or a stream; the driver's handle is an index into one of the two tables below. */
struct xact2Sound {
    xactCue*            m_pCue;                             // +0x00
    int8_t              m_state;                            // +0x04  audSfxState or audStreamState
    bool                m_isStream;                         // +0x05
    bool                m_is3d;                             // +0x06
    bool                m_hasEffect;                        // +0x07  the third output is in use
    int32_t             m_effect;                           // +0x08  index of the DSP effect, or -1
    bool                m_controlsEffectVolumes;            // +0x0C  the effect's channel volumes follow the sound
    const xaudChannelMap* m_pPan;                           // +0x10
    xaudVoiceOutputs    m_outputs;                          // +0x14
    float               m_volume;                           // +0x1C
    float               m_reverbVolume;                     // +0x20
    float               m_effectVolume;                     // +0x24
    xaudChannelMapEntry m_aMapEntries[kSpeakerChannels];    // +0x28
    xaudChannelMap      m_channelMap;                       // +0x58
    x3dEmitter          m_emitter;                          // +0x60
    x3dCone             m_cone;                             // +0xBC
    x3dDspSettings      m_dsp;                              // +0xDC

    explicit xact2Sound(bool isStream);
    ~xact2Sound() { delete[] m_dsp.m_pMatrix; }

    void Play(int32_t bank, int32_t cue, int32_t volume, int32_t reverbVolume, int32_t effectVolume, int32_t pitch,
              bool is3d, uint32_t pan, bool useGlobalEffects);
    bool Prime(int32_t bank, int32_t cue);
    void Pause();
    void Resume();
    void Stop();
    void Update();

    void SetOutputs(bool hasEffect, bool useGlobalEffects);
    void SetPan(const xaudChannelMap* pPan);
    void ApplyVolume();
    void SetReverbVolume(int32_t level);
    void SetEffectVolume(int32_t level);
    void SetPitch(float cents);

private:
    void SetOutputVolume(uint8_t output, float volume);
};
static_assert(sizeof(void*) != 4 || sizeof(xact2Sound) == 0x108, "layout of the original");

constexpr int32_t kXact2NumSfx = 240;
constexpr int32_t kXact2NumStreams = 16;
extern xact2Sound* g_apXact2Sfx[kXact2NumSfx];          // @ 0x825EE298
extern xact2Sound* g_apXact2Streams[kXact2NumStreams];  // @ 0x825EE658

void xact2CreateSounds();
void xact2DestroySounds();
void xact2UpdateStoppingCues();
void xact2ExecuteSoundCommand(uint16_t commandId, const uint32_t* pParams);

}  // namespace rage
