/**
 * pong_scrn_trans_crossfade.hpp — Freeze/cross-fade transition interface.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Host-native reconstruction, not a PPC32 memory overlay. Guest offsets below
 * identify original fields only: native pointers and the compiler vptr change
 * host offsets. Begin/End still depend on unresolved callback bindings.
 */
#pragma once

#include <cstdint>

extern "C" {
extern std::uint8_t g_pauseFlag; // @ 0x82606670; any nonzero byte pauses accumulation
}

struct pongScrnTransFreezeAndCrossFade {
    void* vtable;                  // Legacy native member; not the compiler vptr.
    float m_duration;              // guest +0x04
    float m_elapsedTime;           // guest +0x08
    bool m_finished;               // guest +0x0C; latched until reset/begin
    std::uint8_t _pad0D[35];        // Existing opaque storage, including callback records.
    float m_field30;               // guest +0x30; Reset writes 1.0, further meaning unresolved.
    float m_alpha;                 // guest +0x34; inverse progress, not clamped to [0,1]

    // Slot comments identify the original binary, not the host vtable layout.
    virtual void Begin();                 // [2] @ 0x82378938; binding still unresolved
    virtual void Update(float deltaTime); // [3] @ 0x823789A8
    virtual void Render();                // [4] @ 0x82378A18; native draw backend still incomplete
    virtual void End();                   // [5] @ 0x82378A78; shared callback teardown unresolved
    virtual void Reset();                 // [6] @ 0x82378A80
};
