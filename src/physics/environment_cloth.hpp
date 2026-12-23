/**
 * environment_cloth.hpp — a cloth that is a part of a level and not worn by anyone: the net of the table.
 *
 * environmentCloth keeps the parts together: a drawable, the simulation, the physics instance that makes other objects
 * touch it, and the controller that copies the simulated points to the vertices of the drawable. All of them come from
 * a resource. Their destructors and the behavior itself are in cloth.cpp.
 */
#pragma once

#include "ph_inst.hpp"
#include "ph_verlet_cloth.hpp"

namespace rage { struct ResourceMap; }

/** Lets a cloth take part in the physics of a level. [vtable @ 0x82079010] */
struct clothBehaviorLayout {
    uint32_t   m_pVtable;    // +0x00
    uint32_t   m_pInstance;  // +0x04  the instance that carries the cloth
    uint32_t   m_pCloth;     // +0x08  phVerletCloth
    uint8_t    m_collides;   // +0x0C  0: contacts are ignored
    uint8_t    m_unk0D[3];
    rage::phClothArray m_instances;  // +0x10  instances touching the cloth this frame
    rage::phClothArray m_colliders;  // +0x18  the matching second pointer of the contact, or null
};
PH_CHECK_OFFSET(clothBehaviorLayout, m_instances, 0x10);
static_assert(sizeof(clothBehaviorLayout) == 0x20, "clothBehaviorLayout");

/** Connects the points of a cloth with the vertices of a drawable. [vtable @ 0x82071C40] See also fxCloth. */
struct clothControllerLayout {
    uint32_t m_pVtable;           // +0x00
    uint32_t m_pCloth;            // +0x04  phVerletCloth
    uint32_t m_pDrawable;         // +0x08  rmcDrawable
    uint32_t m_pPointOfVertex;    // +0x0C  int32_t[], -1 = none
    uint32_t m_pVertexOfPoint;    // +0x10  int32_t[]
    int32_t  m_lod;               // +0x14
    int32_t  m_model;             // +0x18
    int32_t  m_geometry;          // +0x1C
    int32_t  m_fixedVertexCount;  // +0x20
    uint8_t  m_unk24[8];
    uint8_t  m_limitsDistance;    // +0x2C
    uint8_t  m_unk2D[3];
    // For each vertex the same number four times, see PullBack.
    uint32_t m_pPullOffsets;      // +0x30  phVec4[]
    uint32_t m_pMaxDistances;     // +0x34  phVec4[]
    uint32_t m_pPullFactors;      // +0x38  phVec4[]
};
static_assert(sizeof(clothControllerLayout) == 0x3C, "clothControllerLayout");

/** rage::phClothVerletInst [vtable @ 0x82071BAC]: only the destructor is its own. */
struct phClothVerletInst : rage::phInst {
    /** For an instance in a resource. It is a part of clothInstancePointer_Place in the image. */
    explicit phClothVerletInst(const rage::ResourceMap& map);
    // The destructor adds nothing. [0] @ 0x823D7C90

    uint32_t m_pUnk50;  // +0x50  a pointer
};
static_assert(sizeof(void*) != 4 || sizeof(phClothVerletInst) == 0x54, "phClothVerletInst");

/** [vtable @ 0x82071C34] */
struct environmentClothLayout {
    uint32_t m_pVtable;      // +0x00
    uint32_t m_pDrawable;    // +0x04  rmcDrawable
    uint32_t m_pBehavior;    // +0x08  clothBehaviorLayout
    uint32_t m_pBound;       // +0x0C
    uint32_t m_pController;  // +0x10  clothControllerLayout
    uint32_t m_pInstance;    // +0x14  phClothVerletInst
    uint32_t m_pArchetype;   // +0x18

    rage::phVerletCloth* Cloth() const {
        return phGuestPtr<rage::phVerletCloth>(phGuestPtr<const clothBehaviorLayout>(m_pBehavior)->m_pCloth);
    }
};
static_assert(sizeof(environmentClothLayout) == 0x1C, "environmentClothLayout");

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
