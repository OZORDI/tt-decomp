/**
 * ik_body.cpp - restores the inverse kinematics of a creature after loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ik_body.hpp"

extern void* crIKSolverIterativeLimb_Constructor(void* solver);  // @ 0x8213C650, in ph_physics.cpp

namespace {

constexpr uint32_t kSpineVtable = 0x820336B0;
constexpr uint32_t kHeadVtable = 0x820336D4;
constexpr uint32_t kLimbVtable = 0x820336F8;
constexpr uint32_t kArmVtable = 0x82033724;
constexpr uint32_t kLegVtable = 0x82033750;
constexpr uint32_t kHumanoidVtable = 0x82033794;

constexpr uint32_t kSimpleSpineSolverVtable = 0x82033C84;
constexpr uint32_t kSimpleHeadSolverVtable = 0x82033C98;
constexpr uint32_t kGleicherLimbSolverVtable = 0x82033CAC;

/** The relocated pointer, for an initialiser. */
void* Placed(void*& pointer) {
    rage::RelocateOrClear(pointer);
    return pointer;
}

}  // namespace

namespace rage {

/** crIKSpine::crIKSpine @ 0x82136668 | size: 0x68, crIKHead::crIKHead @ 0x821368C8 | size: 0x68 */
crIKBoneChain::crIKBoneChain(const ResourceMap& map, uint32_t vtable) : m_vtable(vtable), m_unk08(map) {
    RelocateOrClear(m_unk04);
    for (int i = 0; i < m_unk08.GetCount(); ++i) {  // @ 0x82137940
        RelocateOrClear(m_unk08[i]);
    }
    RelocateOrClear(m_unk10);
}

/** crIKLimb::crIKLimb @ 0x82136B20 | size: 0x78 */
crIKLimb::crIKLimb(const ResourceMap&) : m_vtable(kLimbVtable) {
    for (void*& pointer : m_unk10) {
        RelocateOrClear(pointer);
    }
}

/** crIKBodyHumanoid::crIKBodyHumanoid @ 0x82135DA0 | size: 0x120 */
crIKBodyHumanoid::crIKBodyHumanoid(const ResourceMap& map)
    : m_vtable(kHumanoidVtable),
      m_unk04(Placed(m_unk04)),
      m_spine(map, kSpineVtable),
      m_head(map, kHeadVtable) {
    Relocate(m_arms, map);
    Relocate(m_legs, map);
    for (int side = 0; side < 2; ++side) {
        new (&m_arms[side]) crIKLimb(map);
        m_arms[side].m_vtable = kArmVtable;
        new (&m_legs[side]) crIKLimb(map);
        m_legs[side].m_vtable = kLegVtable;
    }
}

/** crIKSolver_Place @ 0x82136330 | size: 0x1F0 */
void crIKSolver_Place(crIKSolver*& solver) {
    if (!ResourceMap::IsLoading(solver)) {
        solver = nullptr;
        return;
    }
    const ResourceMap& map = *ResourceMap::GetCurrent();
    map.Fixup(solver);
    switch (solver->m_kind) {
        case crIKSolver::kSimpleSpine:
            solver->m_vtable = kSimpleSpineSolverVtable;
            map.Fixup(solver->m_unk30);
            break;
        case crIKSolver::kSimpleHead:
            solver->m_vtable = kSimpleHeadSolverVtable;
            map.Fixup(solver->m_unk30);
            break;
        case crIKSolver::kGleicherLimb:
            solver->m_vtable = kGleicherLimbSolverVtable;
            break;
        case crIKSolver::kIterativeLimb:
            crIKSolverIterativeLimb_Constructor(solver);
            break;
        default:
            break;
    }
}

}  // namespace rage
