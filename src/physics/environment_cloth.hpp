/**
 * environment_cloth.hpp — a cloth that is a part of a level and not worn by anyone: the net of the table.
 *
 * environmentCloth keeps the parts together: a drawable, the simulation, the physics instance that makes other objects
 * touch it, and the controller that copies the simulated points to the vertices of the drawable. All of them come from
 * a resource. Their destructors and the behavior itself are in cloth.cpp.
 */
#pragma once

#include "ph_inst.hpp"
#include "platform/layout.h"
#include "ph_soft_body.hpp"
#include "ph_verlet_cloth.hpp"

namespace rage {

struct ResourceMap;

/** Connects the points of a cloth with the vertices of a drawable. 32-bit layout of the original. [vtable @ 0x82071C40] See also fxCloth. */
struct clothController {
    uint32_t m_pVtable;           // +0x00
    uint32_t m_pCloth;            // +0x04  phVerletCloth
    uint32_t m_pDrawable;         // +0x08  rmcDrawable
    uint32_t m_pPointOfVertex;    // +0x0C  int32_t[], -1 = none
    uint32_t m_pVertexOfPoint;    // +0x10  int32_t[]
    int32_t  m_lod;               // +0x14
    int32_t  m_model;             // +0x18
    int32_t  m_geometry;          // +0x1C
    int32_t  m_fixedVertexCount;  // +0x20
    uint8_t  m_skippedBeforeLimitsDistance[8];  // not described here
    uint8_t  m_limitsDistance;    // +0x2C
    uint8_t  m_paddingAfterLimitsDistance[3];
    // For each vertex the same number four times, see PullBack.
    uint32_t m_pPullOffsets;      // +0x30  phVec4[]
    uint32_t m_pMaxDistances;     // +0x34  phVec4[]
    uint32_t m_pPullFactors;      // +0x38  phVec4[]
};
static_assert(sizeof(clothController) == 0x3C, "clothController");

/** rage::phClothVerletInst [vtable @ 0x82071BAC]: only the destructor is its own. */
struct phClothVerletInst : rage::phInst {
    /** For an instance in a resource. It is a part of clothInstancePointer_Place in the image. */
    explicit phClothVerletInst(const rage::ResourceMap& map);
    // The destructor adds nothing. [0] @ 0x823D7C90

    uint32_t m_pReserved;  // +0x50  a pointer, purpose unknown
};

TT_ASSERT_SIZE(phClothVerletInst, 0x54);

/** 32-bit layout of the original. [vtable @ 0x82071C34] */
struct environmentCloth {
    uint32_t m_pVtable;      // +0x00
    uint32_t m_pDrawable;    // +0x04  rmcDrawable
    uint32_t m_pBehavior;    // +0x08  phClothVerletBehavior
    uint32_t m_pBound;       // +0x0C
    uint32_t m_pController;  // +0x10  clothController
    uint32_t m_pInstance;    // +0x14  phClothVerletInst
    uint32_t m_pArchetype;   // +0x18

    rage::phVerletCloth* Cloth() const {
        return phGuestPtr<const rage::phClothVerletBehavior>(m_pBehavior)->m_pCloth;
    }
};
static_assert(sizeof(environmentCloth) == 0x1C, "environmentCloth");

}  // namespace rage

using rage::phClothVerletInst;

/** For an object in the resource that is being loaded. */
void* environmentCloth_PlaceResource(void* self);                                       // @ 0x823D7E30
void  clothController_PlaceResource(void* self, const rage::ResourceMap* map);          // @ 0x823D87B8

/**
 * Before the simulation: puts the fixed points where the vertices of the drawable are and pulls the others back to
 * their first positions if they are too far away.
 */
void  clothController_MoveFixedPoints(void* self);                                      // @ 0x823D8A20
/** After it: copies the points to the vertices. */
void  clothController_UpdateVertices(void* self);                                       // @ 0x823D8910
