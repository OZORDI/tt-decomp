/**
 * audio.cpp — the sound libraries for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces XAudio, XACT and X3DAudio (see docs/LIBRARY_CODE.md). NOTHING CAN BE HEARD. A voice exists
 * and has a state, so that the game's mixer can be run, but it plays nothing. Sound and wave banks cannot be opened.
 */

#include <cmath>
#include <cstring>

#include "platform/host_log.h"
#include "rage/audio/xact2_sound.hpp"
#include "rage/audio/xact2_types.hpp"
#include "rage/audio/xaudio_api.hpp"

namespace {

constexpr int32_t kSuccess = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL

int32_t RefuseEffect() {
    HOST_NOT_IMPLEMENTED("sound effects of the library");
    return kNotImplemented;
}

}  // namespace

// ── Effects that belong to the library ───────────────────────────────────────────────────────────────────────────────

int32_t xaudEffect0_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudEffect0_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }
int32_t xaudEffect1_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudEffect1_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }
int32_t xaudEffect2_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudEffect2_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }
int32_t xaudReverb_GetSize(const audEffectFormat* /*format*/, uint32_t* /*size*/) { return RefuseEffect(); }
int32_t xaudReverb_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**) { return RefuseEffect(); }

namespace rage {

// ── XAudio ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** A voice of the host. The game only passes it on. */
struct xaudVoice {
    uint32_t m_refCount;
    float    m_volume;
    bool     m_isStarted;
};

static xaudVoice s_masteringVoice = {1, 1.0f, true};
static uint8_t s_effectTypeCount = 0;

static int32_t CreateVoice(xaudVoice** voice) {
    *voice = new xaudVoice{1, 1.0f, false};
    return kSuccess;
}

int32_t xaudInitialize(const xaudInitParams* params) {
    HOST_NOT_IMPLEMENTED("sound output");
    if (params->m_pEffectTypes != nullptr) {
        for (uint8_t i = 0; i < params->m_pEffectTypes->m_count; ++i) {
            params->m_pEffectTypes->m_pEntries[i].m_id = s_effectTypeCount++;
        }
    }
    return kSuccess;
}

int32_t xaudRegisterEffects(xaudEffectRegistrations* effects) {
    HOST_NOT_IMPLEMENTED("sound effects");
    for (uint8_t i = 0; i < effects->m_count; ++i) {
        effects->m_pEntries[i].m_id = s_effectTypeCount++;
    }
    return kSuccess;
}

int32_t xaudGetMasteringVoice(xaudVoice** voice) {
    *voice = &s_masteringVoice;
    return kSuccess;
}

int32_t xaudCreateSourceVoice(const xaudSourceDesc* /*desc*/, xaudVoice** voice) {
    HOST_NOT_IMPLEMENTED("voices, they are silent");
    return CreateVoice(voice);
}

int32_t xaudCreateSubmixVoice(const xaudSubmixDesc* /*desc*/, xaudVoice** voice) {
    HOST_NOT_IMPLEMENTED("voices, they are silent");
    return CreateVoice(voice);
}

int32_t xaudReleaseVoice(xaudVoice* voice) {
    if (voice != nullptr && voice != &s_masteringVoice && --voice->m_refCount == 0) {
        delete voice;
    }
    return kSuccess;
}

int32_t xaudEnableEffect(xaudVoice* /*voice*/, uint8_t /*effect*/, bool /*enable*/) { return kSuccess; }

int32_t xaudSetEffectParam(xaudVoice* /*voice*/, uint8_t /*effect*/, uint8_t /*param*/, uint8_t /*type*/,
                           const xaudParamValue* /*value*/) {
    return kSuccess;
}

int32_t xaudSetOutputVolumes(xaudVoice* /*voice*/, const xaudOutputVolumeList* /*volumes*/) { return kSuccess; }

int32_t xaudSubmitPacket(xaudVoice* /*voice*/, const xaudPacket* /*packet*/, uint32_t /*flags*/) {
    HOST_NOT_IMPLEMENTED("playing samples");
    return kSuccess;
}

int32_t xaudStartVoice(xaudVoice* voice, uint32_t /*flags*/) {
    voice->m_isStarted = true;
    return kSuccess;
}

int32_t xaudStopVoice(xaudVoice* voice, uint32_t /*flags*/) {
    voice->m_isStarted = false;
    return kSuccess;
}

int32_t xaudSetVoiceVolume(xaudVoice* voice, float volume) {
    voice->m_volume = volume;
    return kSuccess;
}

// ── XACT ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

int32_t xactInitialize(const xactInitParams* /*params*/) {
    HOST_NOT_IMPLEMENTED("the XACT sound engine");
    return kSuccess;
}

int32_t xactShutDown() { return kSuccess; }
int32_t xactDoWork() { return kSuccess; }

int32_t xactCreateSoundBank(const void* /*data*/, uint32_t /*size*/, uint32_t /*flags*/, uint32_t /*allocAttributes*/,
                            xactSoundBank** soundBank) {
    HOST_NOT_IMPLEMENTED("sound banks");
    *soundBank = nullptr;
    return kNotImplemented;
}

int32_t xactCreateInMemoryWaveBank(const void* /*data*/, uint32_t /*size*/, uint32_t /*flags*/,
                                   uint32_t /*allocAttributes*/, xactWaveBank** waveBank) {
    HOST_NOT_IMPLEMENTED("wave banks");
    *waveBank = nullptr;
    return kNotImplemented;
}

int32_t xactCreateStreamingWaveBank(const xactStreamingWaveBankParams* /*params*/, xactWaveBank** waveBank) {
    HOST_NOT_IMPLEMENTED("wave banks");
    *waveBank = nullptr;
    return kNotImplemented;
}

int32_t xactPauseCategory(uint16_t /*category*/, bool /*pause*/) { return kSuccess; }

/** The categories are in the settings file, which is not read. */
uint16_t xactGetCategory(const char* /*name*/) { return kXactInvalidIndex; }

int32_t xactSetCategoryVolume(uint16_t /*category*/, float /*volume*/) { return kSuccess; }

// ── X3DAudio ─────────────────────────────────────────────────────────────────────────────────────────────────────────

void x3dInitialize(uint32_t /*speakers*/, float /*speedOfSound*/) {
    HOST_NOT_IMPLEMENTED("sound from a direction");
}

/** Only the distance is right. The volumes are 0. */
void x3dCalculate(const x3dListener* listener, const x3dEmitter* emitter, uint32_t /*flags*/,
                  x3dDspSettings* settings) {
    HOST_NOT_IMPLEMENTED("sound from a direction");
    const float x = emitter->m_position.x - listener->m_position.x;
    const float y = emitter->m_position.y - listener->m_position.y;
    const float z = emitter->m_position.z - listener->m_position.z;
    settings->m_distance = std::sqrt(x * x + y * y + z * z);
    settings->m_dopplerFactor = 1.0f;
    if (settings->m_pMatrix != nullptr) {
        std::memset(settings->m_pMatrix, 0,
                    settings->m_sourceChannels * settings->m_destinationChannels * sizeof(float));
    }
}

}  // namespace rage
