/**
 * pong_audio_effect_manager.cpp — pongAudioEffectManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_audio_effect_manager.hpp"

#include <cmath>
#include <cstring>

#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "rage/audio/aud_control_pool.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern "C" float g_audRealFrameTime;                     // @ 0x825CAF0C  not changed by slow motion

/** Moves a value towards a target by rate * timeStep @ 0x820C99B0. */
bool Float_Approach(float* value, float target, float rate, float timeStep);

pongAudioEffectManager* g_pAudioEffectManager = nullptr;

namespace {

constexpr uint32_t kMasteringEffect = 0xFFFFFFFE;  // the effect of the final mix

constexpr uint32_t kFocusCutoff = 0;     // parameters of the focus effects
constexpr uint32_t kFocusResonance = 1;
constexpr uint32_t kFocusParameter8 = 8;

constexpr float kOpenCutoff = 16000.0f;  // Hz
constexpr float kLowestResonance = 3.0f;  // @ 0x825C2EA0
constexpr float kOpeningStep = 0.001f;   // @ 0x8202D168

/** Inlined in the original. */
void SetEffectParameter(uint32_t effect, uint32_t parameter, float value) {
    uint32_t aParams[3] = {effect, parameter};
    std::memcpy(&aParams[2], &value, sizeof(value));
    rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetEffectParameter, aParams, 3);
}

bool IsEnabled() {
    return static_cast<const pongAudioManager*>(g_pAudioManager)->m_isEnabled;
}

}  // namespace

/** pongAudioEffectManager::pongAudioEffectManager @ 0x821B7578 | size: 0x194 */
pongAudioEffectManager::pongAudioEffectManager() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    for (int32_t i = 0; i < kNumFocusEffects; ++i) {
        m_focusEffects[i] = tuning.m_lpfIndices[i];
    }
    if (!IsEnabled()) {
        return;
    }

    BypassFocusFilters();
    SetEffectParameter(m_focusEffects[0], kFocusResonance, tuning.m_crowdLpfResonance);
    SetEffectParameter(m_focusEffects[1], kFocusResonance, tuning.m_crowdLpfResonance);
    SetEffectParameter(m_focusEffects[5], kFocusResonance, tuning.m_musicLpfResonance);
    rage::audDriver_SetEffectLevels(m_focusEffects[0], tuning.m_crowdLpfOutputDry, tuning.m_crowdLpfOutputWet);
    rage::audDriver_SetEffectLevels(m_focusEffects[1], tuning.m_crowdLpfOutputDry, tuning.m_crowdLpfOutputWet);
    rage::audDriver_SetEffectLevels(m_focusEffects[2], tuning.m_ambienceLpfOutputDry, tuning.m_ambienceLpfOutputWet);
    rage::audDriver_SetEffectLevels(m_focusEffects[3], tuning.m_ambienceLpfOutputDry, tuning.m_ambienceLpfOutputWet);
    rage::audDriver_SetEffectLevels(m_focusEffects[4], tuning.m_roomtoneLpfOutputDry, tuning.m_roomtoneLpfOutputWet);
    rage::audDriver_SetEffectLevels(m_focusEffects[5], 1.0f, 0.0f);
    m_isBypassed = true;
}

/** pongAudioEffectManager::InitSounds @ 0x821B7710 | size: 0x108 */
void pongAudioEffectManager::InitSounds() {
    constexpr uint32_t kDriverValue = 4;

    m_heartbeat.SetSound("HUD:HEARTBEAT_LP");
    audControl_SetGroup(&m_heartbeat, static_cast<pongAudioManager*>(g_pAudioManager)->m_pHudGroup);
    m_heartbeat.m_panTable = kDriverValue;
    audControl_SetVolume(&m_heartbeat, 1.0f);
    for (rage::audControl& tone : m_deepRallyTones) {
        tone.SetSound("HUD:DEEPRALLY_TONE_LP");
        audControl_SetGroup(&tone, static_cast<pongAudioManager*>(g_pAudioManager)->m_pRallyEffectsGroup);
        tone.m_panTable = kDriverValue;
        audControl_SetVolume(&tone, 1.0f);
    }
    m_masteringOption = g_pOptionsData->m_values.m_speakers;
    SetMasteringEffect();
}

/** pongAudioEffectManager::SetAnnouncerEffect @ 0x821B7818 | size: 0x104 */
void pongAudioEffectManager::SetAnnouncerEffect() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const int32_t effect = tuning.m_announcerDelayFxIndex;
    if (IsEnabled()) {
        SetEffectParameter(effect, 5, tuning.m_announcerDelayTime);
        SetEffectParameter(effect, 2, tuning.m_announcerDelayGain);
        SetEffectParameter(effect, 6, tuning.m_announcerDelayFeedback);
        SetEffectParameter(effect, 14, tuning.m_announcerDelayHighcutHz);
        SetEffectParameter(effect, 15, tuning.m_announcerDelayLowcutHz);
        rage::audDriver_SetEffectLevels(effect, tuning.m_announcerDelayOutputDry, tuning.m_announcerDelayOutputWet);
    }
}

/** pongAudioEffectManager::SetVoiceEffect @ 0x821B7920 | size: 0x104 */
void pongAudioEffectManager::SetVoiceEffect() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const int32_t effect = tuning.m_ballDelayFxIndex;
    if (IsEnabled()) {
        SetEffectParameter(effect, 5, tuning.m_ballDelayTime);
        SetEffectParameter(effect, 2, tuning.m_ballDelayGain);
        SetEffectParameter(effect, 6, tuning.m_ballDelayFeedback);
        SetEffectParameter(effect, 14, tuning.m_ballDelayHighcutHz);
        SetEffectParameter(effect, 15, tuning.m_ballDelayLowcutHz);
        rage::audDriver_SetEffectLevels(effect, tuning.m_ballDelayOutputDry, tuning.m_ballDelayOutputWet);
    }
}

/** pongAudioEffectManager::Update @ 0x821B7A28 | size: 0x42C — closes the filters while there is focus. */
void pongAudioEffectManager::Update() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const float focus = LimitToUnit(GetIntensityMgr()->m_deepFocus);
    const bool isEnabled = IsEnabled();

    if (focus == 0.0f) {
        m_isFocusActive = false;
    } else if (!m_isFocusActive) {
        if (isEnabled) {
            rage_DebugLog("[pongAudioEffectManager] Enabling focus filters.");
            for (const int32_t effect : m_focusEffects) {
                SetEffectParameter(effect, kFocusCutoff, kOpenCutoff);
            }
            SetEffectParameter(m_focusEffects[0], kFocusResonance, tuning.m_crowdLpfResonance);
            SetEffectParameter(m_focusEffects[1], kFocusResonance, tuning.m_crowdLpfResonance);
            for (const int32_t effect : m_focusEffects) {
                rage::audDriver_EnableEffect(effect, true);
            }
        }
        m_isBypassed = false;
        m_isFocusActive = true;
    }

    m_openingTarget = m_isFocusActive ? 1.0f - focus : 1.0f;
    const float rate = m_isFocusActive ? tuning.m_rallyFilterSweepRateDown : tuning.m_rallyFilterSweepRateUp;
    if (std::fabs(m_opening - m_openingTarget) > kOpeningStep) {
        Float_Approach(&m_opening, m_openingTarget, rate, g_audRealFrameTime);
        m_opening = LimitToUnit(m_opening);

        const float cutoff = (kOpenCutoff - tuning.m_rallyFilterCutoffFrequency) * m_opening + tuning.m_rallyFilterCutoffFrequency;
        const float threshold = tuning.m_rallyFilterResReductionStart;
        const float resonance =
            m_opening > threshold
                ? tuning.m_crowdLpfResonance
                : (tuning.m_crowdLpfResonance - kLowestResonance) * (1.0f / threshold) * m_opening + kLowestResonance;
        if (isEnabled) {
            for (int32_t i = 0; i < kNumFocusEffects - 1; ++i) {
                SetEffectParameter(m_focusEffects[i], kFocusCutoff, cutoff);
            }
            SetEffectParameter(m_focusEffects[5], kFocusCutoff, cutoff - tuning.m_musicLpfFudgeFactorHz);
            SetEffectParameter(m_focusEffects[0], kFocusResonance, resonance);
            SetEffectParameter(m_focusEffects[1], kFocusResonance, resonance);
        }
    } else if (!m_isFocusActive && !m_isBypassed) {
        rage_DebugLog("[pongAudioEffectManager] Putting focus filters in bypass.");
        if (isEnabled) {
            for (const int32_t effect : m_focusEffects) {
                rage::audDriver_EnableEffect(effect, false);
            }
        }
        m_isBypassed = true;
    }
}

/**
 * pongAudioEffectManager::StopDeepRally @ 0x821B7E58 | size: 0xD8
 *
 * Only does something for reason 2. If the flag of the opponent is set, there is an exit sound and only the tone of
 * this player ends.
 */
void pongAudioEffectManager::StopDeepRally(int32_t player, int32_t reason) {
    if (reason != 2) {
        return;
    }
    if (GetAudioMatch()->m_onFire[player == 0 ? 1 : 0][2].m_isSet) {
        pongAudioManager* const pManager = static_cast<pongAudioManager*>(g_pAudioManager);
        pManager->Play2dSound("HUD:DEEPRALLY_EXIT", pManager->m_pRallyEffectsGroup, 4, 1.0f, 0.0f);
        m_deepRallyTones[player == 0 ? 0 : 1].Stop();
    } else {
        for (rage::audControl& tone : m_deepRallyTones) {
            tone.Stop();
        }
    }
}

/** pongAudioEffectManager::BypassFocusFilters @ 0x821B7F38 | size: 0x150 */
void pongAudioEffectManager::BypassFocusFilters() {
    if (!IsEnabled()) {
        return;
    }
    for (const int32_t effect : m_focusEffects) {
        rage::audDriver_EnableEffect(effect, false);
    }
    for (const int32_t effect : m_focusEffects) {
        SetEffectParameter(effect, kFocusParameter8, 1.0f);
    }
}

/** pongAudioEffectManager::SetMasteringEffect @ 0x821B8088 | size: 0x1A4 — for m_masteringOption. */
void pongAudioEffectManager::SetMasteringEffect() {
    if (!IsEnabled()) {
        return;
    }
    const pongAudioTuning& tuning = *g_pAudioTuning;
    SetEffectParameter(kMasteringEffect, 8, static_cast<float>(tuning.m_speakerCompensationFilterMode[m_masteringOption]));
    SetEffectParameter(kMasteringEffect, 2, tuning.m_speakerCompensationGain[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 15, tuning.m_speakerCompensationFreqLow[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 14, tuning.m_speakerCompensationFreqHigh[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 4, tuning.m_speakerCompensationGainLow[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 3, tuning.m_speakerCompensationGainHigh[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 16, tuning.m_speakerCompensationSlope[m_masteringOption]);
    rage::audDriver_EnableEffect(kMasteringEffect, tuning.m_isSpeakerCompensationEnabled[m_masteringOption]);
}
