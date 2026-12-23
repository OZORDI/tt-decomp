/**
 * ph_impact_response.cpp — what the impacts of a list do to their objects.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An object is asked through its collider if it has one, else through the
 * instance. A list is about two objects, or each impact names its own.
 */

#include "ph_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include <math.h>

extern "C" uint32_t g_phCollisionFlags;            // @ 0x825C48E8
extern "C" void nop_8240E6D0(const char* format, ...);  // the original's log function, empty @ 0x8240E6D0
extern rage::phImpactList g_pairBroadphaseScratch;  // @ 0x825CBCF0
extern void* g_phSimulatorPtr;                     // @ 0x825F5BD0
extern uint32_t g_playerManagerPtr;                // @ 0x826065E4  the physics level
extern "C" float g_cm_frameTime;                   // @ 0x825CAEC0
extern float g_phNearlyStillDistance;              // @ 0x825C48E0

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const uint32_t kReportManyImpacts = 0x200;  // of g_phCollisionFlags
const int kManyImpacts = 0x48;

uint32_t LevelIndex(uint32_t instance) {
    return FieldAt<uint16_t>(phGuestPtr(instance), 0x08);
}

phCollider* ActiveCollider(uint32_t levelIndex) {
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(levelIndex);
}

/** Collider of an instance that is in the level, else null. */
phCollider* ColliderInLevel(uint32_t instance) {
    const uint32_t levelIndex = LevelIndex(instance);
    return levelIndex != kInvalidLevelIndex ? ActiveCollider(levelIndex) : nullptr;
}

/** Whether pushing the object vertically is limited to what it is pushed anyway. */
bool HasLimitedPush(uint32_t collider) {
    if (collider == 0) {
        return false;
    }
    const void* instance = phGuestPtr(phGuestPtr<phCollider>(collider)->m_pInstance);
    return (FieldAt<uint16_t>(PointerAt(instance, 0x04), 0x18) & 1) != 0;
}

/** Where the impulses on one side of a list go. */
enum ImpactTarget {
    TARGET_NONE = 0,
    TARGET_INSTANCE = 1,   // the instance of the list
    TARGET_COLLIDER = 2,   // its collider
    TARGET_OF_IMPACT = 3,  // the instance of each impact
};

ImpactTarget GetTarget(uint32_t instance, uint32_t collider) {
    if (instance == 0) {
        return TARGET_OF_IMPACT;
    }
    if (collider != 0) {
        const uint32_t own = phGuestPtr<phCollider>(collider)->m_pInstance;
        if (own != 0 && LevelIndex(own) != kInvalidLevelIndex) {
            return TARGET_COLLIDER;
        }
    }
    return LevelIndex(instance) != kInvalidLevelIndex ? TARGET_INSTANCE : TARGET_NONE;
}

} // namespace

/** phImpactList::GetInvMassMatrix (phSimulator_D848_2hr) @ 0x822CD848 | size: 0x104 — of one object at an impact */
void phImpactList::GetInvMassMatrix(const phImpact* impact, phMat44* out, bool first, uint32_t /*unused*/) const {
    const int side = first ? 0 : 1;
    uint32_t instance = m_pInst[side];
    phCollider* collider = phGuestPtr<phCollider>(m_pCollider[side]);
    if (instance == 0) {
        instance = impact->m_pInst[side];
        collider = ActiveCollider(LevelIndex(instance));
    }
    const phVec4* point = &impact->m_position[side];
    if (collider != nullptr) {
        phGuestVCall<15>(collider, out, point, 0, 0, 0, &g_phUnitAxes[0]);
    } else {
        phGuestVCall<31>(phGuestPtr(instance), out, point, 0, 0, 0, &g_phUnitAxes[0]);
    }
}

/**
 * phImpactList::TestPair (atSingleton_D950_h) @ 0x822CD950 | size: 0x110
 *
 * Finds the impacts of the two objects of g_pairBroadphaseScratch (bound slot
 * 27). Returns whether there are any. The arguments are not used.
 */
bool phImpactList::TestPair(void* /*unused*/, bool /*unusedFlag*/) {
    phImpactList& list = g_pairBroadphaseScratch;
    if (list.m_pCollider[0] != 0 && list.m_pCollider[1] != 0) {
        for (int side = 0; side < 2; side++) {
            phGuestPtr<phCollider>(list.m_pCollider[side])
                ->GetLastMatrixFor(&list.m_lastMatrix[side], phGuestPtr<phCollider>(list.m_pCollider[1 - side]));
        }
    }

    const int first = list.m_firstOfPair;
    const bool isHit = (phGuestVCall<27, uint32_t>(phGuestPtr(list.m_pBound[0]), &list) & 0xFF) != 0;
    if (!isHit) {
        return false;
    }
    for (int i = first; i < list.m_count; i++) {
        list.m_impacts[i].m_pInst[0] = list.m_pInst[0];
        list.m_impacts[i].m_pInst[1] = list.m_pInst[1];
    }
    if ((g_phCollisionFlags & kReportManyImpacts) && list.m_count > kManyImpacts) {
        const void* nameA = PointerAt(PointerAt(phGuestPtr(list.m_pInst[0]), 0x04), 0x08);
        const void* nameB = PointerAt(PointerAt(phGuestPtr(list.m_pInst[1]), 0x04), 0x08);
        nop_8240E6D0("There are %i impacts in a collision between %s and %s", list.m_count, nameA, nameB);
    }
    return true;
}

/**
 * phImpactList::ComputePushes (phBoundCapsule_DC98) @ 0x822CDC98 | size: 0x284
 *
 * Splits the depth of each impact between the objects by their inverse masses.
 * A downward push on one object is given to the other as an upward one.
 */
void phImpactList::ComputePushes() {
    for (int i = 0; i < m_count; i++) {
        phImpact& impact = m_impacts[i];
        if (impact.m_isContact) {
            continue;
        }
        const float distance = impact.m_depth - g_phNearlyStillDistance;
        if (distance <= 0.0f) {
            impact.m_push[0] = kZero;
            impact.m_push[1] = kZero;
            continue;
        }

        float invMassSq[2];
        for (int side = 0; side < 2; side++) {
            invMassSq[side] = 0.0f;
            if (m_pCollider[side] != 0) {
                const float invMass = phGuestPtr<phCollider>(m_pCollider[side])->m_invMass;
                invMassSq[side] = invMass * invMass;
            }
        }
        float shareA = 0.5f;
        float shareB = 0.5f;
        if (invMassSq[0] > invMassSq[1]) {
            shareA = 1.0f / (sqrtf(invMassSq[1] / invMassSq[0]) + 1.0f);
            shareB = 1.0f - shareA;
        } else if (invMassSq[1] > invMassSq[0]) {
            shareB = 1.0f / (sqrtf(invMassSq[0] / invMassSq[1]) + 1.0f);
            shareA = 1.0f - shareB;
        }

        phVec4 pushA = impact.m_normal * (shareA * distance);
        phVec4 pushB = impact.m_normal * -(shareB * distance);
        if (pushA.y < 0.0f && invMassSq[1] > 0.0f) {
            const float up = -pushA.y;
            pushB.y += HasLimitedPush(m_pCollider[1]) ? phSelect(up - pushB.y, pushB.y, up) : up;
            pushA.y = 0.0f;
        } else if (pushB.y < 0.0f && invMassSq[0] > 0.0f) {
            const float up = -pushB.y;
            pushA.y += HasLimitedPush(m_pCollider[0]) ? phSelect(up - pushA.y, pushA.y, up) : up;
            pushB.y = 0.0f;
        }
        impact.m_push[0] = pushA;
        impact.m_push[1] = pushB;
    }
}

/**
 * phImpactList_ApplyImpulse (phSimulator_E2F0_2hr) @ 0x822CE2F0 | size: 0x15C
 *
 * Applies an impulse and a push to one side of the list, at a part of it. The
 * instance is that of the impact, used with TARGET_OF_IMPACT only.
 */
void phImpactList_ApplyImpulse(void* /*unused*/, const phVec4* impulse, const phVec4* position, int32_t part,
                               const phVec4* push, uint32_t /*unused*/, void* listInstance, void* instance,
                               phCollider* collider, const phCollider* other, int target, bool /*unused*/) {
    if (target == TARGET_OF_IMPACT) {
        if (instance == nullptr) {
            return;
        }
        collider = ColliderInLevel(AddressOf(instance));
        if (collider == nullptr) {
            phGuestVCall<10>(instance, impulse, position, part, push);
            return;
        }
    } else if (target == TARGET_INSTANCE) {
        phGuestVCall<10>(listInstance, impulse, position, part, push);
        return;
    } else if (target != TARGET_COLLIDER) {
        return;
    }
    phGuestVCall<34>(collider, impulse, position, part, push, other);
}

/** phImpactList_ApplyForce (phSimulator_E450_2h) @ 0x822CE450 | size: 0x124 — as above for a resting contact */
void phImpactList_ApplyForce(void* /*unused*/, const phVec4* force, const phVec4* position, int32_t part,
                             const phVec4* push, uint32_t /*unused*/, void* listInstance, void* instance,
                             phCollider* collider, int target, bool /*unused*/) {
    if (target != TARGET_COLLIDER) {
        if (target == TARGET_INSTANCE) {
            instance = listInstance;
        } else if (instance == nullptr) {
            return;
        }
        collider = target == TARGET_INSTANCE ? nullptr : ColliderInLevel(AddressOf(instance));
        if (collider == nullptr) {
            phGuestVCall<11>(instance, force, position, part);
            return;
        }
    }
    phGuestVCall<31>(collider, force, position, part);  // ApplyForce
    phGuestVCall<24>(collider, push);                   // AccumulatePush
}

/** phImpactList::Apply (phSimulator_DF20) @ 0x822CDF20 | size: 0x220 — to both objects; the arguments are not used */
void phImpactList::Apply(uint32_t, uint32_t, uint32_t, bool) {
    const int targets[2] = {GetTarget(m_pInst[0], m_pCollider[0]), GetTarget(m_pInst[1], m_pCollider[1])};
    for (int i = 0; i < m_count; i++) {
        const phImpact& impact = m_impacts[i];
        alignas(16) const phVec4 impulses[2] = {impact.m_impulse, kZero - impact.m_impulse};
        for (int side = 0; side < 2; side++) {
            if (impact.m_isContact) {
                phImpactList_ApplyForce(this, &impulses[side], &impact.m_position[side], impact.m_part[side],
                                        &impact.m_push[side], 0, phGuestPtr(m_pInst[side]),
                                        phGuestPtr(impact.m_pInst[side]), phGuestPtr<phCollider>(m_pCollider[side]),
                                        targets[side], false);
            } else {
                phImpactList_ApplyImpulse(this, &impulses[side], &impact.m_position[side], impact.m_part[side],
                                          &impact.m_push[side], 0, phGuestPtr(m_pInst[side]),
                                          phGuestPtr(impact.m_pInst[side]), phGuestPtr<phCollider>(m_pCollider[side]),
                                          phGuestPtr<phCollider>(m_pCollider[1 - side]), targets[side], false);
            }
        }
    }
}

/**
 * phImpactList_ApplyImpulseNow (phSimulator_E578_w) @ 0x822CE578 | size: 0xE4
 *
 * Changes the velocity of a collider at once; an instance takes it in slot 14.
 */
void phImpactList_ApplyImpulseNow(void* /*unused*/, const phVec4* impulse, const phVec4* position, int32_t part,
                                  void* instance, bool usesCollider) {
    const uint32_t levelIndex = FieldAt<uint16_t>(instance, 0x08);
    if (usesCollider && phLevel_GetState(phGuestPtr(g_playerManagerPtr), levelIndex) == PH_LEVEL_ACTIVE) {
        ActiveCollider(levelIndex)->ApplyImpulseNow(impulse, position);
    } else {
        phGuestVCall<14>(instance, impulse, position, part);
    }
}

/**
 * phImpactList::ApplyScaledImpulses (phSimulator_E140_2hr) @ 0x822CE140 | size: 0x1B0
 *
 * Applies a part of the impulses between an instance and others to both sides.
 */
void phImpactList::ApplyScaledImpulses(const phInst* instance, float scale) {
    for (int i = 0; i < m_count; i++) {
        const phImpact& impact = m_impacts[i];
        const uint32_t address = AddressOf(instance);
        if ((impact.m_pInst[0] != address && impact.m_pInst[1] != address) || !phAnyNonZero3(impact.m_impulse)) {
            continue;
        }
        phVec4 impulse = impact.m_impulse * scale;
        if (impact.m_isContact) {
            impulse = impulse * g_cm_frameTime;  // it is a force
        }
        for (int side = 0; side < 2; side++) {
            const bool usesCollider = impact.m_pInst[side] != m_pInst[side] || m_pCollider[side] != 0;
            alignas(16) const phVec4 signedImpulse = side == 0 ? impulse : kZero - impulse;
            phImpactList_ApplyImpulseNow(this, &signedImpulse, &impact.m_position[side], impact.m_part[side],
                                         phGuestPtr(impact.m_pInst[side]), usesCollider);
        }
    }
}

} // namespace rage
