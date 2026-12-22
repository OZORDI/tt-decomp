/**
 * xact2_effects.cpp — descriptions of the signal processors that effects.list can name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "xact2_effects.hpp"

#include <cstring>

#include "game/audio/pong_audio_effects.hpp"

extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

namespace rage {

audEffectManager* g_audEffectManager = nullptr;

namespace {

enum ParamName {
    kCutoffFrequency, kResonance, kGain, kHighGain, kLowGain, kDelayTime, kFeedback, kBandwidth, kMode, kThreshold,
    kRatio, kAttack, kRelease, kAverage, kHighCutFrequency, kLowCutFrequency, kSlope,
};

constexpr float kMinus96Decibels = 1.58489311e-05f;

// Number of modes of the effects that have a "Mode" parameter.
const float kNumBiquadModes = 7.0f;    // @ 0x825C7598
const float kNumShelvingModes = 3.0f;  // @ 0x825C2EA0

}  // namespace

const char* const g_audEffectParamNames[kAudNumEffectParamNames] = {
    "Cutoff Frequency", "Resonance", "Gain", "High Gain", "Low Gain", "Delay Time", "Feedback", "Bandwidth", "Mode",
    "Threshold", "Ratio", "Attack", "Release", "Average", "HighCut Frequency", "LowCut Frequency", "Slope",
};

/** audEffectParamDefinition::audEffectParamDefinition @ 0x821B01C0 | size: 0x68 */
audEffectParamDefinition::audEffectParamDefinition(uint8_t index, const char* name, const char* unit, float min,
                                                   float max, float value, float step)
    : m_index(index) {
    std::strcpy(m_name, name);
    std::strcpy(m_unit, unit);
    m_min = min;
    m_max = max;
    m_default = value;
    m_value = value;
    m_step = step;
    m_isMode = 0;
}

/**
 * audEffectParamDefinition::audEffectParamDefinition @ 0x821B0228 | size: 0x80
 *
 * Both callers pass 0, no unit, a minimum of 0 and a step of 1, and those are the constants it stores.
 */
audEffectParamDefinition::audEffectParamDefinition(uint8_t, const char* name, const char*, float, float numModes,
                                                   float value, float, int32_t)
    : m_index(0) {
    std::strcpy(m_name, name);
    std::strcpy(m_unit, "");
    m_max = numModes;
    m_default = value;
    m_value = value;
    m_isMode = 1;
    m_min = 0.0f;
    m_step = 1.0f;
}

audEffectDefinition::audEffectDefinition(const char* name, xaudEffectGetSize getSize, xaudEffectCreate create)
    : m_id(0) {
    std::strcpy(m_name, name);
    m_numParams = 0;
    m_isRegistered = 0;
    m_isUsed = 0;
    m_getSize = getSize;
    m_create = create;
}

/** audEffectManager::audEffectManager @ 0x821B02A8 | size: 0xA38 */
audEffectManager::audEffectManager() {
    const char* const* pNames = g_audEffectParamNames;
    using Param = audEffectParamDefinition;

    auto* pEffect = new audEffectDefinition("Compressor", CCompEffect_GetSize, CCompEffect_Create);
    pEffect->m_apParams[0] = new Param(0, pNames[kThreshold], "", kMinus96Decibels, 1.0f, 0.5f, 1.0f);
    pEffect->m_apParams[1] = new Param(2, pNames[kRatio], "", 0.001f, 1000.0f, 2.0f, 1.0f);
    pEffect->m_apParams[2] = new Param(3, pNames[kAttack], "sec", 0.001f, 1.0f, 0.005f, 0.1f);
    pEffect->m_apParams[3] = new Param(4, pNames[kRelease], "sec", 0.001f, 2.0f, 0.12f, 0.1f);
    pEffect->m_apParams[4] = new Param(5, pNames[kGain], "", kMinus96Decibels, 100.0f, 1.0f, 1.0f);
    pEffect->m_apParams[5] = new Param(7, pNames[kAverage], "sec", 1.0e-05f, 1.0f, 0.06f, 0.1f);
    pEffect->m_numParams = 6;
    m_apEffects[0] = pEffect;

    pEffect = new audEffectDefinition("Delay", CDelayEffect_GetSize, CDelayEffect_Create);
    pEffect->m_apParams[0] = new Param(1, pNames[kGain], "", 0.0f, 1.0f, 0.5f, 1.0f);
    pEffect->m_apParams[1] = new Param(0, pNames[kDelayTime], "ms", 0.0f, 300.0f, 100.0f, 100.0f);
    pEffect->m_apParams[2] = new Param(2, pNames[kFeedback], "", 0.0f, 1.0f, 0.75f, 1.0f);
    pEffect->m_apParams[3] = new Param(3, pNames[kHighCutFrequency], "Hz", 20.0f, 16000.0f, 2000.0f, 1.0f);
    pEffect->m_apParams[4] = new Param(4, pNames[kLowCutFrequency], "Hz", 20.0f, 10000.0f, 200.0f, 1.0f);
    pEffect->m_numParams = 5;
    m_apEffects[1] = pEffect;

    pEffect = new audEffectDefinition("Biquad", CBiquadFilterEffect_GetSize, CBiquadFilterEffect_Create);
    pEffect->m_apParams[0] = new Param(0, pNames[kMode], "", 0.0f, kNumBiquadModes, 0.0f, 1.0f, 1);
    pEffect->m_apParams[1] = new Param(1, pNames[kCutoffFrequency], "Hz", 50.0f, 20000.0f, 10000.0f, 1.0f);
    pEffect->m_apParams[2] = new Param(2, pNames[kResonance], "dB", 0.0f, 24.0f, 0.0f, 1.0f);
    pEffect->m_apParams[3] = new Param(3, pNames[kBandwidth], "Hz", 1.0f, 10000.0f, 500.0f, 1.0f);
    pEffect->m_apParams[4] = new Param(4, pNames[kGain], "dB", -40.0f, 24.0f, 0.0f, 1.0f);
    pEffect->m_numParams = 5;
    m_apEffects[2] = pEffect;

    pEffect = new audEffectDefinition("ShelvingEQ", CShelvingFilterEffect_GetSize, CShelvingFilterEffect_Create);
    pEffect->m_apParams[0] = new Param(0, pNames[kMode], "", 0.0f, kNumShelvingModes, kNumShelvingModes, 1.0f, 1);
    pEffect->m_apParams[1] = new Param(1, pNames[kGain], "dB", -18.0f, 18.0f, 0.0f, 1.0f);
    pEffect->m_apParams[2] = new Param(2, pNames[kLowCutFrequency], "Hz", 50.0f, 5000.0f, 1500.0f, 1.0f);
    pEffect->m_apParams[3] = new Param(3, pNames[kHighCutFrequency], "Hz", 2000.0f, 15000.0f, 4000.0f, 1.0f);
    pEffect->m_apParams[4] = new Param(4, pNames[kLowGain], "dB", -18.0f, 18.0f, 0.0f, 1.0f);
    pEffect->m_apParams[5] = new Param(5, pNames[kHighGain], "dB", -18.0f, 18.0f, 0.0f, 1.0f);
    pEffect->m_apParams[6] = new Param(6, pNames[kSlope], "", 0.1f, 1.0f, 1.0f, 1.0f);
    pEffect->m_numParams = 7;
    m_apEffects[3] = pEffect;

    m_numEffects = 4;
}

/**
 * audEffectManager::FindEffect @ 0x821B0CE0 | size: 0x78
 *
 * Returns -1 when no effect has the name. Works on the global manager, whatever object it is called for.
 */
int32_t audEffectManager::FindEffect(const char* name) {
    const audEffectManager* pManager = g_audEffectManager;
    for (int32_t i = 0; i < pManager->m_numEffects; ++i) {
        if (_stricmp(pManager->m_apEffects[i]->m_name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/**
 * audEffectManager::RegisterEffect @ 0x821B0D58 | size: 0x88
 *
 * Makes the effect known to XAudio, unless that has happened already. Works on the global manager. The last parameter
 * is always true and never read. Returns 1.
 */
int32_t audEffectManager::RegisterEffect(int32_t index, bool) {
    audEffectDefinition** ppEffect = &g_audEffectManager->m_apEffects[index];
    if ((*ppEffect)->m_isRegistered != 1) {
        xaudEffectRegistration registration;
        registration.m_getSize = (*ppEffect)->m_getSize;
        registration.m_create = (*ppEffect)->m_create;
        xaudEffectRegistrations registrations = {1, &registration};
        xaudRegisterEffects(&registrations);
        (*ppEffect)->m_id = registration.m_id;
    }
    (*ppEffect)->m_isRegistered = 1;
    return (*ppEffect)->m_isRegistered;
}

}  // namespace rage
