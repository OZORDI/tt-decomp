/**
 * gd_shot_data.hpp — game data classes: shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * gdShotName and gdShotSet are read from the disassembly. The other classes are
 * generated skeletons: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

#include "xml_data_node.hpp"

// What the shots and the shot sets have in common.
struct gdNamedShot {
    uint8_t m_unk00[0x10];
    const char* m_pName;                // +0x10
};

// ── gdShotData  [vtable @ 0x8203F4E4] ──────────────────────────
struct gdShotData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdShotData();                  // [0] @ 0x821dcac8
    virtual void PostLoadProperties();  // [2] @ 0x821dccb0 (was vfn_2)
    virtual void IsType();              // [20] @ 0x821dcb40 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x821dcc28 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821dcb88 (was PostLoadChildren)
};

// ── gdShotDataMgr  [vtable @ 0x8203F63C] ──────────────────────────
struct gdShotDataMgr {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdShotDataMgr();                  // [0] @ 0x821dd908
};

// ── gdShotMultiSet  [vtable @ 0x8203F45C] ──────────────────────────
struct gdShotMultiSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdShotMultiSet();                  // [0] @ 0x821dd428
    virtual void PostLoadChildren();  // [3] @ 0x821dd5c0 (was vfn_3)
    virtual void IsType();              // [20] @ 0x821dd4a0 (was PostLoadProperties)
    virtual void RegisterFields();  // [21] @ 0x821dd038 (was Validate)
    virtual void GetTypeName();       // [22] @ 0x821dd4f8 (was PostLoadChildren)
    virtual void vfn_24();  // [24] @ 0x821dd750
    virtual void vfn_25();  // [25] @ 0x821dd770
    virtual void vfn_26();  // [26] @ 0x821dd790
    virtual void vfn_27();  // [27] @ 0x821dd7b0
    virtual void vfn_28();  // [28] @ 0x821dd7d0
    virtual void vfn_29();  // [29] @ 0x821dd7f0
    virtual void vfn_30();  // [30] @ 0x821dd850
    virtual void vfn_31();  // [31] @ 0x821dd8a0
};

// ── gdShotName  [vtable @ 0x8203F54C] ──────────────────────────
// A "gdShotName" element: names one camera shot of the set it is in.
struct gdShotName : public xmlDataNode {
    char* m_pName = nullptr;            // +0x10  "Name"

    ~gdShotName() override;                         // [0]  @ 0x821DCD20
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DCD88
    void RegisterFields() override;                 // [21] @ 0x821DCE60
    const char* GetTypeName() const override;       // [22] @ 0x821DCDD0 (was GetKey)
};

// ── gdShotSet  [vtable @ 0x8203F5B4] ──────────────────────────
// A list of camera shots, with the one in use. gdShotMultiSet overrides most
// of these methods, so they are all virtual.
struct gdShotSet : public xmlDataNode {
    char* m_pName = nullptr;            // +0x10  "Name"
    uint8_t m_bCanUserCycle = 0;        // +0x14  "CanUserCycle"
    gdShotName** m_ppShotNames = nullptr;   // +0x18  the children that are gdShotName nodes
    uint16_t m_shotNameCount = 0;       // +0x1C
    uint16_t m_shotNameCapacity = 0;    // +0x1E
    int32_t* m_pShotIndices = nullptr;  // +0x20  indices into the shot list, -1: no such shot
    uint16_t m_shotIndexCount = 0;      // +0x24
    uint16_t m_shotIndexCapacity = 0;   // +0x26
    int32_t m_current = 0;              // +0x28

    ~gdShotSet() override;                          // [0]  @ 0x821DCE80 (body 0x821DCED0)
    void PostLoadChildren() override;               // [3]  @ 0x821DD0A0 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821DCF40
    void RegisterFields() override;                 // [21] @ 0x821DD038
    const char* GetTypeName() const override;       // [22] @ 0x821DCF88 (was GetKey)
    virtual int32_t GetShotCount() const;           // [23] @ 0x821DD1D8
    virtual gdNamedShot* GetShot(int32_t position) const;           // [24] @ 0x821DD1E0
    virtual int32_t GetShotIndex(int32_t position) const;           // [25] @ 0x821DD218
    virtual const char* GetShotName(int32_t position) const;        // [26] @ 0x821DD228
    virtual int32_t GetCurrentShotIndex() const;    // [27] @ 0x821DD268
    virtual const char* GetCurrentShotName() const; // [28] @ 0x821DD280
    virtual void SetCurrent(int32_t position);      // [29] @ 0x821DD318
    virtual void FindShots();                       // [30] @ 0x821DD320
    virtual bool SelectNext();                      // [31] @ 0x821DD3C8
};

// All shots and shot sets, object at *0x8271A314. It is gdShotDataMgr by the
// way it is used; only these two lists are known.
struct gdShotListsView {
    uint8_t m_unk00[0x24];
    gdNamedShot** m_ppShots;            // +0x24
    uint16_t m_shotCount;               // +0x28
    uint16_t m_shotCapacity;            // +0x2A
    gdNamedShot** m_ppShotSets;         // +0x2C
    uint16_t m_shotSetCount;            // +0x30
    uint16_t m_shotSetCapacity;         // +0x32
};

int32_t FindShot(const gdShotListsView* lists, const char* name);       // @ 0x821DDAF0
int32_t FindShotSet(const gdShotListsView* lists, const char* name);    // @ 0x821DDB70
