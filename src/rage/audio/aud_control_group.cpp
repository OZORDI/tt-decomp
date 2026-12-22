/**
 * aud_control_group.cpp — audControlGroup
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_control.hpp"

#include <cmath>
#include <cstring>

extern "C" {
extern "C" char* rage_strDuplicate(const char* pString);  // @ 0x820C29E0
extern "C" void rage_free(void* pMemory);                 // @ 0x820C00C0

/** Adds a named record to the parser and returns it @ 0x82177AD0. */
void* datParser_AppendChildGroup(void* pParser, const char* pName) __asm__("pongHairData_7AD0_g");

/** Binds a named value of the record to a variable @ 0x82177B60. Kind 1 is a byte and 6 a float. */
void datParser_RegisterRecord(void* pRecord, int32_t kind, const char* pName, void* pValue, int32_t enableFlag,
                              int32_t unused, int32_t zero) __asm__("pongHairData_7B60_g");
}

namespace rage {

audControlGroup* g_audControlGroups = nullptr;

static constexpr float kVolumeStep = 1e-4f;  // @ 0x82079B18  smaller changes of the volume are not sent

// Sends a system command with a value and the name of a group. The unused bytes of the last word are zero here; the
// original leaves them undefined.
static void SendGroupCommand(uint16_t commandId, uint32_t value, const char* pName) {
    const size_t length = std::strlen(pName);
    uint32_t aParams[1 + 64] = {value};
    std::memcpy(&aParams[1], pName, length + 1);
    audDriver_Send(kAudCommandSystem, commandId, aParams, static_cast<uint8_t>(length / 4 + 2));
}

/** audControlGroup::audControlGroup @ 0x82162558 | size: 0xDC */
audControlGroup::audControlGroup(bool muteOnPause, const char* pName)
    : m_pTypeName(rage_strDuplicate("ControlGroup")),
      m_muteOnPause(muteOnPause),
      m_pName(rage_strDuplicate(pName)),
      m_pNext(g_audControlGroups) {
    g_audControlGroups = this;
}

/** audControlGroup::~audControlGroup @ 0x82162638 | size: 0x50 and 0x82162688 | size: 0x7C */
audControlGroup::~audControlGroup() {
    rage_free(m_pName);

    audControlGroup** ppLink = &g_audControlGroups;
    while (*ppLink && *ppLink != this) {
        ppLink = &(*ppLink)->m_pNext;
    }
    *ppLink = m_pNext;

    rage_free(m_pTypeName);
}

/** Gives up one use and deletes the group after the last one. Inlined in the original; also at 0x82162708. */
void audControlGroup::Release() {
    if (--m_numUsers == 0) {
        delete this;
    }
}

/** audControlGroup::GetMasterVolume @ 0x82162888 | size: 0x3C — silent while paused, unless the driver does that. */
float audControlGroup::GetMasterVolume() const {
    const bool isMuted = !g_audDriverSettings.m_handlesGroups && m_isPaused && m_muteOnPause;
    return isMuted ? 0.0f : m_masterVolume;
}

/** audControlGroup::MarkChanged @ 0x82162758 | size: 0x12C — changes are Change flags. */
void audControlGroup::MarkChanged(uint32_t changes) {
    m_currentVolume = GetMasterVolume();
    if (g_audDriverSettings.m_handlesGroups && std::fabs(m_currentVolume - m_sentVolume) > kVolumeStep) {
        SendGroupCommand(0x101A, audLevelToDriver(m_currentVolume), m_pName);
        m_sentVolume = m_currentVolume;
    }
    if (m_pauseOnSilence) {
        m_pauseVoices = m_currentVolume < kAudSilence;
    }
    if (!g_audDriverSettings.m_handlesGroups) {
        m_changes |= kPause;
    }
    m_changes |= changes;
}

/** audControlGroup::SetPaused @ 0x82162B48 | size: 0x11C — only has an effect on groups that are muted on pause. */
void audControlGroup::SetPaused(bool isPaused) {
    if (m_isPaused == isPaused) {
        return;
    }
    m_isPaused = isPaused;
    if (!m_muteOnPause) {
        return;
    }

    m_currentVolume = GetMasterVolume();
    m_pauseVoices = (m_pauseOnSilence && m_currentVolume < kAudSilence) || isPaused;
    m_changes |= kMasterVolume;
    if (g_audDriverSettings.m_handlesGroups) {
        SendGroupCommand(0x101B, m_pauseVoices, m_pName);
    } else {
        m_changes |= kPause;
    }
}

/** audControlGroup::ApplyAllParameters @ 0x821628C8 | size: 0xF0 — marks every value of every group as changed. */
void audControlGroup::ApplyAllParameters() {
    for (audControlGroup* pGroup = g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        if (!g_audDriverSettings.m_handlesGroups) {
            const float raised = pGroup->m_masterVolume >= 0.0f ? pGroup->m_masterVolume : 0.0f;
            pGroup->m_masterVolume = raised >= 1.0f ? 1.0f : raised;
        }
        pGroup->MarkChanged(kMasterVolume);
        pGroup->MarkChanged(kDirectVolume);
        if (!(pGroup->m_reverbVolume <= 0.0f)) {
            pGroup->MarkChanged(kReverbVolume);
        }
        pGroup->MarkChanged(kEffectVolume);
        pGroup->MarkChanged(kPitch);
    }
}

/** audControlGroup::RegisterAllParameters @ 0x82162AD0 | size: 0x74 */
void audControlGroup::RegisterAllParameters(void* pParser) {
    for (audControlGroup* pGroup = g_audControlGroups; pGroup; pGroup = pGroup->m_pNext) {
        pGroup->RegisterParameters(datParser_AppendChildGroup(pParser, pGroup->m_pName));
    }
}

/** audControlGroup::RegisterParameters @ 0x821629B8 | size: 0x114 */
void audControlGroup::RegisterParameters(void* pParserRecord) {
    constexpr int32_t kKindByte = 1;
    constexpr int32_t kKindFloat = 6;
    datParser_RegisterRecord(pParserRecord, kKindFloat, "MasterVolume", &m_masterVolume, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindFloat, "Direct", &m_directVolume, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindFloat, "Reverb", &m_reverbVolume, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindFloat, "Effect", &m_effectVolume, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindByte, "MuteOnPause", &m_muteOnPause, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindByte, "PauseOnSilence", &m_pauseOnSilence, 1, 0, 0);
    datParser_RegisterRecord(pParserRecord, kKindByte, "UseGlobalEffects", &m_useGlobalEffects, 1, 0, 0);
}

}  // namespace rage
