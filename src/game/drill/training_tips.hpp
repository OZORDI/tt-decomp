/**
 * training_tips.hpp — conditions for the tips shown during a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each class says when one kind of tip is due and which dialog shows it. The
 * settings come from XML; field names in quotes are the attribute names.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"

// Type ids, see xml_data_node.hpp.
enum : uint32_t {
    TYPE_HIT_TIP                      = 0x825C5EC4,
    TYPE_SERVE_TIP                    = 0x825C5F44,
    TYPE_FOCUS_METER_TIP              = 0x825C5F48,
    TYPE_FORCED_FROM_TABLE_CENTER_TIP = 0x825C5F4C,
    TYPE_NO_SOFT_SHOTS_TIP            = 0x825C5F50,
    TYPE_TOO_FAR_FROM_TABLE_TIP       = 0x825C5F54,
    TYPE_BAD_SOFT_SHOT_TIP            = 0x825C5F58,
    TYPE_BACKSPIN_TIP                 = 0x825C5F5C,
    TYPE_FIRST_SERVE_TIP              = 0x825C5F60,
    TYPE_REVIEW_ONLY_TIP              = 0x825C5F64,
};

enum tipKind : int32_t {
    TIP_HIT = 0,
    TIP_SERVE = 1,
    TIP_FOCUS_METER = 2,
    TIP_BACKSPIN = 3,
    TIP_FORCED_FROM_TABLE_CENTER = 4,
    TIP_NO_SOFT_SHOTS = 5,
    TIP_TOO_FAR_FROM_TABLE = 6,
    TIP_BAD_SOFT_SHOT = 7,
    TIP_FIRST_SERVE = 8,
    TIP_REVIEW_ONLY = 9,        // only in the list of the pause menu
};

/** First base class of every tip, 0x14 bytes. Its real name is not known. */
struct tipDataBase {
    int32_t m_timesShown = 0;       // +0x04
    int32_t m_maxTimesShown = 1;    // +0x08
    int32_t m_tipKind;              // +0x0C  a tipKind, different for each class
    bool    m_bReviewable = true;   // +0x10  in the list of the pause menu; false only for the "no soft shots" tip

    bool CanShowAgain() const { return m_timesShown < m_maxTimesShown; }

    explicit tipDataBase(int32_t tipKind) : m_tipKind(tipKind) {}
    virtual int32_t GetDialogId() const = 0;        // [0]
    // Destroying a tip through its xmlDataNode part is what the original does
    // (thunk at 0x821F2AB8); this class has no virtual destructor.

protected:
    ~tipDataBase() = default;
};

/** Counts the hit and serve tips use. Either InARow, or AtLeast and OutOf, is set. */
struct tipCounts {
    int32_t m_atLeast = -1;     // "AtLeast"
    int32_t m_outOf = -1;       // "OutOf"
    int32_t m_inARow = -1;      // "InARow"
};

/** [vtables 0x82043300, 0x8204330C], 0x38 bytes */
struct hitTipData : public tipDataBase, public xmlDataNode {
    enum HitTipType : int32_t {     // names from the XML enumeration @ 0x825CB5B4
        LATE_SWING,
        NO_SPIN,
        BAD_POSITION,
        SIDESPIN_BAD_POSITION,
        CHARGES_BUT_MISSES,
        NOT_MOVING_TABLE_TARGET,
        HIT_TIP_TYPE_COUNT,
    };

    int32_t   m_type = -1;          // +0x24  "Type"
    tipCounts m_counts;             // +0x28
    float     m_param1 = -1.0f;     // +0x34  "Param1"

    hitTipData() : tipDataBase(TIP_HIT) {}
    int32_t GetDialogId() const override;           // [0]  @ 0x821F2130
    void PostLoadProperties() override;             // [2]  @ 0x821F2298 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2188
    void RegisterFields() override;                 // [21] @ 0x821F21D0
    const char* GetTypeName() const override;       // [22] @ 0x82115BD8 (was GetKey)
};

/** [vtables 0x82043398, 0x820433A4], 0x34 bytes */
struct serveTipData : public tipDataBase, public xmlDataNode {
    enum ServeTipType : int32_t {   // name from the XML enumeration @ 0x825CB5B8
        DID_NOT_CLEAR_NET,
        SERVE_TIP_TYPE_COUNT,
    };

    int32_t   m_type = -1;          // +0x24  "Type"
    tipCounts m_counts;             // +0x28

    serveTipData() : tipDataBase(TIP_SERVE) {}
    int32_t GetDialogId() const override;           // [0]  @ 0x821F2158
    void PostLoadProperties() override;             // [2]  @ 0x821F2410 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2320
    void RegisterFields() override;                 // [21] @ 0x821F2368
    const char* GetTypeName() const override;       // [22] @ 0x82115CB8 (was GetKey)
};

/** [vtables 0x82043430, 0x8204343C], 0x30 bytes */
struct focusMeterTipData : public tipDataBase, public xmlDataNode {
    int32_t m_focusMeterFills = 3;  // +0x24  "FocusMeterFills"
    int32_t m_focusShotsUsed = 0;   // +0x28  "FocusShotsUsed"
    int32_t m_dialogId = 6;         // +0x2C

    focusMeterTipData() : tipDataBase(TIP_FOCUS_METER) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x82488838
    void PostLoadProperties() override;             // [2]  @ 0x821F2550 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2498
    void RegisterFields() override;                 // [21] @ 0x821F24E0
    const char* GetTypeName() const override;       // [22] @ 0x82115D90 (was GetKey)
};

/** [vtables 0x820434A0, 0x820434AC], 0x2C bytes */
struct forcedFromTableCenterTipData : public tipDataBase, public xmlDataNode {
    int32_t m_atLeastPointLost = 4; // +0x24  "AtLeastPointLost"
    int32_t m_dialogId = 4;         // +0x28

    forcedFromTableCenterTipData() : tipDataBase(TIP_FORCED_FROM_TABLE_CENTER) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x82135B18
    void PostLoadProperties() override;             // [2]  @ 0x821F2628 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F25C0
    void RegisterFields() override;                 // [21] @ 0x821F2608
    const char* GetTypeName() const override;       // [22] @ 0x82115E68 (was GetKey)
};

/** [vtables 0x82043510, 0x8204351C], 0x30 bytes */
struct noSoftShotsTipData : public tipDataBase, public xmlDataNode {
    int32_t m_atLeastGame = 2;      // +0x24  "AtLeastGame"
    int32_t m_softShotsUsed = 0;    // +0x28  "SoftShotsUsed"
    int32_t m_dialogId = 48;        // +0x2C

    noSoftShotsTipData() : tipDataBase(TIP_NO_SOFT_SHOTS) { m_bReviewable = false; }
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x82488838
    void PostLoadProperties() override;             // [2]  @ 0x821F2730 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2678
    void RegisterFields() override;                 // [21] @ 0x821F26C0
    const char* GetTypeName() const override;       // [22] @ 0x82115F38 (was GetKey)
};

/** [vtables 0x82043580, 0x8204358C], 0x2C bytes */
struct tooFarFromTableTipData : public tipDataBase, public xmlDataNode {
    int32_t m_timesPerGame = 2;     // +0x24  "TimesPerGame"
    int32_t m_dialogId = 50;        // +0x28

    tooFarFromTableTipData() : tipDataBase(TIP_TOO_FAR_FROM_TABLE) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x82135B18
    void PostLoadProperties() override;             // [2]  @ 0x821F2808 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F27A0
    void RegisterFields() override;                 // [21] @ 0x821F27E8
    const char* GetTypeName() const override;       // [22] @ 0x82116010 (was GetKey)
};

/** [vtables 0x820435F0, 0x820435FC], 0x2C bytes */
struct badSoftShotTipData : public tipDataBase, public xmlDataNode {
    int32_t m_timesPerMatch = 2;    // +0x24  "TimesPerMatch"
    int32_t m_dialogId = 52;        // +0x28

    badSoftShotTipData() : tipDataBase(TIP_BAD_SOFT_SHOT) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x82135B18
    void PostLoadProperties() override;             // [2]  @ 0x821F28C0 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2858
    void RegisterFields() override;                 // [21] @ 0x821F28A0
    const char* GetTypeName() const override;       // [22] @ 0x821160E8 (was GetKey)
};

/** [vtables 0x82043660, 0x8204366C], 0x28 bytes. No attributes of its own. */
struct backspinTipData : public tipDataBase, public xmlDataNode {
    int32_t m_dialogId = 3;         // +0x24

    backspinTipData() : tipDataBase(TIP_BACKSPIN) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x821F2180
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2910
    void RegisterFields() override {}               // [21] empty in the original
    const char* GetTypeName() const override;       // [22] @ 0x821161C0 (was GetKey)
};

/** [vtables 0x820436D0, 0x820436DC], 0x28 bytes. No attributes of its own. */
struct firstServeTipData : public tipDataBase, public xmlDataNode {
    int32_t m_dialogId = 183;       // +0x24

    firstServeTipData() : tipDataBase(TIP_FIRST_SERVE) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x821F2180
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F2958
    void RegisterFields() override {}               // [21] empty in the original
    const char* GetTypeName() const override;       // [22] @ 0x82116288 (was GetKey)
};

/** [vtables 0x82043740, 0x8204374C], 0x28 bytes */
struct reviewOnlyTipData : public tipDataBase, public xmlDataNode {
    static constexpr int32_t kDialogCount = 210;

    int32_t m_dialogId = 0;         // +0x24  "DialogID"

    reviewOnlyTipData() : tipDataBase(TIP_REVIEW_ONLY) {}
    int32_t GetDialogId() const override { return m_dialogId; }     // [0]  @ 0x821F2180
    void PostLoadProperties() override;             // [2]  @ 0x821F2A68 (was OnFieldsLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F29A0
    void RegisterFields() override;                 // [21] @ 0x821F2A48
    const char* GetTypeName() const override;       // [22] @ 0x82116358 (was GetKey)
};
