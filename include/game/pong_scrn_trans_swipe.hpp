/**
 * pong_scrn_trans_swipe.hpp — Swipe-transition native interface.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * This is the existing host-native reconstruction, NOT a PPC32 guest overlay.
 * Offset annotations refer to original guest fields; native pointers and the
 * compiler vptr change the actual host offsets. Callback binding and the base
 * transition/vtable reconstruction are still unresolved. Do not cast raw guest
 * memory to this type or dispatch a guest vtable as a native C++ vtable.
 *
 * Mapped-image vtable 0x8206A1E4 has seven entries: two at 0x82378450, then
 * Begin, Update, Render, OnComplete, Reset. These are original guest slots, not
 * this host class's virtual layout. The differing excavation address belongs to
 * another image layout and must not be used as an offset oracle for this build.
 */
#pragma once

#include <stdint.h>

// ── pongScrnTransSwipe  [vtable @ 0x8206A1E4] ──────────────────────────
// Screen transition effect that swipes across the screen with configurable patterns.
// Uses a lookup table of 17 swipe patterns with timing, direction, and visual effects.
struct pongScrnTransSwipe {
    void*    vtable;           // +0x00
    float    m_duration;       // +0x04  transition duration
    float    m_elapsedTime;    // +0x08  current elapsed time
    bool     m_finished;       // +0x0C  true when transition complete
    uint8_t  _pad0D[3];        // padding
    uint32_t m_callbackSlot;   // +0x10  passed to sysCallback_Invoke in Begin()
    uint8_t  _pad14[8];        // padding
    uint32_t m_callbackEnable; // +0x1C  if non-zero, Begin() fires callback at +0x10
    uint8_t  _pad20[16];       // padding to +0x30
    float    m_progress;       // guest +0x30: elapsed/duration; no lower clamp
    uint32_t m_patternIndex;   // +0x34  current swipe pattern (0-16)
    uint8_t  m_cyclePatterns;  // guest +0x38: nonzero cycles; zero selects randomly
    uint8_t  _pad39[3];        // padding

    // ── virtual methods ──
    virtual void Begin();      // [2] @ 0x82378ab0 - Initialize/reset transition
    virtual void Update(float deltaTime);  // [3] @ 0x82378bd0 - Update elapsed time and progress
    virtual void Render();     // [4] @ 0x82378c20 - Render the swipe effect
    virtual void OnComplete(); // [5] @ 0x82378d98 - Called when transition finishes
    virtual void Reset();      // [6] @ 0x82378de0 - Reset to initial state
};

