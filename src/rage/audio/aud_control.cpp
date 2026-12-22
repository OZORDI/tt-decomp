/**
 * aud_control.cpp — audControl and the owners of controls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_control.hpp"

#include "aud_bank.hpp"

#include <cmath>
#include <cstring>

extern "C" char* rage_strDuplicate(const char* pString);  // @ 0x820C29E0
extern "C" void rage_free(void* pMemory);                 // @ 0x820C00C0

namespace rage {

audControl*      g_audControls = nullptr;
audControlGroup* g_audDefaultGroup = nullptr;

static constexpr float kVolumeStep = 1e-5f;  // @ 0x8202D18C  smaller changes of the volume are not sent

// The master volume of a group, unless the driver applies it. Inlined in the original.
static float GetGroupVolume(const audControlGroup* pGroup) {
    return g_audDriverSettings.m_handlesGroups ? 1.0f : pGroup->m_currentVolume;
}

/** audControl::audControl @ 0x82161488 | size: 0x90 */
audControl::audControl() : m_pGroup(g_audDefaultGroup) {
    if (m_pGroup) {
        ++m_pGroup->m_numUsers;
    }
}

/** audControl::~audControl @ 0x82161518 | size: 0x50 and 0x82161568 | size: 0xA8 */
audControl::~audControl() {
    rage_free(m_pFileName);
    audControl::Stop();
    m_pGroup->Release();
    if (m_pEntry) {
        --m_pEntry->m_numControls;
    }
    if (m_isLinked) {
        Unlink();
    }
}

/** Adds the control to the front of the list. Inlined in the original. */
void audControl::Link() {
    if (m_isLinked) {
        return;
    }
    if (g_audControls) {
        g_audControls->m_pPrevious = this;
    }
    m_pNext = g_audControls;
    m_pPrevious = nullptr;
    g_audControls = this;
    m_isLinked = true;
}

/** audControl::Unlink @ 0x821624C8 | size: 0x5C */
void audControl::Unlink() {
    if (g_audControls == this) {
        g_audControls = m_pNext;
    }
    if (m_pNext) {
        m_pNext->m_pPrevious = m_pPrevious;
    }
    if (m_pPrevious) {
        m_pPrevious->m_pNext = m_pNext;
    }
    m_pPrevious = nullptr;
    m_pNext = nullptr;
    m_isLinked = false;
}

/** audControl::Update @ 0x82161700 | size: 0x1B4 — follows the voice and sends it the pending changes. */
void audControl::Update() {
    if (m_pVoice) {
        if (m_state == kAudControlStarting) {
            m_state = kAudControlPlaying;
        } else if (m_state == kAudControlPlaying) {
            if (!m_pVoice->IsPlaying()) {
                Stop();
            }
        } else if (m_state == kAudControlPaused) {
            if (!m_pVoice->IsPlaying()) {
                m_state = kAudControlStopped;
                m_pVoice->Release();
                m_pVoice = nullptr;
            }
        }
    }
    if (!m_pVoice) {
        return;
    }

    const uint32_t groupChanges = m_pGroup->m_changes;
    if (groupChanges & audControlGroup::kDirectVolume) {
        m_changes |= kAudChangeVolume;
    }
    if (!g_audDriverSettings.m_handlesGroups && (groupChanges & audControlGroup::kMasterVolume)) {
        m_changes |= kAudChangeVolume;
    }
    if (groupChanges & audControlGroup::kPitch) {
        m_changes |= kAudChangePitch;
    }
    if (groupChanges & audControlGroup::kReverbVolume) {
        m_changes |= kAudChangeReverbVolume;
    }
    if (groupChanges & audControlGroup::kEffectVolume) {
        m_changes |= kAudChangeEffectVolume;
    }
    if (groupChanges & audControlGroup::kPause) {
        m_changes |= kAudChangePause;
    }

    if (m_changes) {
        ApplyChanges(m_changes);
        m_changes = 0;
    }
}

/** audControl::Prime @ 0x821618B8 | size: 0xA4 — loads the start of a stream. */
void audControl::Prime() {
    if (!m_pVoice) {
        m_pVoice = audVoiceStream::GetStreamRef();
    }
    if (m_pVoice && !m_pVoice->IsPrimed() && !m_pVoice->IsPriming()) {
        m_pVoice->Prime(m_pEntry);
        m_state = kAudControlStarting;
    }
}

/** audControl::Play @ 0x82161960 | size: 0x348 — does nothing for a control that would be silent. */
void audControl::Play() {
    const float volume = GetDirectVolume();
    m_sentVolume = volume;
    if (GetTotalVolume() < kAudSilence || (!m_pEntry && !m_pFileName)) {
        return;
    }

    const float pitch = m_pGroup->m_pitch * GetPitch();
    const float pan = GetPan();
    const float reverbVolume = GetReverbVolume();
    const float effectVolume = GetEffectVolume();
    if (m_pFileName) {
        PlayFile(volume, pan, pitch);
    } else {
        PlayEntry(volume, reverbVolume, effectVolume, pitch);
    }
}

// Part of Play for a stream that is not in a bank.
void audControl::PlayFile(float volume, float pan, float pitch) {
    if (!m_pVoice) {
        m_pVoice = audVoiceStream::GetStreamRef();
    }
    if (!m_pVoice) {
        return;
    }
    m_pVoice->PlayFile(m_pFileName, volume, pan, pitch, Is3d());
    m_changes &= ~(kAudChangeVolume | kAudChangePan | kAudChangePitch | kAudChangePause);
    m_state = kAudControlStarting;
    Link();
}

// Part of Play for a sound in a bank. The original logs a message when there is no free voice.
void audControl::PlayEntry(float volume, float reverbVolume, float effectVolume, float pitch) {
    if (m_pEntry->m_type != 1 && m_pEntry->m_type != 2) {
        return;
    }
    if (!m_pVoice) {
        m_pVoice = m_pEntry->m_type == 2 ? audVoiceStream::GetStreamRef() : g_audFreeSfxVoices.Take();
    }
    if (!m_pVoice) {
        return;
    }
    m_pVoice->SetEffect(m_effect, m_isEffectEnabled);
    m_pVoice->PlayByEntry(m_pEntry, volume, reverbVolume, effectVolume, pitch, Is3d(), m_unk38,
                          m_pGroup->m_useGlobalEffects);
    m_changes &= ~(kAudChangeVolume | kAudChangePan | kAudChangePitch | kAudChangeReverbVolume |
                   kAudChangeEffectVolume | kAudChangePause);
    m_state = kAudControlStarting;
    Link();
}

/** audControl::Stop @ 0x82161CA8 | size: 0x94 — a sound with a position stays in the list. */
void audControl::Stop() {
    if (m_pVoice) {
        m_pVoice->Release();
        m_pVoice = nullptr;
    }
    m_state = kAudControlStopped;
    if (!Is3d() && m_isLinked) {
        Unlink();
    }
}

/** audControl::Pause @ 0x82161D40 | size: 0x78 */
void audControl::Pause() {
    if (m_pVoice && IsActive() && m_pVoice->Pause()) {
        m_state = kAudControlPaused;
    }
}

/** audControl::Resume @ 0x82161DB8 | size: 0x6C */
void audControl::Resume() {
    if (m_pVoice && m_state == kAudControlPaused) {
        m_pVoice->Resume();
        m_state = kAudControlPlaying;
    }
}

/**
 * audControl::ApplyChanges @ 0x82161E28 | size: 0x2A8
 *
 * Sends the changed values to the voice, which must exist. A control that has become silent is stopped instead.
 */
void audControl::ApplyChanges(uint32_t changes) {
    if (changes & kAudChangePause) {
        if (m_pGroup->m_pauseVoices) {
            Pause();
        } else {
            Resume();
        }
    }

    if (changes & kAudChangeVolume) {
        const float audibleVolume = Is3d() ? GetDirectVolume() : GetTotalVolume();
        if (audibleVolume < kAudSilence && m_state != kAudControlPaused) {
            if (m_pEntry && m_pEntry->m_restartWhenAudible) {
                audControl::Stop();
            } else {
                Stop();
            }
            return;
        }
        const float volume = GetDirectVolume();
        if (volume >= kAudSilence && std::fabs(m_sentVolume - volume) > kVolumeStep) {
            m_pVoice->SetVolume(volume);
            m_sentVolume = volume;
        }
    }
    if (changes & kAudChangePan) {
        m_pVoice->SetPan(GetPan());
    }
    if (changes & kAudChangePitch) {
        m_pVoice->SetPitch(m_pGroup->m_pitch * GetPitch());
    }
    if (changes & kAudChangeReverbVolume) {
        m_pVoice->SetReverbVolume(m_pEntry, GetReverbVolume());
    }
    if (changes & kAudChangeEffectVolume) {
        m_pVoice->SetEffectVolume(m_pEntry, GetEffectVolume());
    }
    if (changes & kAudChangeEffect) {
        m_pVoice->SetEffect(m_effect, m_isEffectEnabled);
    }
}

/** audControl::SetEntry @ 0x82162178 | size: 0x40 — returns false and changes nothing for a null entry. */
bool audControl::SetEntry(audBankEntry* pEntry) {
    if (!pEntry) {
        return false;
    }
    if (m_pEntry) {
        --m_pEntry->m_numControls;
    }
    m_pEntry = pEntry;
    ++pEntry->m_numControls;
    return true;
}

/**
 * audControl::SetSound @ 0x821620D0 | size: 0xA4
 *
 * Looks the name up in the banks. A name that is in none of them but starts with "Direct:" selects a file. The entry
 * is not cleared in that case, but the file is preferred.
 */
bool audControl::SetSound(const char* pName) {
    audBankEntry* const pEntry = g_pAudBankMgr->FindEntry(pName);
    const bool isFound = SetEntry(pEntry);
    rage_free(m_pFileName);
    m_pFileName = nullptr;

    if (!pEntry && pName && std::strncmp(pName, "Direct:", 7) == 0) {
        m_pFileName = rage_strDuplicate(pName);
        return true;
    }
    return isFound;
}

// Limits a volume to 1; NaN is kept. Inlined in the original.
static float LimitVolume(float volume) {
    return volume >= 1.0f ? 1.0f : volume;
}

/** audControl::GetReverbVolume @ 0x821622B8 | size: 0x5C */
float audControl::GetReverbVolume() const {
    return LimitVolume(m_reverbVolume + m_pGroup->GetReverbVolume());
}

/** audControl::GetEffectVolume @ 0x82162318 | size: 0x5C */
float audControl::GetEffectVolume() const {
    return LimitVolume(m_effectVolume + m_pGroup->GetEffectVolume());
}

/** audControl::GetDirectVolume @ 0x82162420 | size: 0xA4 — the volume to send, from 0 to 1. */
float audControl::GetDirectVolume() const {
    const float volume = GetGroupVolume(m_pGroup) * (m_pGroup->GetDirectVolume() * GetVolume());
    const float raised = volume >= 0.0f ? volume : 0.0f;
    return raised >= 1.0f ? 1.0f : raised;
}

/** audControl::GetTotalVolume @ 0x82162378 | size: 0xA8 — tells whether the control can be heard at all. */
float audControl::GetTotalVolume() const {
    const float directVolume = GetDirectVolume();
    const float reverbVolume = GetReverbVolume();
    const float effectVolume = GetEffectVolume();
    return GetGroupVolume(m_pGroup) * (effectVolume + reverbVolume + directVolume);
}

// ── Owners ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** audControlWrapper::cleanupControl @ 0x823F7C28 | size: 0x5C */
void audControlWrapper::cleanupControl() {
    delete m_pControl;
    m_pControl = nullptr;
}

/** audControlWrapper::~audControlWrapper @ 0x823F7C88 | size: 0x50 and, for the 3D owner, 0x823F8138 | size: 0xD0 */
audControlWrapper::~audControlWrapper() {
    cleanupControl();
}

}  // namespace rage

/**
 * Placeholder for calls of the destructor body @ 0x82161568. The callers pass storage inside structures that still have
 * the layout of the original, so the native destructor cannot run on it. It does nothing.
 */
void audControl_Destructor(void* /*pControl*/) {}
