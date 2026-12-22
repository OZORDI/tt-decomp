/**
 * ph_world.hpp — level, simulator, sleep and material manager declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {
struct phInst;

// ── rage::phLevelBase  [vtable @ 0x82059F24] ─────────────────────────────────
struct phLevelBase {
    void**      vtable;           // +0x00
};

// ── rage::phLevelNew  [vtable @ 0x82059894] ──────────────────────────────────
//
// Physics world / level. Manages collision pairs, object placement,
// and broadphase/narrowphase dispatch.
struct phLevelNew {
    void**      vtable;           // +0x00

    uint8_t     m_bInitialized;   // +0x0004  R:1
    uint32_t    m_pBodyAFlags;    // +0x0008  R:1  — body A flags
    uint32_t    m_nLevelCapacity; // +0x000c  R:2  — level capacity
    uint8_t     m_nLevelDirty;    // +0x000d  W:2  — dirty flag
    uint16_t    m_nObjects;       // +0x000e  R:6  — object count
    uint16_t    m_nStaticObjects; // +0x0010  R:3  — static object count
    uint16_t    m_nActivePairs;   // +0x0012  R:4 W:4
    uint16_t    m_nDynamicPairs;  // +0x0014  R:2 W:2  — dynamic pair count
    uint16_t    m_nCollisionPairs;// +0x0016  R:4 W:4
    uint16_t    m_nProcessedPairs;// +0x0018  R:10 W:4  — most-read counter
    uint16_t    m_nPendingPairs;  // +0x001a  R:1  — pending pair count
    uint32_t    m_pColliderArray;  // +0x001c  R:14 W:1 — collider object array (most-read ptr)
    uint32_t    m_pBroadphase;     // +0x0020  R:4 W:1  — broadphase structure ptr
    uint32_t    m_pNarrowphase;    // +0x0024  R:3 W:1  — narrowphase data ptr
    uint32_t    m_pConstraintArray;// +0x0028  R:8 W:1  — constraint array ptr
    uint32_t    m_pAABBMin;        // +0x0030  R:5      — world AABB minimum (vec4 at +0x30)
    uint8_t     _pad0x0034[28];
    uint32_t    m_fAABBMaxX;       // +0x0050  R:2      — world AABB max X (part of vec4 at +0x40)
    uint32_t    m_fAABBMaxY;       // +0x0054  R:1      — world AABB max Y
    uint32_t    m_fAABBMaxZ;       // +0x0058  R:2      — world AABB max Z
    uint32_t    m_pInstArray;      // +0x005c  R:21 W:2 — phInst array ptr (heavily read)
    uint32_t    m_pInstBounds;     // +0x0060  R:6 W:2  — inst bounds array ptr
    uint32_t    m_pInstTransforms; // +0x0064  R:5 W:2  — inst transform array ptr
    uint32_t    m_pInstFlags;      // +0x0068  R:7 W:2  — inst flag array ptr
    uint16_t    m_nInstCount;      // +0x006c  R:4 W:1  — instance count
    uint16_t    m_broadphaseCount; // +0x006e  R:2 W:3  — broadphase pair count
    uint32_t    m_pSimulator;      // +0x0070  R:23 W:2 — simulator ptr (most-read)
    uint32_t    m_pGravity;        // +0x0074  R:4 W:2  — gravity vector ptr

    virtual ~phLevelNew();                        // [0] @ 0x822DE2E0
    virtual void vfn_2();                         // [2] @ 0x822C50D8
    virtual void vfn_3();                         // [3] @ 0x822C5390
    virtual void vfn_4();                         // [4] @ 0x822C5638
    virtual void vfn_5();                         // [5] @ 0x822C5528
    virtual void vfn_6();                         // [6] @ 0x822C5698
    virtual void vfn_7();                         // [7] @ 0x822C5798
    virtual void vfn_8();                         // [8] @ 0x822C58B0
    virtual void vfn_9();                         // [9] @ 0x822C5898
    virtual void vfn_10();                        // [10] @ 0x822C4D78
    virtual void vfn_11();                        // [11] @ 0x822C5998
    virtual void vfn_12();                        // [12] @ 0x822C4E08
    virtual void vfn_13();                        // [13] @ 0x822C60B0
    virtual void vfn_14();                        // [14] @ 0x822C4D68
    virtual void vfn_15();                        // [15] @ 0x822C61B8
    virtual void vfn_16();                        // [16] @ 0x822C61D0
    virtual void vfn_17();                        // [17] @ 0x822DE3B8
    virtual void vfn_18();                        // [18] @ 0x822C6208
    virtual void vfn_19();                        // [19] @ 0x822C60B8
    virtual void vfn_20();                        // [20] @ 0x822C6138
    virtual void vfn_21();                        // [21] @ 0x822C85F0
    virtual void vfn_22();                        // [22] @ 0x822C76E8
    virtual void vfn_23();                        // [23] @ 0x822C7A38
    virtual void vfn_24();                        // [24] @ 0x822C7E78
    virtual void vfn_25();                        // [25] @ 0x822C8880
    virtual void vfn_26();                        // [26] @ 0x822C5030
    virtual void vfn_27();                        // [27] @ 0x822C8B50
    virtual void vfn_28();                        // [28] @ 0x822C72D0
    virtual void vfn_29();                        // [29] @ 0x822C7350
};

// ── rage::phMaterialMgr  [vtable @ 0x8204EA3C] ───────────────────────────────
struct phMaterialMgr {
    void**      vtable;           // +0x00

    virtual ~phMaterialMgr();                     // [0] @ 0x82228BE8
    virtual void vfn_7();                         // [7] @ 0x82410900
    virtual void vfn_14();                        // [14] @ 0x824109A0
    virtual void vfn_15();                        // [15] @ 0x82410AF0
};

// ── Impact list passed between the simulator and the breakable instances ─────
// Only the fields used by the decompiled functions are named.
struct phImpact {
    uint8_t  m_unk00[0x0C];
    int32_t  m_partA;             // +0x0C — composite part of instance A
    int32_t  m_partB;             // +0x10 — composite part of instance B
    uint8_t  m_unk14[0x4C];
    float    m_impulse[4];        // +0x60 — summed per part by FindWeakestInst
    uint8_t  m_unk70[0x30];
    uint32_t m_pInstA;            // +0xA0 — phInst*, 32-bit address
    uint32_t m_pInstB;            // +0xA4 — phInst*, 32-bit address
    uint8_t  m_unkA8[0x08];
};
static_assert(sizeof(phImpact) == 0xB0, "phImpact");

struct phImpactList {
    uint32_t m_count;             // +0x0000
    uint8_t  m_unk04[0x0C];
    phImpact m_impacts[96];       // +0x0010 — capacity not verified
    uint8_t  m_unk4210[0xA0];
    uint32_t m_pInstA;            // +0x42B0 — overrides the last impact's when set
    uint32_t m_pInstB;            // +0x42B4
};
static_assert(sizeof(phImpactList) == 0x42B8, "phImpactList");

// ── rage::phSimulator  [vtable @ 0x8205976C] ─────────────────────────────────
// Slots are called through `vtable`, so the methods are declared non-virtual and
// the fields keep their original offsets on a 32-bit target. Slots 4 to 7 are
// not decompiled: 0x822C1F00, 0x822C4308, 0x822C3128, 0x822C40C0.
struct phSimulator {
    void**      vtable;           // +0x00
    void*       m_pLevel;         // +0x04 — phLevelNew
    void*       m_unk08;          // +0x08
    uint8_t     m_unk0C;          // +0x0C — enables the first pass of PreUpdate
    uint8_t     m_unk0D;          // +0x0D — makes PreUpdate return early
    uint8_t     m_unk0E[0x1A];    // +0x0E
    void**      m_pInstances;     // +0x28 — see phSimulator_1CB0_p45
    uint16_t    m_instanceCount;  // +0x2C
    uint8_t     m_unk2E[0x42];    // +0x2E
    uint8_t     m_breakCallback[0x10];  // +0x70 — functor, function at its +0x0C

    phSimulator* dtor(uint32_t flags);             // [0]
    uint32_t scalarDtor(float timeStep);           // [1] — one update step
    void vfn_2(const phImpactList* impacts);       // [2]
    uint32_t preStep(float timeStep);              // [3]

    // Named by the debug string "phSimulator::FindWeakestInst(): Maximum number
    // of breakable components %d exceeded: %d".
    phInst* FindWeakestInst(const phImpactList* impacts, phInst** instances, int32_t instanceCount, float* outScore,
                            uint32_t unused, uint32_t* pairA, uint32_t* pairB);
};

// ── rage::phSleep  [vtable @ 0x8203327C] ─────────────────────────────────────
// Slots 0 (0x822C1A50) and 2 (0x822DD248) are not decompiled.
struct phSleep {
    uint32_t    m_pVtable;        // +0x00
    uint32_t    m_unk04;          // +0x04

    void Activate();              // [1] @ 0x822DD238
};

} // namespace rage
