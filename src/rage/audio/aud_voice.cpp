/**
 * aud_voice.cpp — audVoice, its lists and audVoiceSfx
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_voice.hpp"

#include <cmath>

extern "C" void rage_free(void* pMemory);  // @ 0x820C00C0

extern void* g_pSceneRenderObj;  // @ 0x82606410  the sound manager, despite the name

namespace rage {

audVoiceList g_audVoicesInUse;
audVoiceList g_audFreeSfxVoices;
audVoiceList g_audFreeStreamVoices;
audVoiceList g_audStoppingStreamVoices;

// The flag at +0x04 of the sound manager. Inlined in the original.
bool audIsEnabled() {
    return static_cast<const uint8_t*>(g_pSceneRenderObj)[4] != 0;
}

/** Converts a frequency ratio to octaves; ratios that are not positive count as 1. Inlined in the original. */
float audRatioToOctaves(float ratio) {
    static constexpr float kOneOverLn2 = 1.442695f;  // @ 0x8202D99C
    return ratio > 0.0f ? static_cast<float>(std::log(static_cast<double>(ratio))) * kOneOverLn2 : 0.0f;
}

/** Limits a pan to [-1, 3]. NaN becomes -1. Inlined in the original. */
float audClampPan(float pan) {
    const float raised = pan >= -1.0f ? pan : -1.0f;
    return raised >= 3.0f ? 3.0f : raised;
}

// ── audVoice ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** audVoice::~audVoice @ 0x82163358 | size: 0x74 */
audVoice::~audVoice() {
    Unlink();
}

/** audVoice::PlayByEntry @ 0x82163190 | size: 0xC */
void audVoice::PlayByEntry(const audBankEntry* /*pEntry*/, float /*volume*/, float /*reverbVolume*/,
                           float /*effectVolume*/, float /*pitch*/, bool /*is3d*/, uint32_t /*unk*/,
                           bool /*useGlobalEffects*/) {}

void audVoice::PlayFile(const char* /*pName*/, float /*volume*/, float /*pan*/, float /*pitch*/, bool /*is3d*/) {}

/** Takes the voice out of its list; its own links are not changed. Inlined in the original. */
void audVoice::Unlink() {
    if (m_pPrevious) {
        m_pPrevious->m_pNext = m_pNext;
    }
    if (m_pNext) {
        m_pNext->m_pPrevious = m_pPrevious;
    }
}

// ── audVoiceList ─────────────────────────────────────────────────────────────────────────────────────────────────────

/** Inlined in the original. */
void audVoiceList::Append(audVoice* pVoice) {
    if (m_head.m_pPrevious) {
        m_head.m_pPrevious->m_pNext = pVoice;
    }
    pVoice->m_pPrevious = m_head.m_pPrevious;
    pVoice->m_pNext = &m_head;
    m_head.m_pPrevious = pVoice;
}

/** audVoiceList::Take @ 0x821632F8 | size: 0x5C */
audVoice* audVoiceList::Take() {
    audVoice* const pVoice = m_head.m_pNext;
    if (pVoice == &m_head || !pVoice) {
        return nullptr;
    }
    m_head.m_pNext = pVoice->m_pNext;
    pVoice->m_pNext->m_pPrevious = &m_head;
    g_audVoicesInUse.Append(pVoice);
    return pVoice;
}

/** Inlined in the original. */
void audVoiceList::DeleteAll() {
    while (m_head.m_pPrevious != &m_head) {
        delete m_head.m_pPrevious;
    }
}

/** audVoice_DeleteAll @ 0x82163210 | size: 0xE4 — voices that are still in use are not deleted. */
void audVoice_DeleteAll() {
    g_audFreeStreamVoices.DeleteAll();
    g_audStoppingStreamVoices.DeleteAll();
    rage_free(g_audStreamPath);
    g_audFreeSfxVoices.DeleteAll();
}

// ── audVoiceSfx ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** audVoiceSfx::CreateVoices @ 0x821633D0 | size: 0xC8 */
void audVoiceSfx::CreateVoices(int32_t count) {
    if (!audIsEnabled()) {
        return;
    }
    for (int32_t i = 0; i < count; ++i) {
        g_audFreeSfxVoices.Append(new audVoiceSfx(&g_audSfxRefs[i]));
    }
}

void audVoiceSfx::Send(uint16_t commandId) {
    audDriver_Send(kAudCommandSfx, commandId, &m_pRef->m_handle, 1);
}

void audVoiceSfx::Send(uint16_t commandId, uint32_t value) {
    const uint32_t aParams[] = {m_pRef->m_handle, value};
    audDriver_Send(kAudCommandSfx, commandId, aParams, 2);
}

/** audVoiceSfx::PlayByEntry @ 0x82163498 | size: 0x11C */
void audVoiceSfx::PlayByEntry(const audBankEntry* pEntry, float volume, float reverbVolume, float effectVolume,
                              float pitch, bool is3d, uint32_t unk, bool useGlobalEffects) {
    if (pEntry->m_bank == -1) {
        return;  // The original logs "bank not resident for SFX entry".
    }
    const float octaves = audRatioToOctaves(pitch);
    if (pEntry->m_restartWhenAudible) {
        audVoiceSfx::Stop();
    }
    audSfx_Play(m_pRef, pEntry->m_bank, pEntry->m_sound,
                {volume, reverbVolume, effectVolume, octaves, is3d, unk, useGlobalEffects});
}

/** audVoiceSfx::Pause @ 0x821635B8 | size: 0x50 */
bool audVoiceSfx::Pause() {
    Send(kAudSfxPause);
    return true;
}

/** audVoiceSfx::Resume @ 0x82163608 | size: 0x4C */
void audVoiceSfx::Resume() {
    Send(kAudSfxResume);
}

/** audVoiceSfx::Stop @ 0x82163658 | size: 0x4C */
void audVoiceSfx::Stop() {
    Send(kAudSfxStop);
}

/** audVoiceSfx::Release @ 0x821636A8 | size: 0xCC — stops the sound and returns the voice to the free list. */
void audVoiceSfx::Release() {
    if (audVoiceSfx::IsPlaying()) {
        audVoiceSfx::Stop();
    }
    Unlink();
    g_audFreeSfxVoices.Append(this);
}

/** audVoiceSfx::SetVolume @ 0x82163778 | size: 0x60 */
void audVoiceSfx::SetVolume(float volume) {
    Send(kAudSfxSetVolume, audLevelToDriver(volume));
}

/** audVoiceSfx::SetPitch @ 0x821637D8 | size: 0x8C */
void audVoiceSfx::SetPitch(float pitch) {
    Send(kAudSfxSetPitch, audOctavesToCents(audRatioToOctaves(pitch)));
}

/** audVoiceSfx::SetPan @ 0x82163868 | size: 0xAC — sends an angle in degrees: 0 for the centre, 90 for full right. */
void audVoiceSfx::SetPan(float pan) {
    const float clamped = audClampPan(pan);
    const float degrees = clamped >= 0.0f ? clamped * 90.0f : clamped * 90.0f + 360.0f;
    Send(kAudSfxSetPan, static_cast<uint32_t>(static_cast<int32_t>(degrees)));
}

/** audVoiceSfx::SetPosition @ 0x82163918 | size: 0xC */
void audVoiceSfx::SetPosition(float x, float y, float z) {
    audSfx_SetPosition(m_pRef, x, y, z, false);
}

/** audVoiceSfx::SetRelativePosition @ 0x82163928 | size: 0xC */
void audVoiceSfx::SetRelativePosition(float x, float y, float z) {
    audSfx_SetPosition(m_pRef, x, y, z, true);
}

/** audVoiceSfx::SetDistances @ 0x82163938 | size: 0x64 */
void audVoiceSfx::SetDistances(float minimum, float maximum) {
    const uint32_t aParams[] = {m_pRef->m_handle, audToThousandths(minimum), audToThousandths(maximum)};
    audDriver_Send(kAudCommandSfx, kAudSfxSetDistances, aParams, 3);
}

/** audVoiceSfx::SetReverbVolume @ 0x821639A0 | size: 0x88 — logs a message when the bank is not resident. */
void audVoiceSfx::SetReverbVolume(const audBankEntry* pEntry, float volume) {
    if (pEntry->m_bank != -1) {
        Send(kAudSfxSetReverbVolume, audLevelToDriver(volume));
    }
}

/** audVoiceSfx::SetEffectVolume @ 0x82163A28 | size: 0x88 — logs a message when the bank is not resident. */
void audVoiceSfx::SetEffectVolume(const audBankEntry* pEntry, float volume) {
    if (pEntry->m_bank != -1) {
        Send(kAudSfxSetEffectVolume, audLevelToDriver(volume));
    }
}

/** audVoiceSfx::SetEffect @ 0x82163AB0 | size: 0x60 */
void audVoiceSfx::SetEffect(uint32_t effect, bool enable) {
    const uint32_t aParams[] = {m_pRef->m_handle, effect, enable};
    audDriver_Send(kAudCommandSfx, kAudSfxSetEffect, aParams, 3);
}

/** audVoiceSfx::IsPlaying @ 0x82163B10 | size: 0x44 */
bool audVoiceSfx::IsPlaying() {
    switch (m_pRef->m_state) {
    case kAudSfxSubmitted:
    case 18:
    case 20:
    case 21:
    case kAudSfxRequested:
        return true;
    default:
        return false;
    }
}

}  // namespace rage
