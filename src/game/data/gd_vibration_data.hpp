/**
 * gd_vibration_data.hpp — game data classes: controller vibration
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

// ── gdVibActuator  [vtable @ 0x8204A16C] ──────────────────────────
struct gdVibActuator {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdVibActuator();                  // [0] @ 0x8220e940
    virtual void vfn_3();  // [3] @ 0x8220ebd8
    virtual void PostLoadProperties();  // [20] @ 0x8220eb70
    virtual void Validate();  // [21] @ 0x8220ebb8
    virtual void PostLoadChildren();  // [22] @ 0x8220ead0
};

// ── gdVibEffect  [vtable @ 0x8204A1D4] ──────────────────────────
struct gdVibEffect {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdVibEffect();                  // [0] @ 0x8240dcb8
    virtual void vfn_3();  // [3] @ 0x8220ee28
    virtual void PostLoadProperties();  // [20] @ 0x8220edc0
    virtual void Validate();  // [21] @ 0x8220ee08
    virtual void PostLoadChildren();  // [22] @ 0x8220ed28
};

// ── gdVibEvent  [vtable @ 0x8204A244] ──────────────────────────
// Confirmed methods: PostLoadProperties
struct gdVibEvent {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdVibEvent();                  // [0] @ 0x8220f8b0
    virtual void PostLoadProperties();  // [20] @ 0x8220fa50
    virtual void Validate();  // [21] @ 0x8220faa8
    virtual void PostLoadChildren();  // [22] @ 0x8220f9b0
    virtual void vfn_23();  // [23] @ 0x8220f918

};

// ── gdVibMgr  [vtable @ 0x8204A238] ──────────────────────────
struct gdVibMgr {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdVibMgr();                  // [0] @ 0x8220ef98
};

// ── gdVibSample  [vtable @ 0x8204A104] ──────────────────────────
struct gdVibSample {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8220e8f8
    virtual void PostLoadProperties();  // [20] @ 0x8220e840
    virtual void Validate();  // [21] @ 0x8220e888
    virtual void PostLoadChildren();  // [22] @ 0x8220e7a0
};

// ── gdVibrator  [vtable @ 0x8204A0F4] ──────────────────────────
struct gdVibrator {
    void**      vtable;           // +0x00
};
