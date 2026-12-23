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

/** Expanded inline in the original. */
void InitSound(rage::audControl* pControl, const char* pName, rage::audControlGroup* pGroup) {
    constexpr uint32_t kDriverValue = 4;

    pControl->SetSound(pName);
    audControl_SetGroup(pControl, pGroup);
    pControl->m_unk38 = kDriverValue;
    audControl_SetVolume(pControl, 1.0f);
}

bool IsEnabled() {
    return static_cast<const pongAudioManager*>(g_pAudioManager)->m_isEnabled;
}

}  // namespace

/** pongAudioEffectManager::pongAudioEffectManager @ 0x821B7578 | size: 0x194 */
pongAudioEffectManager::pongAudioEffectManager() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    for (int32_t i = 0; i < kNumFocusEffects; ++i) {
        m_focusEffects[i] = tuning.m_focusEffects[i];
    }
    if (!IsEnabled()) {
        return;
    }

    BypassFocusFilters();
    SetEffectParameter(m_focusEffects[0], kFocusResonance, tuning.m_focusResonance);
    SetEffectParameter(m_focusEffects[1], kFocusResonance, tuning.m_focusResonance);
    SetEffectParameter(m_focusEffects[5], kFocusResonance, tuning.m_focusResonance5);
    rage::audDriver_SetEffectLevels(m_focusEffects[0], tuning.m_focusLevel01, tuning.m_focusReverbLevel01);
    rage::audDriver_SetEffectLevels(m_focusEffects[1], tuning.m_focusLevel01, tuning.m_focusReverbLevel01);
    rage::audDriver_SetEffectLevels(m_focusEffects[2], tuning.m_focusLevel23, tuning.m_focusReverbLevel23);
    rage::audDriver_SetEffectLevels(m_focusEffects[3], tuning.m_focusLevel23, tuning.m_focusReverbLevel23);
    rage::audDriver_SetEffectLevels(m_focusEffects[4], tuning.m_focusLevel4, tuning.m_focusReverbLevel4);
    rage::audDriver_SetEffectLevels(m_focusEffects[5], 1.0f, 0.0f);
    m_isBypassed = true;
}

/** pongAudioEffectManager::InitSounds @ 0x821B7710 | size: 0x108 */
void pongAudioEffectManager::InitSounds() {
    InitSound(&m_heartbeat, "HUD:HEARTBEAT_LP", static_cast<pongAudioManager*>(g_pAudioManager)->m_pHudGroup);
    for (rage::audControl& tone : m_deepRallyTones) {
        InitSound(&tone, "HUD:DEEPRALLY_TONE_LP",
                  static_cast<pongAudioManager*>(g_pAudioManager)->m_pRallyEffectsGroup);
    }
    m_masteringOption = static_cast<const pongAudioOptionsView*>(g_pOptionsData)->m_unk1C;
    SetMasteringEffect();
}

/** pongAudioEffectManager::SetAnnouncerEffect @ 0x821B7818 | size: 0x104 */
void pongAudioEffectManager::SetAnnouncerEffect() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const int32_t effect = tuning.m_announcerEffect;
    if (IsEnabled()) {
        SetEffectParameter(effect, 5, tuning.m_announcerParameter5);
        SetEffectParameter(effect, 2, tuning.m_announcerParameter2);
        SetEffectParameter(effect, 6, tuning.m_announcerParameter6);
        SetEffectParameter(effect, 14, tuning.m_announcerParameter14);
        SetEffectParameter(effect, 15, tuning.m_announcerParameter15);
        rage::audDriver_SetEffectLevels(effect, tuning.m_announcerLevel, tuning.m_announcerReverbLevel);
    }
}

/** pongAudioEffectManager::SetVoiceEffect @ 0x821B7920 | size: 0x104 */
void pongAudioEffectManager::SetVoiceEffect() {
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const int32_t effect = tuning.m_voiceEffect;
    if (IsEnabled()) {
        SetEffectParameter(effect, 5, tuning.m_voiceParameter5);
        SetEffectParameter(effect, 2, tuning.m_voiceParameter2);
        SetEffectParameter(effect, 6, tuning.m_voiceParameter6);
        SetEffectParameter(effect, 14, tuning.m_voiceParameter14);
        SetEffectParameter(effect, 15, tuning.m_voiceParameter15);
        rage::audDriver_SetEffectLevels(effect, tuning.m_voiceLevel, tuning.m_voiceReverbLevel);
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
            SetEffectParameter(m_focusEffects[0], kFocusResonance, tuning.m_focusResonance);
            SetEffectParameter(m_focusEffects[1], kFocusResonance, tuning.m_focusResonance);
            for (const int32_t effect : m_focusEffects) {
                rage::audDriver_EnableEffect(effect, true);
            }
        }
        m_isBypassed = false;
        m_isFocusActive = true;
    }

    m_openingTarget = m_isFocusActive ? 1.0f - focus : 1.0f;
    const float rate = m_isFocusActive ? tuning.m_focusFadeRate : tuning.m_focusReturnRate;
    if (std::fabs(m_opening - m_openingTarget) > kOpeningStep) {
        Float_Approach(&m_opening, m_openingTarget, rate, g_audRealFrameTime);
        m_opening = LimitToUnit(m_opening);

        const float cutoff = (kOpenCutoff - tuning.m_focusCutoff) * m_opening + tuning.m_focusCutoff;
        const float threshold = tuning.m_focusResonanceThreshold;
        const float resonance =
            m_opening > threshold
                ? tuning.m_focusResonance
                : (tuning.m_focusResonance - kLowestResonance) * (1.0f / threshold) * m_opening + kLowestResonance;
        if (isEnabled) {
            for (int32_t i = 0; i < kNumFocusEffects - 1; ++i) {
                SetEffectParameter(m_focusEffects[i], kFocusCutoff, cutoff);
            }
            SetEffectParameter(m_focusEffects[5], kFocusCutoff, cutoff - tuning.m_focusCutoffOffset5);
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
    if (GetAudioMatch()->m_unkAC[player == 0 ? 1 : 0][2].m_isSet) {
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
    SetEffectParameter(kMasteringEffect, 8, static_cast<float>(tuning.m_masteringParameter8[m_masteringOption]));
    SetEffectParameter(kMasteringEffect, 2, tuning.m_masteringParameter2[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 15, tuning.m_masteringParameter15[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 14, tuning.m_masteringParameter14[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 4, tuning.m_masteringParameter4[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 3, tuning.m_masteringParameter3[m_masteringOption]);
    SetEffectParameter(kMasteringEffect, 16, tuning.m_masteringParameter16[m_masteringOption]);
    rage::audDriver_EnableEffect(kMasteringEffect, tuning.m_isMasteringEnabled[m_masteringOption]);
}
