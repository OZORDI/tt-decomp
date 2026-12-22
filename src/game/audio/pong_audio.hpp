/**
 * pong_audio.hpp — audio classes of the game itself
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The signal processors are in pong_audio_effects.hpp.
 */
#pragma once
#include <stdint.h>
#include "../../rage/audio/rage_audio.hpp"

// ── audMsgSink  [vtable @ 0x8203C750] ───────────────────────────
struct audMsgSink {
    void**      vtable;           // +0x00
    virtual void ScalarDtor(int flags); // [1] @ 0x821bea98
};

// ── pongAmbiencePlayer  [vtable @ 0x8203C36C] ──────────────────
struct pongAmbiencePlayer {
    void**      vtable;           // +0x00
};

// ── pongAudioManager  [vtable @ 0x8203BB6C] ────────────────────
struct pongAudioManager : public rage::audControlMgr {
    virtual ~pongAudioManager();                     // [0] @ 0x821b3ec8
    virtual void PauseAll();                          // [3] @ 0x821b5c78 (was EnableAll)
    virtual void ResumeAll();                         // [4] @ 0x821b5c88 (was DisableAll)
};
