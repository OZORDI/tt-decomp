/**
 * xact2_sound.hpp — sound effects and streams of the mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "aud_driver.hpp"
#include "platform/layout.h"
#include "xact2_types.hpp"
#include "xdk/x3daudio/x3daudio.hpp"

namespace rage {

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
TT_ASSERT_SIZE(xact2Sound, 0x108);

constexpr int32_t kXact2NumSfx = 240;
constexpr int32_t kXact2NumStreams = 16;
extern xact2Sound* g_apXact2Sfx[kXact2NumSfx];          // @ 0x825EE298
extern xact2Sound* g_apXact2Streams[kXact2NumStreams];  // @ 0x825EE658

void xact2CreateSounds();
void xact2DestroySounds();
void xact2UpdateStoppingCues();
void xact2ExecuteSoundCommand(uint16_t commandId, const uint32_t* pParams);

}  // namespace rage
