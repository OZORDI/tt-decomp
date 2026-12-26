/**
 * pong_ball_physics.cpp — Colliders, impact list and activation for ball hits
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These are engine functions (addresses 0x822C1C60 to 0x822D5400, among the
 * physics code). They are here because the ball code is what uses them so far.
 */

#include "pong_ball_internal.hpp"
#include "physics/ph_world.hpp"

using namespace pongGuest;

namespace {

/** The simulator's list for two objects. rage::phImpactList and pongImpactList are the same. */
pongImpactList& PairImpacts() {
    return reinterpret_cast<pongImpactList&>(g_pairBroadphaseScratch);
}

uint8_t BoundType(const rage::phInst* instance) {
    return rage::phInst_GetBound(instance)->m_type;
}

uint8_t BoundType(const rage::phCollider* collider) {
    return BoundType(GuestPtr<rage::phInst>(collider->m_pInstance));
}

void CopyMatrix(vec3* destination, const vec3* source) {
    for (int row = 0; row < 4; ++row)
        destination[row] = source[row];
}

}  // namespace

// ── pongImpactList ───────────────────────────────────────────────────────

/** pongImpactList::Clear @ 0x82294330 | size: 0xB4 — the fourth lanes of the rotation rows are kept */
void pongImpactList::Clear() {
    m_count   = 0;
    m_reservedAfterCount = 0;
    m_reservedFlag = 0;
    for (int side = 0; side < 2; ++side) {
        vec3* matrix = m_matrix[side];
        for (int row = 0; row < 3; ++row) {
            matrix[row].x = row == 0 ? 1.0f : 0.0f;
            matrix[row].y = row == 1 ? 1.0f : 0.0f;
            matrix[row].z = row == 2 ? 1.0f : 0.0f;
        }
        matrix[3] = {};
        m_pInstanceMatrix[side] = 0;
        m_pBound[side]    = 0;
        m_pCollider[side] = 0;
        m_pInstance[side] = 0;
    }
}

/** Fills one side from a collider. The original has this code in each caller. */
void pongImpactList::SetCollider(int side, rage::phCollider* collider) {
    const rage::phInst* instance = GuestPtr<rage::phInst>(collider->m_pInstance);
    m_pCollider[side]       = phGuestAddress(collider);
    m_pInstance[side]       = collider->m_pInstance;
    m_pBound[side]          = instance->Archetype()->m_pBound;
    m_pInstanceMatrix[side] = phGuestAddress(&instance->m_matrix);
    CopyMatrix(m_matrix[side], &AsVec3(collider->m_lastMatrix.row[0]));
}

/** Fills one side from an instance without a collider. */
void pongImpactList::SetInstance(int side, rage::phInst* instance) {
    const phMat44* matrix = instance->GetLastMatrix();
    m_pCollider[side]       = 0;
    m_pInstance[side]       = phGuestAddress(instance);
    m_pBound[side]          = instance->Archetype()->m_pBound;
    m_pInstanceMatrix[side] = phGuestAddress(&instance->m_matrix);
    CopyMatrix(m_matrix[side], &AsVec3(matrix->row[0]));
}

/**
 * pongImpactList::ReplaceWithCollider @ 0x822CD500 | size: 0xEC
 *
 * Fills the first side if `instance` is what it holds, else the second.
 */
void pongImpactList::ReplaceWithCollider(rage::phCollider* collider, const void* instance) {
    SetCollider(m_pInstance[0] == phGuestAddress(instance) ? 0 : 1, collider);
}

/**
 * pongImpactList::GetMaterial @ 0x822CD730 | size: 0x118
 *
 * Material of the first or second object at an impact. Index -1 uses the
 * bounds of the list itself; the part is then read from in front of the list,
 * as in the original.
 */
const rage::phMaterial* pongImpactList::GetMaterial(int32_t impactIndex, bool first) {
    const int side = first ? 0 : 1;
    const pongImpact* impact = reinterpret_cast<const pongImpact*>(
        reinterpret_cast<const uint8_t*>(m_impacts) + impactIndex * static_cast<int32_t>(sizeof(pongImpact)));
    const phBound* bound = GuestPtr<phBound>(
        impactIndex == -1 ? m_pBound[side]
                          : GuestPtr<rage::phInst>(impact->m_pInstance[side])->Archetype()->m_pBound);

    const int32_t part = impact->m_part[side];
    if (bound->IsPolygonal(part) && impact->m_materialSource == side + 1)
        return bound->GetComponentMaterial(part);

    int32_t element = impact->m_element[side];
    if (impact->m_materialSource == 0)
        element >>= 2;
    return bound->GetMaterialFromPartIndex(element, part);
}

/**
 * pongImpactList::ComputeRelativeVelocity @ 0x822CDB30 | size: 0x174
 *
 * Difference of the velocities of the two objects at their contact points. A
 * moving object is asked through its collider, others through the instance.
 */
void pongImpactList::ComputeRelativeVelocity(pongImpact* impact) {
    vec3 velocity[2];
    for (int side = 0; side < 2; ++side) {
        rage::phInst* instance = GuestPtr<rage::phInst>(m_pInstance[side]);
        const rage::phCollider* collider = GuestPtr<rage::phCollider>(m_pCollider[side]);
        if (!instance) {
            instance = GuestPtr<rage::phInst>(impact->m_pInstance[side]);
            collider = ActiveCollider(instance->m_levelIndex);
        }
        const vec3* point = &impact->m_contactPoint[side];
        if (collider)
            collider->GetPointVelocity(reinterpret_cast<const phVec4*>(point),
                                       reinterpret_cast<phVec4*>(&velocity[side]), impact->m_part[side]);
        else
            instance->GetPointVelocity(reinterpret_cast<const phVec4*>(point),
                                       reinterpret_cast<phVec4*>(&velocity[side]), impact->m_part[side]);
    }
    impact->m_relativeVelocity = {
        velocity[0].x - velocity[1].x,
        velocity[0].y - velocity[1].y,
        velocity[0].z - velocity[1].z,
        velocity[0].w - velocity[1].w,
    };
}

/** pongImpactList::ComputeMaterialsAndVelocities @ 0x822CDA60 | size: 0xD0 */
void pongImpactList::ComputeMaterialsAndVelocities() {
    for (int32_t i = 0; i < m_count; ++i) {
        const rage::phMaterial* first  = GetMaterial(i, true);
        const rage::phMaterial* second = GetMaterial(i, false);
        pongImpact& impact = m_impacts[i];

        const float friction    = second->m_friction * first->m_friction;
        const float restitution = second->m_elasticity * first->m_elasticity;
        impact.m_friction    = friction >= 0.0f ? friction : 0.0f;
        impact.m_restitution = restitution - 1.0f >= 0.0f ? 1.0f : restitution;
        ComputeRelativeVelocity(&impact);
    }
}

/** @ 0x822CD5F0 | size: 0xA0 */
void pongImpactList_SetFirstInstance(void* /*unused*/, rage::phInst* instance) {
    PairImpacts().SetInstance(0, instance);
}

/** @ 0x822CD690 | size: 0xA0 */
void pongImpactList_SetSecondInstance(void* /*unused*/, rage::phInst* instance) {
    PairImpacts().SetInstance(1, instance);
}

/**
 * pongImpactList_SetTwoColliders @ 0x822CD228 | size: 0x194
 *
 * The one with the lower bound type becomes the second; if they are equal, a
 * stays first.
 */
void pongImpactList_SetTwoColliders(void* /*unused*/, rage::phCollider* a, rage::phCollider* b) {
    PairImpacts().Clear();
    const int sideOfA = BoundType(a) < BoundType(b) ? 1 : 0;
    PairImpacts().SetCollider(sideOfA, a);
    PairImpacts().SetCollider(1 - sideOfA, b);
}

/** pongImpactList_SetColliderAndInstance @ 0x822CD3C0 | size: 0x13C — ordered as above */
void pongImpactList_SetColliderAndInstance(void* /*unused*/, rage::phCollider* collider,
                                           rage::phInst* instance) {
    PairImpacts().Clear();
    if (BoundType(collider) < BoundType(instance)) {
        pongImpactList_SetFirstInstance(&PairImpacts(), instance);
        PairImpacts().SetCollider(1, collider);
    } else {
        PairImpacts().SetCollider(0, collider);
        pongImpactList_SetSecondInstance(&PairImpacts(), instance);
    }
}

// ── rage::phSimulator ────────────────────────────────────────────────────

/**
 * phSimulator_ActivateFor @ 0x822D5400 | size: 0xD0
 *
 * Activates an inactive instance and returns whether that worked; true for
 * other instances. The context becomes the last argument of the activation.
 */
bool phSimulator_ActivateFor(void* context, rage::phInst* instance) {
    if (LevelState(instance->m_levelIndex) != rage::PH_LEVEL_INACTIVE)
        return true;
    rage::phSimulator* const simulator = rage::phSimulator_Current();
    if (simulator->IsRefused(instance->m_levelIndex))
        return false;
    return simulator->Activate(instance->m_levelIndex, 0, 0, 0, phGuestAddress(context)) != nullptr;
}
