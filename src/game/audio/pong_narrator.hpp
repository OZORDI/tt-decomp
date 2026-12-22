/**
 * pong_narrator.hpp — the narrator of the training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/random_order.hpp"
#include "rage/audio/aud_control.hpp"

/** The original class name is not known; its cues and its group are called NARRATOR. */
class pongNarrator {
public:
    void SayGoodProgress();                      // @ 0x821C4B58
    void SayBadProgress();                       // @ 0x821C4C50
    void SayCompletion(bool isSuccessful);       // @ 0x821C4D48
    bool Play(const char* pCue);                 // @ 0x821C4DE8
    bool PlayEntry(rage::audBankEntry* pEntry);  // @ 0x821C4E70

    enum Progress : int32_t {
        kNone = 0,
        kGood = 1,
        kBad = 2,
    };

    rage::audControl*   m_pControl;             // +0x00
    rage::audBankEntry* m_pPendingEntry;        // +0x04  plays later
    float               m_delay;                // +0x08  seconds
    randomOrder*        m_pGoodProgressCues;    // +0x0C
    randomOrder*        m_pBadProgressCues;     // +0x10
    randomOrder*        m_pGoodCompletionCues;  // +0x14
    randomOrder*        m_pBadCompletionCues;   // +0x18
    Progress            m_lastProgress;         // +0x1C
};
