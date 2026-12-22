/**
 * xact2_system.hpp — the mixer behind the commands of aud_driver.hpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Sounds are played by XACT cues. Each sound has up to three outputs: the global effect or the mastering voice, the
 * main submix voice with the reverb, and one of the DSP effects listed in $/audio/effects.list. The name xact2System
 * comes from the messages of the original; most other names are descriptive.
 */
#pragma once

#include <cstddef>

#include "aud_driver.hpp"
#include "xact2_bank.hpp"
#include "xact2_types.hpp"

namespace rage {

/** Special values where a DSP effect index is expected. */
enum xact2EffectIndex : int32_t {
    kXact2NoEffect        = -1,  // stands for the global effect in system commands
    kXact2MasteringEffect = -2,
};

/** A submix voice with one effect. */
struct xact2Effect {
    xaudVoiceOutput     m_aOutputs[2];                    // +0x00  global effect or mastering voice, main submix
    xaudChannelMap      m_channelMap;                     // +0x10
    xaudChannelMapEntry m_aMapEntries[kSpeakerChannels];  // +0x18
    xaudChannelVolumes  m_volumes;                        // +0x48
    xaudChannelVolume   m_aVolumes[kSpeakerChannels];     // +0x50
    xaudEffectChain     m_chain;                          // +0x80
    xaudEffect          m_effect;                         // +0x88
    const xaudEffect*   m_pEffect;                        // +0x90
    xaudVoice*          m_pVoice;                         // +0x94
    float               m_level;                          // +0x98  volume of the first output
    float               m_reverbLevel;                    // +0x9C  volume of the second output
    int32_t             m_managerIndex;                   // +0xA0  index in audEffectManager
};
static_assert(sizeof(void*) != 4 || sizeof(xact2Effect) == 0xA4, "layout of the original");

constexpr int32_t kXact2MaxEffects = 8;

extern bool        g_xact2IsInitialized;             // @ 0x825EDD3D
extern int32_t     g_xact2NumEffects;                // @ 0x82606464
extern xact2Effect g_aXact2Effects[kXact2MaxEffects];  // @ 0x826185D8
extern xact2Effect g_xact2GlobalEffect;              // @ 0x825CAFD8  the first output goes to the mastering voice
extern xaudVoice*  g_pXact2MainSubmix;               // @ 0x82606478  has the reverb effect
extern xaudVoice*  g_pXact2MasteringVoice;           // @ 0x8260647C

/** Converts the driver's unit back to a volume from 0 to 1. Inlined in the original. */
inline float audLevelFromDriver(int32_t level) {
    return static_cast<float>(level + 5000) * 0.0002f;
}

void xact2Execute(const uint32_t* pCommands, int32_t numWords, audDriverStatus* pStatus, bool keepBuffer);

void xact2EnableEffect(int32_t effect, bool enable);
void xact2SetEffectVolumes(int32_t effect, xaudChannelVolumes volumes);
void xact2SetEffectParameter(int32_t effect, int32_t paramName, float value);

}  // namespace rage
