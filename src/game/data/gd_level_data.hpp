/**
 * gd_level_data.hpp — game data classes: levels
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

// ── gdLevelData  [vtable @ 0x8203F124] ──────────────────────────
struct gdLevelData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdLevelData();                  // [0] @ 0x821dad98
    virtual void PostLoadProperties();  // [2] @ 0x821db9d0 (was vfn_2)
    virtual void PostLoadChildren();  // [3] @ 0x821dba38 (was vfn_3)
    virtual void IsType();              // [20] @ 0x821dae30 (was PostLoadProperties)
    virtual void GetTypeName();       // [22] @ 0x821dae78 (was PostLoadChildren)
};

// ── gdLevelDataManager  [vtable @ 0x8203F1F0] ──────────────────────────
struct gdLevelDataManager {
    void**      vtable;           // +0x00
};

// ── gdLevelDataRoot  [vtable @ 0x8203F18C] ──────────────────────────
struct gdLevelDataRoot {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdLevelDataRoot();                  // [0] @ 0x821dbe80
    virtual void IsType();              // [20] @ 0x821dbee0 (was PostLoadProperties)
    virtual void GetTypeName();       // [22] @ 0x821dbf28 (was PostLoadChildren)
};

// ── gdLevelPieceData  [vtable @ 0x8203F0BC] ──────────────────────────
struct gdLevelPieceData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdLevelPieceData();                  // [0] @ 0x821da720
    virtual void PostLoadProperties();  // [2] @ 0x821da978 (was vfn_2)
    virtual void IsType();              // [20] @ 0x821da7a0 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x821da8b0 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821da7e8 (was PostLoadChildren)
};

// ── gdLevelRegionalBias  [vtable @ 0x8203F054] ──────────────────────────
struct gdLevelRegionalBias {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdLevelRegionalBias();                  // [0] @ 0x821da570
    virtual void IsType();              // [20] @ 0x821da5d8 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x821da6b8 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821da620 (was PostLoadChildren)
};
