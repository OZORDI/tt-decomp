/**
 * ik_resource.cpp - restores the inverse kinematics of a creature after loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The constructors leave the fields alone, apart from the pointers and the vtable.
 * Only the iterative solver has no constructor for this and starts anew.
 */

#include "ik_solver.hpp"

#include <new>

extern const QuatPose g_identityQuatPose;  // @ 0x825CB850

namespace rage {

// ── The body ────────────────────────────────────────────────────────────────

crIKBoneList::crIKBoneList(const ResourceMap& map) : m_bones(m_bones), m_count(m_count), m_capacity(m_capacity) {
    Relocate(m_bones, map);
    for (int i = 0; i < m_count; ++i) {  // @ 0x82137940
        RelocateOrClear(m_bones[i]);
    }
}

/** crIKSpine::crIKSpine @ 0x82136668 | size: 0x68 */
crIKSpine::crIKSpine(const ResourceMap& map) : m_spineBones(map) {
    RelocateOrClear(m_rootBone);
    RelocateOrClear(m_pelvisBone);
}

/** crIKHead::crIKHead @ 0x821368C8 | size: 0x68 */
crIKHead::crIKHead(const ResourceMap& map) : m_neckBones(map) {
    RelocateOrClear(m_spineBone);
    RelocateOrClear(m_headBone);
}

/** crIKLimb::crIKLimb @ 0x82136B20 | size: 0x78 */
crIKLimb::crIKLimb(const ResourceMap&) {
    for (AnimBone*& bone : m_bones) {
        RelocateOrClear(bone);
    }
}

crIKBodyBase::crIKBodyBase(const ResourceMap&) {
    RelocateOrClear(m_skeleton);
}

/** crIKBodyHumanoid::crIKBodyHumanoid @ 0x82135DA0 | size: 0x120 */
crIKBodyHumanoid::crIKBodyHumanoid(const ResourceMap& map) : crIKBodyBase(map), m_spine(map), m_head(map) {
    Relocate(m_arms, map);
    Relocate(m_legs, map);
    for (int side = 0; side < 2; ++side) {
        new (&m_arms->m_sides[side]) crIKArm(map);
        new (&m_legs->m_sides[side]) crIKLeg(map);
    }
}

// ── The solvers ─────────────────────────────────────────────────────────────

crIKSolverSimple::crIKSolverSimple(const ResourceMap& map) {
    Relocate(m_lastMatrices, map);
}

/** crIKSolverIterativeLimb::crIKSolverIterativeLimb @ 0x8213C650 | size: 0xAC */
crIKSolverIterativeLimb::crIKSolverIterativeLimb()
    : m_stepCount(10), m_unk34(0.08726647f), m_maxStepAngle(0.2617994f), m_startBlend(0.75f), m_resultBlend(0.25f) {
    m_kind = kIterativeLimb;
    m_hasLimits = false;
    m_hasPlainMatrices = false;
    m_effector = g_identityQuatPose;
}

/** crIKSolverBase::Place @ 0x82136330 | size: 0x1F0 */
void crIKSolverBase::Place(crIKSolverBase*& solver) {
    if (!ResourceMap::IsLoading(solver)) {
        solver = nullptr;
        return;
    }
    const ResourceMap& map = *ResourceMap::GetCurrent();
    map.Fixup(solver);
    switch (solver->m_kind) {
        case kSimpleSpine:
            new (solver) crIKSolverSimpleSpine(map);
            break;
        case kSimpleHead:
            new (solver) crIKSolverSimpleHead(map);
            break;
        case kGleicherLimb:
            new (solver) crIKSolverGleicherLimb;
            break;
        case kIterativeLimb:
            new (solver) crIKSolverIterativeLimb();
            break;
        default:
            break;
    }
}

}  // namespace rage
