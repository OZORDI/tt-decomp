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

// ── gdBTgtBoneName  [vtable @ 0x8203D854] ──────────────────────────
struct gdBTgtBoneName {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x821d4df8
    virtual void PostLoadProperties();  // [20] @ 0x821d4b60
    virtual void Validate();  // [21] @ 0x821d4c98
    virtual void PostLoadChildren();  // [22] @ 0x821d4ba8
};

namespace gdBTgtBoneNameInner {

// ── gdBTgtBoneName::xmlNodeStructAvgFcnType  [vtable @ 0x8203E068] ──────────────────────────
struct xmlNodeStructAvgFcnType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x821d45e8
};

// ── gdBTgtBoneName::xmlNodeStructInterpFcnType  [vtable @ 0x8203E040] ──────────────────────────
struct xmlNodeStructInterpFcnType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x821d45d8
};

} // namespace gdBTgtBoneNameInner

// ── gdBlendTargetName  [vtable @ 0x8203D7EC] ──────────────────────────
struct gdBlendTargetName {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdBlendTargetName();                  // [0] @ 0x821d05d8
    virtual void vfn_3();  // [3] @ 0x821d48e8
    virtual void PostLoadProperties();  // [20] @ 0x821d4760
    virtual void Validate();  // [21] @ 0x821d4860
    virtual void PostLoadChildren();  // [22] @ 0x821d47a8
};

namespace gdBlendTargetNameInner {

// ── gdBlendTargetName::xmlNodeStructBlendFcnType  [vtable @ 0x8203E018] ──────────────────────────
struct xmlNodeStructBlendFcnType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x821d45c8
};

} // namespace gdBlendTargetNameInner

// ── gdBlendTargets  [vtable @ 0x8203D784] ──────────────────────────
struct gdBlendTargets {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_3();  // [3] @ 0x821d46d0
    virtual void PostLoadProperties();  // [20] @ 0x821d45f8
    virtual void PostLoadChildren();  // [22] @ 0x821d4640
};

// ── gdCharData  [vtable @ 0x8203DA54] ──────────────────────────
struct gdCharData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdCharData();                  // [0] @ 0x821d1988
    virtual void vfn_2();  // [2] @ 0x821d1b18
    virtual void vfn_3();  // [3] @ 0x821d1b58
    virtual void PostLoadProperties();  // [20] @ 0x821d1940
    virtual void Validate();  // [21] @ 0x821d19f8
    virtual void PostLoadChildren();  // [22] @ 0x821d1858
};

// ── gdCharDataMgr  [vtable @ 0x8203DAB8] ──────────────────────────
struct gdCharDataMgr {
    void**      vtable;           // +0x00
};

// ── gdCharEmoFactors  [vtable @ 0x8203DE64] ──────────────────────────
struct gdCharEmoFactors {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x821d2d08
    virtual void Validate();  // [21] @ 0x821d2df8
    virtual void PostLoadChildren();  // [22] @ 0x821d2d50
};

// ── gdCharIntensityFactors  [vtable @ 0x8203DDFC] ──────────────────────────
struct gdCharIntensityFactors {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdCharIntensityFactors();                  // [0] @ 0x821d2500
    virtual void PostLoadProperties();  // [20] @ 0x821d2820
    virtual void Validate();  // [21] @ 0x821d28e0
    virtual void PostLoadChildren();  // [22] @ 0x821d2868
};

// ── gdCharPlayerBias  [vtable @ 0x8203DD94] ──────────────────────────
struct gdCharPlayerBias {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdCharPlayerBias();                  // [0] @ 0x821d2750
    virtual void PostLoadProperties();  // [20] @ 0x821d2670
    virtual void Validate();  // [21] @ 0x821d27b8
    virtual void PostLoadChildren();  // [22] @ 0x821d26b8
};

// ── gdCharSweatFactors  [vtable @ 0x8203DECC] ──────────────────────────
struct gdCharSweatFactors {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x821d2eb8
    virtual void Validate();  // [21] @ 0x821d2fb0
    virtual void PostLoadChildren();  // [22] @ 0x821d2f00
};

// ── gdCrAttachmentData  [vtable @ 0x8203D6B4] ──────────────────────────
// Confirmed methods: PostLoadCreature
struct gdCrAttachmentData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdCrAttachmentData();                  // [0] @ 0x821d0168
    virtual void PostLoadProperties();  // [20] @ 0x821d06f8
    virtual void Validate();  // [21] @ 0x821d0740
    virtual void PostLoadChildren();  // [22] @ 0x821d0638

    // ── non-virtual methods (from debug strings) ──
    void PostLoadCreature();
};

// ── gdCrData  [vtable @ 0x8203D71C] ──────────────────────────
struct gdCrData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdCrData();                  // [0] @ 0x821d03c0
    virtual void PostLoadProperties();  // [20] @ 0x821d0b58
    virtual void Validate();  // [21] @ 0x821d1038
    virtual void PostLoadChildren();  // [22] @ 0x821d0ae0
};

// ── gdMotionRange  [vtable @ 0x8203E9BC] ──────────────────────────
struct gdMotionRange {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdMotionRange();                  // [0] @ 0x821da008
    virtual void vfn_2();  // [2] @ 0x821da240
    virtual void vfn_3();  // [3] @ 0x821da280
    virtual void PostLoadProperties();  // [20] @ 0x821da118
    virtual void Validate();  // [21] @ 0x821da160
    virtual void PostLoadChildren();  // [22] @ 0x821da068
};

// ── gdMotionRangeMgr  [vtable @ 0x8203EA20] ──────────────────────────
struct gdMotionRangeMgr {
    void**      vtable;           // +0x00
};
