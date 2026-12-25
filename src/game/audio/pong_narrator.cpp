/**
 * pong_narrator.cpp — pongNarrator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_narrator.hpp"

#include <cstdio>

#include "pong_audio_data.hpp"
#include "pong_audio_tuning.hpp"
#include "rage/audio/aud_bank.hpp"
#include "rage/math/random.hpp"
#include "rage/sys_param.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build

static sysParam g_optionNoNarrator("nonarrator");  // @ 0x825CB0B4

static constexpr int kCueNameSize = 0x80;

/** pongNarrator::SayGoodProgress @ 0x821C4B58 | size: 0xF4 — not every time if the last progress was good, too. */
void pongNarrator::SayGoodProgress() {
    if (m_lastProgress != kGood || g_random.GetFloat() <= g_pAudioTuning->m_narratorCommentProbability) {
        char aCue[kCueNameSize];
        snprintf(aCue, sizeof(aCue), "%s:PROGRESS_POS_01_%02d", "NARRATOR", m_pGoodProgressCues->Next());
        Play(aCue);
    }
    m_lastProgress = kGood;
}

/** pongNarrator::SayBadProgress @ 0x821C4C50 | size: 0xF4 */
void pongNarrator::SayBadProgress() {
    if (m_lastProgress != kBad || g_random.GetFloat() <= g_pAudioTuning->m_narratorCommentProbability) {
        char aCue[kCueNameSize];
        snprintf(aCue, sizeof(aCue), "%s:PROGRESS_NEG_01_%02d", "NARRATOR", m_pBadProgressCues->Next());
        Play(aCue);
    }
    m_lastProgress = kBad;
}

/** pongNarrator::SayCompletion @ 0x821C4D48 | size: 0x9C */
void pongNarrator::SayCompletion(bool isSuccessful) {
    const int32_t number = (isSuccessful ? m_pGoodCompletionCues : m_pBadCompletionCues)->Next();
    char aCue[kCueNameSize];
    snprintf(aCue, sizeof(aCue), "%s:COMPLETION_%s_01_%02d", "NARRATOR", isSuccessful ? "POS" : "NEG", number);
    Play(aCue);
    m_lastProgress = kNone;
}

/** pongNarrator::Play @ 0x821C4DE8 | size: 0x88 */
bool pongNarrator::Play(const char* pCue) {
    if (g_optionNoNarrator.IsSet()) {
        return false;
    }
    if (rage::audBankEntry* const pEntry = rage::g_pAudBankMgr->FindEntry(pCue)) {
        return PlayEntry(pEntry);
    }
    rage_DebugLog("narrator not found: %s", pCue);
    return false;
}

/**
 * pongNarrator::PlayEntry @ 0x821C4E70 | size: 0x13C
 *
 * If the narrator is still speaking, or there is a delay, the entry has to wait. Only then the result is false.
 */
bool pongNarrator::PlayEntry(rage::audBankEntry* pEntry) {
    constexpr float kVariation = 0.2f;

    if (!m_pControl->IsActive() && !(m_delay > 0.0f)) {
        if (m_pControl->SetEntry(pEntry)) {
            m_pControl->Play();
        }
        return true;
    }

    m_pPendingEntry = pEntry;
    if (m_pControl->IsActive()) {
        const float delay = g_pAudioTuning->m_narratorLineTimerSeconds;
        const float variation = delay * kVariation;
        m_delay = variation * 2.0f * g_random.GetFloat() + (delay - variation);
    }
    return false;
}
