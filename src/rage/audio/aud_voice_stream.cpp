/**
 * aud_voice_stream.cpp — audVoiceStream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_voice.hpp"

extern "C" void* rage_strDuplicate(const char* pString);  // @ 0x820C29E0
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0, empty in this build

namespace rage {

char* g_audStreamPath = nullptr;

/** audVoiceStream::CreateVoices @ 0x82163C48 | size: 0xDC — the last stream is the first in the free list. */
void audVoiceStream::CreateVoices(int32_t count, const char* pPath) {
    g_audStreamPath = static_cast<char*>(rage_strDuplicate(pPath));
    if (!audIsEnabled()) {
        return;
    }
    for (int32_t i = count - 1; i >= 0; --i) {
        g_audFreeStreamVoices.Append(new audVoiceStream(&g_audStreamRefs[i]));
    }
}

/** audVoiceStream::GetStreamRef @ 0x82163D28 | size: 0x60 — null when there is none. */
audVoice* audVoiceStream::GetStreamRef() {
    audVoice* const pVoice = g_audFreeStreamVoices.Take();
    if (!pVoice && audIsEnabled()) {
        rage_DebugLog("audVoiceStream::GetStreamRef out of free streams");
    }
    return pVoice;
}

/**
 * audVoiceStream::ReclaimStopped @ 0x82163D88 | size: 0xC8
 *
 * Moves the released streams that have stopped to the free list. Returns whether some are still playing.
 */
bool audVoiceStream::ReclaimStopped() {
    bool isAnyPlaying = false;
    audVoice* const pHead = &g_audStoppingStreamVoices.m_head;
    audVoice* pVoice = pHead->m_pPrevious;
    while (pVoice != pHead) {
        audVoice* const pPrevious = pVoice->m_pPrevious;
        if (pVoice->IsPlaying()) {
            isAnyPlaying = true;
        } else {
            pVoice->Unlink();
            g_audFreeStreamVoices.Append(pVoice);
        }
        pVoice = pPrevious;
    }
    return isAnyPlaying;
}

/** audVoiceStream::~audVoiceStream @ 0x82163B58 and 0x82163BA8 */
audVoiceStream::~audVoiceStream() {
    Send(kAudStreamStop);
}

void audVoiceStream::Send(uint16_t commandId) {
    audDriver_Send(kAudCommandStream, commandId, &m_pRef->m_handle, 1);
}

void audVoiceStream::Send(uint16_t commandId, uint32_t value) {
    const uint32_t aParams[] = {m_pRef->m_handle, value};
    audDriver_Send(kAudCommandStream, commandId, aParams, 2);
}

/** audVoiceStream::Prime @ 0x82163E50 | size: 0x84 */
void audVoiceStream::Prime(const audBankEntry* pEntry) {
    if (pEntry->m_bank == -1) {
        rage_DebugLog("audVoiceStream::Prime - bank not resident for audBankEntry (%p)", pEntry);
        return;
    }
    const uint32_t aParams[] = {m_pRef->m_handle, static_cast<uint32_t>(pEntry->m_bank),
                                static_cast<uint32_t>(pEntry->m_sound)};
    audDriver_Send(kAudCommandStream, kAudStreamPrime, aParams, 3);
    m_pRef->m_state = kAudStreamRequested;
}

/** audVoiceStream::PlayByEntry @ 0x82163ED8 | size: 0xC8 */
void audVoiceStream::PlayByEntry(const audBankEntry* pEntry, float volume, float reverbVolume, float effectVolume,
                                 float pitch, bool is3d, uint32_t unk, bool useGlobalEffects) {
    if (pEntry->m_bank == -1) {
        rage_DebugLog("audVoiceStream::PlayByEntry - bank not resident for audBankEntry (%p)", pEntry);
        return;
    }
    audStream_Play(m_pRef, pEntry->m_bank, pEntry->m_sound, volume, reverbVolume, effectVolume,
                   audRatioToOctaves(pitch), is3d, unk, useGlobalEffects);
}

/** audVoiceStream::PlayFile @ 0x82163FA0 | size: 0x7C — the pitch is ignored. */
void audVoiceStream::PlayFile(const char* pName, float volume, float pan, float /*pitch*/, bool is3d) {
    audStream_PlayFile(m_pRef, pName, volume, 5, is3d);
    SetPan(pan);
}

/** audVoiceStream::Pause @ 0x82164020 | size: 0x5C */
bool audVoiceStream::Pause() {
    Send(kAudStreamPause);
    return true;
}

/** audVoiceStream::Resume @ 0x82164080 | size: 0x50 */
void audVoiceStream::Resume() {
    Send(kAudStreamResume);
}

/** audVoiceStream::Stop @ 0x821640D0 | size: 0x50 */
void audVoiceStream::Stop() {
    Send(kAudStreamStop);
}

/** audVoiceStream::Release @ 0x82164120 | size: 0x114 — a playing stream first waits in the list of stopping ones. */
void audVoiceStream::Release() {
    const bool isPlaying = audVoiceStream::IsPlaying();
    if (isPlaying) {
        audVoiceStream::Stop();
    }
    Unlink();
    (isPlaying ? g_audStoppingStreamVoices : g_audFreeStreamVoices).Append(this);
}

/** audVoiceStream::SetVolume @ 0x82164238 | size: 0x60 */
void audVoiceStream::SetVolume(float volume) {
    Send(kAudStreamSetVolume, audLevelToDriver(volume));
}

/** audVoiceStream::SetPitch @ 0x82164298 | size: 0x8C */
void audVoiceStream::SetPitch(float pitch) {
    Send(kAudStreamSetPitch, audOctavesToCents(audRatioToOctaves(pitch)));
}

/**
 * audVoiceStream::SetPan @ 0x82164328 | size: 0xA8
 *
 * Sends 0 for full left, 64 for the centre and 128 for full right. Pans above 1, which are behind the listener for a
 * sound effect, are mirrored to the front.
 */
void audVoiceStream::SetPan(float pan) {
    const float mirrored = pan > 1.0f ? 1.0f - (pan - 1.0f) : audClampPan(pan);
    Send(kAudStreamSetPan, static_cast<uint32_t>(static_cast<int32_t>((mirrored + 1.0f) * 0.5f * 128.0f)));
}

/** audVoiceStream::SetPosition @ 0x821643D0 | size: 0xC */
void audVoiceStream::SetPosition(float x, float y, float z) {
    audStream_SetPosition(m_pRef, x, y, z, false);
}

/** audVoiceStream::SetRelativePosition @ 0x821643E0 | size: 0xC */
void audVoiceStream::SetRelativePosition(float x, float y, float z) {
    audStream_SetPosition(m_pRef, x, y, z, true);
}

/** audVoiceStream::SetReverbVolume @ 0x821643F0 | size: 0x88 */
void audVoiceStream::SetReverbVolume(const audBankEntry* pEntry, float volume) {
    if (pEntry->m_bank == -1) {
        rage_DebugLog("audVoiceStream::SetReverbVolume - bank not resident for stream entry (%p)", pEntry);
        return;
    }
    Send(kAudStreamSetReverbVolume, audLevelToDriver(volume));
}

/** audVoiceStream::SetEffectVolume @ 0x82164478 | size: 0x88 */
void audVoiceStream::SetEffectVolume(const audBankEntry* pEntry, float volume) {
    if (pEntry->m_bank == -1) {
        rage_DebugLog("audVoiceStream::SetEffectVolume - bank not resident for stream entry (%p)", pEntry);
        return;
    }
    Send(kAudStreamSetEffectVolume, audLevelToDriver(volume));
}

/** audVoiceStream::SetEffect @ 0x82164500 | size: 0x60 */
void audVoiceStream::SetEffect(uint32_t effect, bool enable) {
    const uint32_t aParams[] = {m_pRef->m_handle, effect, enable};
    audDriver_Send(kAudCommandStream, kAudStreamSetEffect, aParams, 3);
}

/** audVoiceStream::IsPlaying @ 0x82164560 | size: 0x58 */
bool audVoiceStream::IsPlaying() {
    switch (m_pRef->m_state) {
    case kAudStreamSubmitted:
    case 6:
    case 12:
    case 13:
    case kAudStreamRequested:
    case 16:
        return true;
    default:
        return false;
    }
}

/** audVoiceStream::IsPriming @ 0x821645B8 | size: 0x20 — also true for a requested play command. */
bool audVoiceStream::IsPriming() {
    return m_pRef->m_state == kAudStreamRequested;
}

/** audVoiceStream::IsPrimed @ 0x821645D8 | size: 0x20 */
bool audVoiceStream::IsPrimed() {
    return m_pRef->m_state == kAudStreamPrimed;
}

}  // namespace rage
