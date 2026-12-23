/**
 * pong_ball_physics.cpp — Colliders, impact list and activation for ball hits
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These are engine functions (addresses 0x822C1C60 to 0x822D5400, among the
 * physics code). They are here because the ball code is what uses them so far.
 */

#include "pong_ball_internal.hpp"

#include <cmath>

using namespace pongGuest;

extern pongImpactList g_pairBroadphaseScratch;  // @ 0x825CBCF0

namespace {

uint8_t BoundType(const pongPhysInst* instance) {
    return FieldAt<uint8_t>(GuestPtr<void>(instance->Bound()), 0x04);
}

uint8_t BoundType(const pongPhysCollider* collider) {
    return BoundType(GuestPtr<pongPhysInst>(collider->m_pInstance));
}

void CopyMatrix(vec3* destination, const vec3* source) {
    for (int row = 0; row < 4; ++row)
        destination[row] = source[row];
}

void Scale(vec3& v, float factor) {
    v = { v.x * factor, v.y * factor, v.z * factor, v._pad * factor };
}

// Shortens a vector to the given length and scales a second one with it.
void ClampLength(vec3& v, vec3& companion, float maximum) {
    const float lengthSquared = v.x * v.x + v.y * v.y + v.z * v.z;
    if (!(lengthSquared > maximum * maximum))
        return;
    const float inverse = lengthSquared == 0.0f ? 0.0f : 1.0f / std::sqrt(lengthSquared);
    const float factor  = maximum * inverse;
    Scale(v, factor);
    Scale(companion, factor);
}

}  // namespace

// ── pongPhysCollider ─────────────────────────────────────────────────────

/** pongPhysCollider::ClampVelocity @ 0x822CAE18 | size: 0x8C */
void pongPhysCollider::ClampVelocity() {
    ClampLength(m_velocity, m_unk100, m_maxSpeed);
}

/** pongPhysCollider::ClampAngularVelocity @ 0x822CAEA8 | size: 0x8C */
void pongPhysCollider::ClampAngularVelocity() {
    ClampLength(m_angularVelocity, m_unk110, m_maxAngularSpeed);
}

/**
 * pongPhysCollider::SyncWithInstance @ 0x822CAA88 | size: 0xE8
 *
 * Takes over the velocities (slots 4 and 5) and the last matrix (slot 2) of
 * the instance.
 */
void pongPhysCollider::SyncWithInstance() {
    vec3 velocity;
    CallVirtual(GuestPtr<void>(m_pInstance), 4, &velocity);
    CallVirtual<void, const vec3*>(this, 40, &velocity);
    ClampVelocity();
    CallVirtual(GuestPtr<void>(m_pInstance), 5, &velocity);
    CallVirtual<void, const vec3*>(this, 42, &velocity);
    ClampAngularVelocity();
    CopyMatrix(m_matrix, CallVirtual<const vec3*>(GuestPtr<void>(m_pInstance), 2));
}

/**
 * pongPhysCollider::Reset @ 0x822CA9B8 | size: 0xCC
 *
 * Reads the values of slots 7 to 10 of the archetype and starts from the state
 * of the instance.
 */
void pongPhysCollider::Reset() {
    void* archetype = GuestPtr<void>(GuestPtr<pongPhysInst>(m_pInstance)->m_pArchetype);
    m_unk064 = CallVirtual<float>(archetype, 7);
    m_unk068 = CallVirtual<float>(archetype, 8);
    m_unk070 = *CallVirtual<const vec3*>(archetype, 9);
    m_unk080 = *CallVirtual<const vec3*>(archetype, 10);
    CallVirtual(this, 7);
    SyncWithInstance();
}

// ── pongImpactList ───────────────────────────────────────────────────────

/** pongImpactList::Clear @ 0x82294330 | size: 0xB4 — the fourth lanes of the rotation rows are kept */
void pongImpactList::Clear() {
    m_count   = 0;
    m_unk0004 = 0;
    m_unk0008 = 0;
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
void pongImpactList::SetCollider(int side, pongPhysCollider* collider) {
    const pongPhysInst* instance = GuestPtr<pongPhysInst>(collider->m_pInstance);
    m_pCollider[side]       = AddressOf(collider);
    m_pInstance[side]       = collider->m_pInstance;
    m_pBound[side]          = instance->Bound();
    m_pInstanceMatrix[side] = AddressOf(instance->m_matrix);
    CopyMatrix(m_matrix[side], collider->m_matrix);
}

/** Fills one side from an instance without a collider. */
void pongImpactList::SetInstance(int side, pongPhysInst* instance) {
    const vec3* matrix = CallVirtual<const vec3*>(instance, 2);
    m_pCollider[side]       = 0;
    m_pInstance[side]       = AddressOf(instance);
    m_pBound[side]          = instance->Bound();
    m_pInstanceMatrix[side] = AddressOf(instance->m_matrix);
    CopyMatrix(m_matrix[side], matrix);
}

/**
 * pongImpactList::ReplaceWithCollider @ 0x822CD500 | size: 0xEC
 *
 * Fills the first side if `instance` is what it holds, else the second.
 */
void pongImpactList::ReplaceWithCollider(pongPhysCollider* collider, const void* instance) {
    SetCollider(m_pInstance[0] == AddressOf(instance) ? 0 : 1, collider);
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
    void* bound = GuestPtr<void>(
        impactIndex == -1 ? m_pBound[side]
                          : GuestPtr<pongPhysInst>(impact->m_pInstance[side])->Bound());

    const int32_t part = impact->m_part[side];
    if (CallVirtual<bool>(bound, 17, part) && impact->m_materialSource == side + 1)
        return CallVirtual<const rage::phMaterial*>(bound, 15, part);

    int32_t element = impact->m_element[side];
    if (impact->m_materialSource == 0)
        element >>= 2;
    return CallVirtual<const rage::phMaterial*>(bound, 14, element, part);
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
        void* instance = GuestPtr<void>(m_pInstance[side]);
        void* collider = GuestPtr<void>(m_pCollider[side]);
        if (!instance) {
            const pongPhysInst* own = GuestPtr<pongPhysInst>(impact->m_pInstance[side]);
            instance = GuestPtr<void>(impact->m_pInstance[side]);
            collider = ActiveCollider(own->m_levelIndex);
        }
        const vec3* point = &impact->m_contactPoint[side];
        if (collider)
            CallVirtual(collider, 18, point, &velocity[side], impact->m_part[side]);
        else
            CallVirtual(instance, 6, point, &velocity[side], impact->m_part[side]);
    }
    impact->m_relativeVelocity = {
        velocity[0].x - velocity[1].x,
        velocity[0].y - velocity[1].y,
        velocity[0].z - velocity[1].z,
        velocity[0]._pad - velocity[1]._pad,
    };
}

/** pongImpactList::ComputeMaterialsAndVelocities @ 0x822CDA60 | size: 0xD0 */
void pongImpactList::ComputeMaterialsAndVelocities() {
    for (int32_t i = 0; i < m_count; ++i) {
        const void* first  = GetMaterial(i, true);
        const void* second = GetMaterial(i, false);
        pongImpact& impact = m_impacts[i];

        const float friction    = FieldAt<float>(second, 0x0C) * FieldAt<float>(first, 0x0C);
        const float restitution = FieldAt<float>(second, 0x10) * FieldAt<float>(first, 0x10);
        impact.m_friction    = friction >= 0.0f ? friction : 0.0f;
        impact.m_restitution = restitution - 1.0f >= 0.0f ? 1.0f : restitution;
        ComputeRelativeVelocity(&impact);
    }
}

/** @ 0x822CD5F0 | size: 0xA0 */
void pongImpactList_SetFirstInstance(void* /*unused*/, pongPhysInst* instance) {
    g_pairBroadphaseScratch.SetInstance(0, instance);
}

/** @ 0x822CD690 | size: 0xA0 */
void pongImpactList_SetSecondInstance(void* /*unused*/, pongPhysInst* instance) {
    g_pairBroadphaseScratch.SetInstance(1, instance);
}

/**
 * pongImpactList_SetTwoColliders @ 0x822CD228 | size: 0x194
 *
 * The one with the lower bound type becomes the second; if they are equal, a
 * stays first.
 */
void pongImpactList_SetTwoColliders(void* /*unused*/, pongPhysCollider* a, pongPhysCollider* b) {
    g_pairBroadphaseScratch.Clear();
    const int sideOfA = BoundType(a) < BoundType(b) ? 1 : 0;
    g_pairBroadphaseScratch.SetCollider(sideOfA, a);
    g_pairBroadphaseScratch.SetCollider(1 - sideOfA, b);
}

/** pongImpactList_SetColliderAndInstance @ 0x822CD3C0 | size: 0x13C — ordered as above */
void pongImpactList_SetColliderAndInstance(void* /*unused*/, pongPhysCollider* collider,
                                           pongPhysInst* instance) {
    g_pairBroadphaseScratch.Clear();
    if (BoundType(collider) < BoundType(instance)) {
        pongImpactList_SetFirstInstance(nullptr, instance);
        g_pairBroadphaseScratch.SetCollider(1, collider);
    } else {
        g_pairBroadphaseScratch.SetCollider(0, collider);
        pongImpactList_SetSecondInstance(nullptr, instance);
    }
}

// ── rage::phSimulator ────────────────────────────────────────────────────

/**
 * phSimulator_ActivateFor @ 0x822D5400 | size: 0xD0
 *
 * Activates an inactive instance and returns whether that worked; true for
 * other instances. The context becomes the last argument of the activation.
 */
bool phSimulator_ActivateFor(void* context, pongPhysInst* instance) {
    if (LevelState(instance->m_levelIndex) != rage::PH_LEVEL_INACTIVE)
        return true;
    rage::phSimulator* const simulator = rage::phSimulator_Current();
    if (simulator->IsRefused(instance->m_levelIndex))
        return false;
    return simulator->Activate(instance->m_levelIndex, 0, 0, 0, AddressOf(context)) != nullptr;
}
