/**
 * ik_body.hpp - inverse kinematics of a humanoid skeleton
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The parts of the body know the bones, the solvers move them. Only what
 * restores the objects from a resource file is written so far, so the classes
 * have no methods and their vtables are given by address. The class names are
 * from the type information of the image, those of the fields are not.
 */
#pragma once

#include "rage/data/at_array.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

struct AnimBone;

namespace rage {

/** Common to crIKSpine and crIKHead, which only differ in their vtable. */
struct crIKBoneChain {
    /** For an object that was loaded as a resource. The original has one copy per class. */
    crIKBoneChain(const ResourceMap& map, uint32_t vtable);

    uint32_t          m_vtable;     // +0x00
    void*             m_unk04;      // +0x04
    atArray<void*>    m_unk08;      // +0x08
    void*             m_unk10;      // +0x10
    uint8_t           m_pad14[0x2C];  // +0x14
};

/** An arm or a leg (vtable of the base class crIKLimb @ 0x820336F8). */
struct crIKLimb {
    /** For an object that was loaded as a resource. @ 0x82136B20 */
    explicit crIKLimb(const ResourceMap& map);

    uint32_t m_vtable;       // +0x00
    uint8_t  m_pad04[0x0C];  // +0x04
    void*    m_unk10[8];     // +0x10
    uint8_t  m_pad30[0x30];  // +0x30
};

/** Vtable @ 0x82033794. */
struct crIKBodyHumanoid {
    /** For an object that was loaded as a resource. @ 0x82135DA0 */
    explicit crIKBodyHumanoid(const ResourceMap& map);

    uint32_t      m_vtable;  // +0x00
    void*         m_unk04;   // +0x04
    crIKLimb*     m_arms;    // +0x08  crIKArm[2]
    crIKLimb*     m_legs;    // +0x0C  crIKLeg[2]
    crIKBoneChain m_spine;   // +0x10
    crIKBoneChain m_head;    // +0x50
};

/** Moves a part of the body to a goal. */
struct crIKSolver {
    enum Kind : uint32_t {
        kSimpleSpine   = 0,
        kSimpleHead    = 1,
        kGleicherLimb  = 2,
        kIterativeLimb = 3,
    };

    uint32_t m_vtable;       // +0x00
    uint32_t m_kind;         // +0x04
    uint8_t  m_pad08[0x28];  // +0x08
    void*    m_unk30;        // +0x30  the spine and the head only; the limbs keep a number here
};

/** Restores the solver behind a pointer that can be a part of a resource. @ 0x82136330 */
void crIKSolver_Place(crIKSolver*& solver);

/** The solvers of a creature; the class is not known. */
struct crIKSolverSet {
    struct Element {
        uint8_t     m_pad00[0x40];  // +0x00
        crIKSolver* m_solver;       // +0x40
        uint8_t     m_pad44[0x0C];  // +0x44
    };

    /** For an object that was loaded as a resource. In 0x820C8778, which also relocates the pointer to it. */
    explicit crIKSolverSet(const ResourceMap& map) : m_elements(map) {
        RelocateOrClear(m_unk00);
        RelocateOrClear(m_unk04);
        for (int i = 0; i < m_elements.m_count; ++i) {
            crIKSolver_Place(m_elements[i].m_solver);
        }
    }

    void*            m_unk00;     // +0x00
    void*            m_unk04;     // +0x04
    atArray<Element> m_elements;  // +0x08
};

}  // namespace rage
