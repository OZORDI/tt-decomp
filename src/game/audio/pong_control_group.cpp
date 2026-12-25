/**
 * pong_control_group.cpp — pongControlGroup
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_control_group.hpp"

#include <cmath>

#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "rage/sys_param.hpp"

extern "C" float g_cm_frameTime;     // @ 0x825CAEC0
extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern void* g_pInlineCinematics;    // @ 0x82606424

/** Moves a value towards a target by rate * timeStep @ 0x820C99B0. */
bool Float_Approach(float* value, float target, float rate, float timeStep);

static sysParam g_optionNoDynMix("nodynmix");  // @ 0x825CB08C

bool g_audIsEmoteActive = false;
bool g_audIsSlowMotion = false;
bool g_audIsReplayMix = false;
bool g_audIsPostPointMix = false;
bool g_audIsGameMix = false;
bool g_audIsLevelUnlockable = false;

namespace {

bool  s_isFocusActive = false;  // @ 0x82606485
float s_focus = 0.0f;      // @ 0x82606488  0 to 1

constexpr float kFadeStep = 0.001f;  // @ 0x8202D168

bool IsMixFixed() {
    return g_optionNoDynMix.IsSet();
}

float GetFadedVolume(float volume, const pongVolumeFade& fade) {
    if (IsMixFixed()) {
        return volume;
    }
    return LimitToUnit(volume > 0.0f ? fade.m_value * volume : fade.m_value);
}

}  // namespace

// ── pongVolumeFade ───────────────────────────────────────────────────────────────────────────────────────────────────

/** Asks for a level in this frame. The first request of a frame wins. */
void pongVolumeFade::Request(float target, float rate, float returnRate) {
    if (!m_isRequested) {
        m_target = target;
        m_rate = rate;
        m_returnRate = returnRate;
        m_normal = 1.0f;
        m_isRequested = true;
    }
}

void pongVolumeFade::Return() {
    if (!m_isRequested) {
        m_target = m_normal;
        m_rate = m_returnRate;
    }
}

/** Returns true if the factor has changed. */
bool pongVolumeFade::Update() {
    m_isRequested = false;
    if (std::fabs(m_value - m_target) > kFadeStep) {
        Float_Approach(&m_value, m_target, m_rate, g_cm_frameTime);
        return true;
    }
    return false;
}

void pongVolumeFade::Set(float value) {
    m_normal = value;
    m_value = value;
    m_target = value;
}

// ── pongControlGroup ─────────────────────────────────────────────────────────────────────────────────────────────────

/** pongControlGroup::Create @ 0x821B3CC8 | size: 0xFC */
pongControlGroup* pongControlGroup::Create(bool muteOnPause, const char* pName, pongControlGroupId id,
                                           pongVolumeOption option) {
    return new pongControlGroup(muteOnPause, pName, id, option);
}

/** pongControlGroup::PostLoad @ 0x821B6748 | size: 0xAC — starts again from the volumes in the file. */
void pongControlGroup::PostLoad() {
    for (rage::audControlGroup* pGroup = rage::g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pongControlGroup* const pPongGroup = dynamic_cast<pongControlGroup*>(pGroup);
        if (pPongGroup) {
            pPongGroup->m_masterFade.Set(pPongGroup->m_masterVolume);
            pPongGroup->m_directFade.Set(pPongGroup->m_directVolume);
            pPongGroup->m_reverbFade.Set(pPongGroup->m_reverbVolume);
            pPongGroup->m_effectFade.Set(pPongGroup->m_effectVolume);
        }
    }
    audControlGroup::PostLoad();
}

/** pongControlGroup::RegisterParameters @ 0x821B67F8 | size: 0x4 */
void pongControlGroup::RegisterParameters(void* pRecord) {
    audControlGroup::RegisterParameters(pRecord);
}

/** pongControlGroup::GetMasterVolume @ 0x821B6800 | size: 0x1C8 */
float pongControlGroup::GetMasterVolume() const {
    float option = 1.0f;
    if (m_option >= kPongVolumeMusic && m_option <= kPongVolumeCrowd) {
        option = static_cast<float>(g_pOptionsData->m_values.m_volumes[m_option]) * 0.1f;
    }
    const float fade = IsMixFixed() ? 1.0f : m_masterFade.m_value;
    const float volume = audControlGroup::GetMasterVolume();
    if (static_cast<const pongAudioManager*>(g_pAudioManager)->m_isPaused) {
        return option * volume;
    }
    return fade * option * volume;
}

/** pongControlGroup::GetDirectVolume @ 0x821B69C8 | size: 0x94 */
float pongControlGroup::GetDirectVolume() const {
    return GetFadedVolume(m_directVolume, m_directFade);
}

/** pongControlGroup::GetReverbVolume @ 0x821B6A60 | size: 0x94 */
float pongControlGroup::GetReverbVolume() const {
    return GetFadedVolume(m_reverbVolume, m_reverbFade);
}

/** pongControlGroup::GetEffectVolume @ 0x821B6AF8 | size: 0x94 */
float pongControlGroup::GetEffectVolume() const {
    return GetFadedVolume(m_effectVolume, m_effectFade);
}

/**
 * pongControlGroup::RequestSlowMotionFades @ 0x821B6B90 | size: 0x2C8
 *
 * In slow motion most groups are silent, and the callouts have full reverb and little direct sound.
 */
void pongControlGroup::RequestSlowMotionFades() {
    // Unsigned: without a scene the type is -1, and nothing is requested either.
    const auto scene = static_cast<uint32_t>(
        static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->m_camera.m_request.m_type);
    if (scene >= 2 || !g_audIsSlowMotion) {
        return;
    }
    const float rate = g_pAudioTuning->m_slomoDuckingRate;
    const float returnRate = g_pAudioTuning->m_slomoUnduckingRate;
    switch (m_id) {
        case kPongGroupAmbience:
        case kPongGroupRoomTone:
        case kPongGroupSpeech:
        case kPongGroupCrowdEffects:
            m_masterFade.Request(0.0f, rate, returnRate);
            break;
        case kPongGroupCrowd:
            // A crowd cue that belongs to the slow motion stays.
            if (!static_cast<const pongAudioManager*>(g_pAudioManager)->m_pAmbiencePlayer->IsSlowMotionCuePlaying()) {
                m_masterFade.Request(0.0f, rate, returnRate);
            }
            break;
        case kPongGroupCallout:
            m_reverbFade.Request(1.0f / m_reverbVolume, rate, returnRate);
            m_directFade.Request(0.05f, rate, returnRate);
            break;
        default:
            break;
    }
}

/** pongControlGroup::RequestFocusFades @ 0x821B6E58 | size: 0x1DC — the more focus, the more reverb. */
void pongControlGroup::RequestFocusFades() {
    if (!s_isFocusActive) {
        return;
    }
    const float rate = g_pAudioTuning->m_rallyFilterSweepRateDown;
    const float returnRate = g_pAudioTuning->m_rallyFilterSweepRateUp;
    switch (m_id) {
        case kPongGroupSpeech:
        case kPongGroupCallout:
        case kPongGroupCrowdEffects:
            m_reverbFade.Request(m_reverbVolume > 0.0f ? (1.0f / m_reverbVolume - 1.0f) * s_focus + 1.0f : 0.0f,
                                 rate, returnRate);
            m_directFade.Request(1.0f - s_focus * 0.95f, rate, returnRate);
            break;
        case kPongGroupFootwork:
        case kPongGroupFoley:
            m_masterFade.Request(1.0f - s_focus * 0.5f, rate, returnRate);
            break;
        case kPongGroupBall:
            m_masterFade.Request(s_focus * 0.25f + 1.0f, rate, returnRate);
            break;
        default:
            break;
    }
}

/** pongControlGroup::UpdateFades @ 0x821B7038 | size: 0x448 — onlyContinue: nothing new is requested. */
void pongControlGroup::UpdateFades(bool onlyContinue) {
    g_audIsLevelUnlockable = GetAudioLevel()->m_bIsUnlockable;

    if (!onlyContinue && !IsMixFixed()) {
        const pongAudioTuning& tuning = *g_pAudioTuning;
        RequestFocusFades();
        if (m_id == kPongGroupUi && static_cast<const pongAudioManager*>(g_pAudioManager)->m_isLoading) {
            m_masterFade.Request(tuning.m_uiLoadingDuckingFactor, tuning.m_uiLoadingDuckingRate, tuning.m_uiLoadingUnduckingRate);
        }
        RequestSlowMotionFades();
        if ((m_id == kPongGroupMusic || m_id == kPongGroupCrowd) && g_audIsPostPointMix && g_audIsEmoteActive) {
            m_masterFade.Request(tuning.m_emoteSpeechDuckingFactor, tuning.m_emoteSpeechDuckingRate, tuning.m_emoteSpeechUnduckingRate);
        }
        if (m_id == kPongGroupRallyEffects && g_audIsReplayMix) {
            m_masterFade.Request(tuning.m_rallyFxDuckingFactor, tuning.m_rallyFxDuckingRate, tuning.m_rallyFxUnduckingRate);
        }
        if (m_id == kPongGroupAmbience && g_audIsGameMix && !g_audIsLevelUnlockable) {
            m_masterFade.Request(tuning.m_ambIngameDuckingFactor, tuning.m_ambIngameDuckingRate, tuning.m_ambIngameUnduckingRate);
        }
        if (m_id == kPongGroupFootwork && !GetIntensityMgr()->m_isPointRunning) {
            m_masterFade.Request(tuning.m_introFootworkDuckingFactor, tuning.m_rallyFxDuckingRate, 4.0f);
        }
        m_masterFade.Return();
        m_directFade.Return();
        m_reverbFade.Return();
        m_effectFade.Return();
    }

    if (m_masterFade.Update() && m_effectFade.m_isLogged) {
        rage_DebugLog("%s master volume multiplier = %f", m_pName, m_masterFade.m_value);
    }
    if (m_directFade.Update() && m_effectFade.m_isLogged) {
        rage_DebugLog("%s direct volume multiplier = %f", m_pName, m_directFade.m_value);
    }
    if (m_reverbFade.Update() && m_effectFade.m_isLogged) {
        rage_DebugLog("%s reverb volume multiplier = %f", m_pName, m_reverbFade.m_value);
    }
    if (m_effectFade.Update() && m_effectFade.m_isLogged) {
        rage_DebugLog("%s effect volume multiplier = %f", m_pName, m_effectFade.m_value);
    }
}

/** pongControlGroup::UpdateAll @ 0x821B7480 | size: 0xF8 */
void pongControlGroup::UpdateAll(bool onlyContinue) {
    s_focus = LimitToUnit(GetIntensityMgr()->m_deepFocus);
    if (s_focus > 0.0f) {
        s_isFocusActive = true;
    }
    for (rage::audControlGroup* pGroup = rage::g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pongControlGroup* const pPongGroup = dynamic_cast<pongControlGroup*>(pGroup);
        if (pPongGroup) {
            pPongGroup->UpdateFades(onlyContinue);
        }
        pGroup->MarkChanged(kMasterVolume | kDirectVolume | kReverbVolume | kEffectVolume);
    }
    s_isFocusActive = false;
    g_audIsEmoteActive = false;
    g_audIsSlowMotion = false;
    g_audIsReplayMix = false;
    g_audIsPostPointMix = false;
    g_audIsGameMix = false;
}
