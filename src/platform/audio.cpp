/**
 * audio.cpp — the sound libraries for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces XAudio (see docs/LIBRARY_CODE.md). The voices are those of host_mixer.hpp. XACT is the
 * game's own code; xact_interface.cpp and xact_voices.cpp connect it.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include "platform/host_log.h"
#include "platform/host_mixer.hpp"
#include "platform/sound_effects.hpp"
#include "rage/audio/xact2_sound.hpp"
#include "rage/audio/xact2_types.hpp"
#include "xdk/xaudio/xaudio_api.hpp"

namespace {

constexpr int32_t kSuccess = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL

int32_t RefuseEffect() {
    HOST_NOT_IMPLEMENTED("the reverb of the sound");
    return kNotImplemented;
}

}  // namespace

// ── Effects that belong to the library; number 1 is in xdk/xaudio/xaudio_effects.cpp ─────────────────────────────────────

int32_t xaudEffect0_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudEffect0_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }
int32_t xaudEffect2_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudEffect2_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }
int32_t xaudReverb_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudReverb_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }

namespace rage {

// ── XAudio ───────────────────────────────────────────────────────────────────────────────────────────────────────────

constexpr uint8_t kReverbEffect = 3;    // the number that the driver registers it under, see xact2_system.cpp

/** The game has one effect at most in each voice. */
static void SetEffects(xaudVoice* voice, const xaudEffectChain* effects, uint32_t channelCount) {
    if (effects == nullptr || effects->m_count == 0) {
        return;
    }
    const uint8_t type = effects->m_ppEffects[0]->m_id;
    mixer_SetEffect(voice, SoundEffect::Create(type, channelCount));
    if (mixer_GetEffect(voice) == nullptr) {
        HOST_NOT_IMPLEMENTED("an effect of the sound could not be created");
        if (type == kReverbEffect) {
            mixer_SetVolume(voice, 0.0f);    // it would repeat the sound itself
        }
    }
}

int32_t xaudInitialize(const xaudInitParams* params) {
    SoundEffect::Register(params->m_pEffectTypes);
    mixer_Start();
    if (params->m_pMastering != nullptr) {
        SetEffects(mixer_GetMastering(), params->m_pMastering->m_pEffects, kMixerChannels);
    }
    return kSuccess;
}

int32_t xaudRegisterEffects(xaudEffectRegistrations* effects) {
    SoundEffect::Register(effects);
    return kSuccess;
}

int32_t xaudGetMasteringVoice(xaudVoice** voice) {
    *voice = mixer_GetMastering();
    return kSuccess;
}

static void SetOutputs(xaudVoice* voice, const xaudVoiceOutputs* outputs) {
    if (outputs == nullptr) {
        return;
    }
    MixerOutput list[kMixerMaxOutputs] = {};
    const uint32_t count = std::min<uint32_t>(outputs->m_count, kMixerMaxOutputs);
    for (uint32_t i = 0; i < count; ++i) {
        const xaudVoiceOutput& output = outputs->m_pOutputs[i];
        list[i].m_pVoice = output.m_pVoice;
        if (output.m_pChannelMap == nullptr) {
            continue;
        }
        list[i].m_routeCount = std::min<uint32_t>(output.m_pChannelMap->m_count, MixerOutput::kMaxRoutes);
        for (uint32_t j = 0; j < list[i].m_routeCount; ++j) {
            const xaudChannelMapEntry& entry = output.m_pChannelMap->m_pEntries[j];
            list[i].m_routes[j] = {entry.m_source, entry.m_destination, entry.m_volume};
        }
    }
    mixer_SetOutputs(voice, list, count);
}

/** The only packet that the game itself plays is one of silence; XACT's packets go to the mixer directly. */
int32_t xaudCreateSourceVoice(const xaudSourceDesc* desc, xaudVoice** voice) {
    constexpr uint8_t kFormatPcm16 = 1;
    constexpr PacketEvents kNoEvents = {[](uint32_t) {}, [](uint32_t) {}};
    *voice = desc->m_sampleFormat == kFormatPcm16
                 ? mixer_CreateSource(SampleFormat::kPcm16, desc->m_channelCount, desc->m_sampleRate, kNoEvents)
                 : nullptr;
    if (*voice == nullptr) {
        return kNotImplemented;
    }
    SetOutputs(*voice, desc->m_pOutputs);
    return kSuccess;
}

int32_t xaudCreateSubmixVoice(const xaudSubmixDesc* desc, xaudVoice** voice) {
    *voice = mixer_CreateSubmix(desc->m_channels, desc->m_processingStage);
    if (*voice == nullptr) {
        return kNotImplemented;
    }
    SetOutputs(*voice, desc->m_pOutputs);
    SetEffects(*voice, desc->m_pEffects, desc->m_channels);
    return kSuccess;
}

int32_t xaudReleaseVoice(xaudVoice* voice) {
    mixer_Release(voice);
    return kSuccess;
}

int32_t xaudEnableEffect(xaudVoice* voice, uint8_t /*effect*/, bool enable) {
    auto* const pEffect = static_cast<SoundEffect*>(mixer_GetEffect(voice));
    if (pEffect == nullptr) {
        return kNotImplemented;
    }
    MixerLock lock;
    pEffect->Enable(enable);
    return kSuccess;
}

int32_t xaudSetEffectParam(xaudVoice* voice, uint8_t /*effect*/, uint8_t param, uint8_t type, const xaudParamValue* value) {
    auto* const pEffect = static_cast<SoundEffect*>(mixer_GetEffect(voice));
    if (pEffect == nullptr) {
        return kNotImplemented;
    }
    MixerLock lock;
    return pEffect->SetParameter(param, type, *value);
}

int32_t xaudSetOutputVolumes(xaudVoice* voice, const xaudOutputVolumeList* volumes) {
    for (uint32_t i = 0; voice != nullptr && i < volumes->m_count; ++i) {
        const xaudOutputVolumes& output = volumes->m_pEntries[i];
        for (uint32_t j = 0; j < output.m_pVolumes->m_count; ++j) {
            const xaudChannelVolume& entry = output.m_pVolumes->m_pEntries[j];
            mixer_SetRouteVolume(voice, output.m_output, entry.m_channel, entry.m_volume);
        }
    }
    return kSuccess;
}

int32_t xaudSubmitPacket(xaudVoice* voice, const xaudPacket* packet, uint32_t flags) {
    SoundPacket sound = {};
    sound.m_pData = static_cast<const uint8_t*>(packet->m_pData);
    sound.m_byteCount = packet->m_size;
    sound.m_loopCount = packet->m_loopCount;
    sound.m_loop.m_start = packet->m_loopStart;
    sound.m_loop.m_end = packet->m_loopStart + packet->m_loopLength;
    sound.m_isLast = flags != 0;
    return mixer_Submit(voice, sound) ? kSuccess : kNotImplemented;
}

int32_t xaudStartVoice(xaudVoice* voice, uint32_t /*flags*/) {
    mixer_SetRunning(voice, true);
    return kSuccess;
}

int32_t xaudStopVoice(xaudVoice* voice, uint32_t /*flags*/) {
    mixer_SetRunning(voice, false);
    return kSuccess;
}

int32_t xaudSetVoiceVolume(xaudVoice* voice, float volume) {
    mixer_SetVolume(voice, volume);
    return kSuccess;
}

}  // namespace rage
