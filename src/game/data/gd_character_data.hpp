/**
 * gd_character_data.hpp — game data classes: characters: blend targets, attachments, moods and motion ranges
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

// gdBlendTargets, gdBlendTargetName and gdBTgtBoneName are in gd_blend_targets.hpp.

// gdCharData, gdCharDataMgr and the gdChar*Factors are in gd_char_data.hpp.

// gdCrAttachmentData and gdCrData are in gd_cr_data.hpp.

// ── gdMotionRange  [vtable @ 0x8203E9BC] ──────────────────────────
struct gdMotionRange {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdMotionRange();                  // [0] @ 0x821da008
    virtual void PostLoadProperties();  // [2] @ 0x821da240 (was vfn_2)
    virtual void PostLoadChildren();  // [3] @ 0x821da280 (was vfn_3)
    virtual void IsType();              // [20] @ 0x821da118 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x821da160 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821da068 (was PostLoadChildren)
};

// ── gdMotionRangeMgr  [vtable @ 0x8203EA20] ──────────────────────────
struct gdMotionRangeMgr {
    void**      vtable;           // +0x00
};
