/**
 * ph_material_mgr.hpp — the list of surface materials and the materials themselves.
 * Guest layouts. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

#include <stdint.h>

/** Material of a surface: a pongSurface, vtable 0x8204F70C. */
struct phMaterialLayout {
    uint32_t m_pVtable;          // +0x00
    int32_t  m_unk04;            // +0x04  2
    uint32_t m_pName;            // +0x08
    float    m_friction;         // +0x0C
    float    m_elasticity;       // +0x10
    float    m_grip;             // +0x14
    float    m_drag;             // +0x18
    float    m_width;            // +0x1C
    float    m_height;           // +0x20
    float    m_depth;            // +0x24
    int16_t  m_ptxIndex[2];      // +0x28  -1: none
    float    m_ptxThreshold[2];  // +0x2C
    int16_t  m_effect;           // +0x34  -1: none
    int16_t  m_soundEffect;      // +0x36  -1: none
    int16_t  m_unk38;            // +0x38
    uint8_t  m_unk3A[2];
};
static_assert(sizeof(phMaterialLayout) == 0x3C, "phMaterialLayout");

/** RAGE's growable array header, here of materials. */
struct phMaterialArray {
    uint32_t m_pElements;  // +0x00
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
};

/** The material list, a phMaterialMgrImpl with vtable 0x8204EAEC. Its base ends at +0x08. */
struct phMaterialMgrLayout {
    uint32_t         m_pVtable;          // +0x00
    uint32_t         m_pFolder;          // +0x04  path the materials were loaded from; owned
    phMaterialLayout m_default;          // +0x08  material 0
    struct {
        uint32_t m_pBuckets;             // +0x44
        uint16_t m_bucketCount;          // +0x48
        uint16_t m_entryCount;           // +0x4A
    } m_byName;                          // from name to phMaterialLayout*
    phMaterialArray  m_materials;        // +0x4C  material i + 1 is element i
};
PH_CHECK_OFFSET(phMaterialMgrLayout, m_materials, 0x4C);
static_assert(sizeof(phMaterialMgrLayout) == 0x54, "phMaterialMgrLayout");

extern "C" phMaterialLayout* pongSurface_Construct(phMaterialLayout* material);  // @ 0x82243E20

/** Makes the material manager at 0x826066E4, with only the material "default". Inlined in shShell::Start. */
void phMaterialMgrImpl_Create();
/** Slot 1 @ 0x8222A040 — loads all materials of the current folder. */
void phMaterialMgrImpl_LoadAll(void* self, int extraCount);
/** Slot 2 @ 0x82229E90 — deletes the material manager. */
void phMaterialMgrImpl_Shutdown(void* self);
