/**
 * gd_ai_data.hpp — game data classes: computer player tuning
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

#include "xml_data_node.hpp"

/** Base of the two entry kinds listed in a gdaiComeBackLogic: gdaiDeficit and gdaiLead. */
struct gdaiScoreGapNode : public xmlDataNode {
    uint8_t m_unk10[0x0C];          // +0x10  not identified
    int32_t m_listIndex;            // +0x1C  position in the owner's list
};

/** [vtable @ 0x8204215C] */
struct gdaiComeBackLogic : public xmlDataNode {
    struct NodeList {
        gdaiScoreGapNode** m_ppNodes;
        uint16_t m_count;
        uint16_t m_capacity;
    };

    NodeList m_leads;               // +0x10
    NodeList m_deficits;            // +0x18

    ~gdaiComeBackLogic() override;                  // [0]  @ 0x821EA040
    void OnChildrenLoaded() override;               // [3]  @ 0x821EA1B8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821EA0C8
    const char* GetKey() const override;            // [22] @ 0x821EA110
};

/** How the computer player uses its focus meter.  [vtable @ 0x82041E84] Slot 2 @ 0x821E9370 is not lifted. */
struct gdaiMeterLogic : public xmlDataNode {
    float m_awareness;              // +0x10  "Awareness"
    float m_chargeMeter;            // +0x14  "ChargeMeter"
    float m_conserveMeter;          // +0x18  "ConserveMeter"
    float m_doFocusShot;            // +0x1C  "DoFocusShot"
    float m_learningModifier;       // +0x20  "LearningModifier"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E91C0
    void RegisterFields() override;                 // [21] @ 0x821E92B0
    const char* GetKey() const override;            // [22] @ 0x821E9208
};


// ── gdaiData  [vtable @ 0x82041D4C] ──────────────────────────
struct gdaiData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiData();                  // [0] @ 0x821e88f0
    virtual void PostLoadProperties();  // [20] @ 0x821e8950
    virtual void Validate();  // [21] @ 0x821e8bc0
    virtual void PostLoadChildren();  // [22] @ 0x821e8998
};

// ── gdaiDataMgr  [vtable @ 0x820421C0] ──────────────────────────
struct gdaiDataMgr {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiDataMgr();                  // [0] @ 0x821eaa30
};

// ── gdaiDefPos  [vtable @ 0x82041DB4] ──────────────────────────
struct gdaiDefPos {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiDefPos();                  // [0] @ 0x821e8d50
    virtual void PostLoadProperties();  // [20] @ 0x821e8db0
    virtual void Validate();  // [21] @ 0x821e8ea8
    virtual void PostLoadChildren();  // [22] @ 0x821e8df8
};

// ── gdaiDeficit  [vtable @ 0x8204208C] ──────────────────────────
struct gdaiDeficit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiDeficit();                  // [0] @ 0x821ea670
    virtual void PostLoadProperties();  // [20] @ 0x821ea6d0
    virtual void Validate();  // [21] @ 0x821ea7c0
    virtual void PostLoadChildren();  // [22] @ 0x821ea718
};

// ── gdaiDifficulty  [vtable @ 0x82041FBC] ──────────────────────────
struct gdaiDifficulty {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiDifficulty();                  // [0] @ 0x821e9968
    virtual void vfn_3();  // [3] @ 0x821e9ab0
    virtual void PostLoadProperties();  // [20] @ 0x821e99c8
    virtual void PostLoadChildren();  // [22] @ 0x821e9a10
};

// ── gdaiLead  [vtable @ 0x820420F4] ──────────────────────────
struct gdaiLead {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiLead();                  // [0] @ 0x821ea850
    virtual void PostLoadProperties();  // [20] @ 0x821ea8b0
    virtual void Validate();  // [21] @ 0x821ea9a0
    virtual void PostLoadChildren();  // [22] @ 0x821ea8f8
};

// ── gdaiOffPos  [vtable @ 0x82041E1C] ──────────────────────────
struct gdaiOffPos {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiOffPos();                  // [0] @ 0x821e8f68
    virtual void PostLoadProperties();  // [20] @ 0x821e8fc8
    virtual void Validate();  // [21] @ 0x821e90b8
    virtual void PostLoadChildren();  // [22] @ 0x821e9010
};

// ── gdaiShotSelection  [vtable @ 0x82041EEC] ──────────────────────────
struct gdaiShotSelection {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiShotSelection();                  // [0] @ 0x821e9378
    virtual void PostLoadProperties();  // [20] @ 0x821e93d8
    virtual void Validate();  // [21] @ 0x821e94f8
    virtual void PostLoadChildren();  // [22] @ 0x821e9420
};

// ── gdaiSkillSet  [vtable @ 0x82041F54] ──────────────────────────
struct gdaiSkillSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiSkillSet();                  // [0] @ 0x821e96f0
    virtual void PostLoadProperties();  // [20] @ 0x821e9750
    virtual void Validate();  // [21] @ 0x821e9850
    virtual void PostLoadChildren();  // [22] @ 0x821e9798
};

// ── gdaiSkillStats  [vtable @ 0x82042024] ──────────────────────────
struct gdaiSkillStats {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdaiSkillStats();                  // [0] @ 0x821e9db0
    virtual void PostLoadProperties();  // [20] @ 0x821e9e10
    virtual void Validate();  // [21] @ 0x821e9f10
    virtual void PostLoadChildren();  // [22] @ 0x821e9e58
};
