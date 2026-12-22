/**
 * gd_player_mgr.hpp — game data classes: player and prop managers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

// ── plrPlayerMgr  [2 vtables — template/MI] ──────────────────────────
// Multiple-inheritance object: has two vtable pointers at +0 and +16.
// Sub-object array starts at +20 (2 objects × 24 bytes = 48 bytes).
struct plrPlayerMgr {
    void**      vtable;           // +0x00 (m_vtable1 — primary vtable)
    uint32_t    _pad04[3];        // +0x04..+0x0F
    void**      m_vtable2;        // +0x10 (secondary vtable, MI base)
    uint32_t    _pad14;           // +0x14..+0x17
    uint8_t     m_subObjects[48]; // +0x14  two embedded sub-objects (2 × 24 bytes)

    // primary vtable alias (used in dtor to restore after destruction)
    void**& m_vtable1 = vtable;

    // ── virtual methods ──
    virtual ~plrPlayerMgr();                  // [0] @ 0x82188d40
    virtual void PostLoadProperties();  // [20] @ 0x82188b38
    virtual void Validate();  // [21] @ 0x82189ad8
    virtual void PostLoadChildren();  // [22] @ 0x82188b70
    virtual void vfn_23();  // [23] @ 0x82188dd8
    virtual void vfn_24();  // [24] @ 0x821893d8
    virtual void vfn_25();  // [25] @ 0x821894c8
    virtual void vfn_27();  // [27] @ 0x82189548
    virtual void vfn_28();  // [28] @ 0x821899e8
    virtual void vfn_29();  // [29] @ 0x82189a70
    virtual void vfn_30();  // [30] @ 0x82189ad0
    virtual void vfn_31();  // [31] @ 0x82189600
    virtual void vfn_32();  // [32] @ 0x82189738
};

// ── plrPropMgr  [vtable @ 0x820717C4] ──────────────────────────
struct plrPropMgr {
    void**      vtable;           // +0x00
    uint32_t    m_propertyId;     // +0x04
    uint32_t    _pad1[2];         // +0x08
    void*       m_prop1;          // +0x10 (16)
    void*       m_prop2;          // +0x14 (20)
    void*       m_assets[3];      // +0x18 (24, 28, 32)
    void*       m_relatedObj1;    // +0x24 (36)
    void*       m_relatedObj2;    // +0x28 (40)

    // ── virtual methods ──
    virtual ~plrPropMgr();                  // [0] @ 0x823d45c0
    virtual uint8_t PostLoadProperties();   // [20] @ 0x823d4630
    virtual void Validate();                // [21] @ 0x823d4730
    virtual void* PostLoadChildren();       // [22] @ 0x823d4668
    virtual void InitAssets();              // [23] @ 0x823d47a0
    virtual void ReleaseAssets();           // [24] @ 0x823d47f8
    virtual void SetObjectFlags();          // [25] @ 0x823d4860
};

// ── plrSwingLogic  [vtable @ 0x8203A48C] ──────────────────────────
struct plrSwingLogic {
    void**      vtable;           // +0x00
};
