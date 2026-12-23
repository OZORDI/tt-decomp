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
    virtual uint8_t IsType();               // [20] @ 0x823d4630 (was PostLoadProperties)
    virtual void RegisterFields();          // [21] @ 0x823d4730 (was Validate)
    virtual void* GetTypeName();            // [22] @ 0x823d4668 (was PostLoadChildren)
    virtual void Initialize();              // [23] @ 0x823d47a0 (was InitAssets)
    virtual void Terminate();               // [24] @ 0x823d47f8 (was ReleaseAssets)
    virtual void Reset();                   // [25] @ 0x823d4860 (was SetObjectFlags)
};

// ── plrSwingLogic  [vtable @ 0x8203A48C] ──────────────────────────
struct plrSwingLogic {
    void**      vtable;           // +0x00
};
