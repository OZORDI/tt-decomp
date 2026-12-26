/**
 * ph_impact_list.cpp — the contact list filled by the bound pair tests.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_impact_list.hpp"

#include "rage/debug_log.h"
#include "physics/ph_bound_tree.hpp"

const phVec4 g_phZeroVector = {0.0f, 0.0f, 0.0f, 0.0f};


namespace {

template <class T> inline void Swap(T& a, T& b) {
    const T old = a;
    a = b;
    b = old;
}

inline phVec4 Negate(const phVec4& v) {
    return phVec4{0.0f, 0.0f, 0.0f, 0.0f} - v;
}

} // namespace

namespace rage {

/** phImpactList_GetBound @ 0x822AFFB8 | size: 0x1C */
phBound* phImpactList_GetBound(const phImpactListLayout* impacts, bool first) {
    return phGuestPtr<phBound>(first ? impacts->m_pBound[0] : impacts->m_pBound[1]);
}

}  // namespace rage

/** @ 0x82411168 | size: 0xB0. Friction, restitution and the solver fields start at zero. */
void phImpact_Set(phImpactLayout* impact, uint32_t kind, int32_t elementA, int32_t elementB, float depth,
                  const phVec4* positionA, const phVec4* positionB, const phVec4* normal, uint8_t isContact) {
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    impact->m_kind = kind;
    impact->m_element[0] = elementA;
    impact->m_element[1] = elementB;
    impact->m_depth = depth;
    impact->m_position[0] = *positionA;
    impact->m_position[1] = *positionB;
    impact->m_normal = *normal;
    impact->m_isContact = isContact;
    impact->m_friction = 0.0f;
    impact->m_restitution = 0.0f;
    impact->m_impulse = zero;
    impact->m_push[0] = zero;
    impact->m_push[1] = zero;
    impact->m_relativeVelocity = zero;
    impact->m_pInstance[0] = 0;
    impact->m_pInstance[1] = 0;
    impact->m_part[0] = 0;
    impact->m_part[1] = 0;
}

/** @ 0x82411218 | size: 0xC8. Exchanges the roles of A and B. */
void phImpact_Reverse(phImpactLayout* impact) {
    static const uint32_t kReversedKind[4] = {0, 2, 1, 3};  // @ 0x820290B8
    impact->m_kind = kReversedKind[impact->m_kind];
    Swap(impact->m_element[0], impact->m_element[1]);
    Swap(impact->m_part[0], impact->m_part[1]);
    Swap(impact->m_position[0], impact->m_position[1]);
    impact->m_normal = Negate(impact->m_normal);
    impact->m_impulse = Negate(impact->m_impulse);
    Swap(impact->m_push[0], impact->m_push[1]);
    impact->m_relativeVelocity = Negate(impact->m_relativeVelocity);
    Swap(impact->m_pInstance[0], impact->m_pInstance[1]);
}

/** @ 0x824112E0 | size: 0x130. Transforms the contact points and the normal. */
void phImpact_ToWorld(phImpactLayout* impact, const phMat44* matrix) {
    impact->m_normal = phRotate(*matrix, impact->m_normal);
    impact->m_position[0] = phTransformPoint(*matrix, impact->m_position[0]);
    impact->m_position[1] = phTransformPoint(*matrix, impact->m_position[1]);
}

/** @ 0x82294AB8 | size: 0xD4. Copies the fields one by one; +0x14 and the padding are left alone. */
void phImpact_Copy(phImpactLayout* impact, const phImpactLayout* source) {
    impact->m_kind = source->m_kind;
    impact->m_element[0] = source->m_element[0];
    impact->m_element[1] = source->m_element[1];
    impact->m_part[0] = source->m_part[0];
    impact->m_part[1] = source->m_part[1];
    impact->m_position[0] = source->m_position[0];
    impact->m_position[1] = source->m_position[1];
    impact->m_normal = source->m_normal;
    impact->m_depth = source->m_depth;
    impact->m_friction = source->m_friction;
    impact->m_restitution = source->m_restitution;
    impact->m_isContact = source->m_isContact;
    impact->m_impulse = source->m_impulse;
    impact->m_push[0] = source->m_push[0];
    impact->m_push[1] = source->m_push[1];
    impact->m_relativeVelocity = source->m_relativeVelocity;
    impact->m_pInstance[0] = source->m_pInstance[0];
    impact->m_pInstance[1] = source->m_pInstance[1];
}

/** @ 0x822943E8 | size: 0xD0. Clears every impact; the count and the object fields are not set. */
void phImpactList_Constructor(phImpactListLayout* list) {
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    for (phImpactLayout& impact : list->m_impacts) {
        impact.m_kind = PH_IMPACT_GENERAL;
        impact.m_element[0] = 0;
        impact.m_element[1] = 0;
        impact.m_position[0] = zero;
        impact.m_position[1] = zero;
        impact.m_normal = zero;
        impact.m_depth = 0.0f;
        impact.m_friction = 0.0f;
        impact.m_restitution = 0.0f;
        impact.m_isContact = 0;
        impact.m_impulse = zero;
        impact.m_push[0] = zero;
        impact.m_push[1] = zero;
        impact.m_relativeVelocity = zero;
        impact.m_pInstance[0] = 0;
        impact.m_pInstance[1] = 0;
        impact.m_part[0] = 0;
        impact.m_part[1] = 0;
    }
}

/** @ 0x822944B8 | size: 0x30. The collider of the object that `instance` is, or 0. */
uint32_t phImpactList_GetCollider(const phImpactListLayout* list, uint32_t instance) {
    if (instance == list->m_pInstance[0]) {
        return list->m_pCollider[0];
    }
    if (instance == list->m_pInstance[1]) {
        return list->m_pCollider[1];
    }
    return 0;
}

/** @ 0x82294548 | size: 0xB4. Exchanges objects A and B; the impacts are left as they are. */
void phImpactList_SwapObjects(phImpactListLayout* list) {
    Swap(list->m_pBound[0], list->m_pBound[1]);
    Swap(list->m_pMatrix[0], list->m_pMatrix[1]);
    Swap(list->m_lastMatrix[0], list->m_lastMatrix[1]);
    Swap(list->m_pCollider[0], list->m_pCollider[1]);
    Swap(list->m_pInstance[0], list->m_pInstance[1]);
}

/**
 * @ 0x82294600 | size: 0x50
 *
 * Puts the bound with the higher type number first, as the pair tests expect.
 * Returns whether the objects were exchanged.
 */
bool phImpactList_SortByBoundType(phImpactListLayout* list) {
    const phBound* boundA = phGuestPtr<phBound>(list->m_pBound[0]);
    const phBound* boundB = phGuestPtr<phBound>(list->m_pBound[1]);
    if (boundA->m_type >= boundB->m_type) {
        return false;
    }
    phImpactList_SwapObjects(list);
    return true;
}

/** @ 0x82294650 | size: 0x68. Exchanges the objects and reverses the impacts from `firstImpact` on. */
void phImpactList_Reverse(phImpactListLayout* list, int firstImpact) {
    phImpactList_SwapObjects(list);
    for (int i = firstImpact; i < list->m_count; i++) {
        phImpact_Reverse(&list->m_impacts[i]);
    }
}

/** @ 0x822946B8 | size: 0xD8. Returns true once the list is full. `impulse` may be null. */
bool phImpactList_Add(phImpactListLayout* list, const phVec4* positionA, const phVec4* positionB, const phVec4* normal,
                      float depth, uint32_t kind, int32_t elementA, int32_t elementB, const phVec4* impulse,
                      uint8_t isContact) {
    if (list->m_count >= kMaxImpacts) {
        if (g_phCollisionFlags & kReportProblems) {
            rage_DebugLog("The maximum number of impacts in the impact list was exceeded.");
        }
        return true;
    }
    phImpact_Set(&list->m_impacts[list->m_count], kind, elementA, elementB, depth, positionA, positionB, normal, isContact);
    if (impulse != nullptr) {
        list->m_impacts[list->m_count].m_impulse = *impulse;
    }
    list->m_count++;
    return list->m_count == kMaxImpacts;
}

/** @ 0x82294790 | size: 0x1C */
bool phImpactList_IsFull(const phImpactListLayout* list) {
    return list->m_count == kMaxImpacts;
}

// ── Culling ─────────────────────────────────────────────────────────────────
//
// Neighboring polygons of one surface give several contacts for the same
// touch. Two impacts conflict when neither contact point on A lies behind the
// plane of the other; the deeper one, or the one of the higher part, stays.

static const float kPlaneTolerance = 1e-6f;  // @ 0x82079B10

/** Whether the contact point of `impact` is not behind the contact plane of `plane`. */
static bool IsInFrontOf(const phImpactLayout& impact, const phImpactLayout& plane) {
    return phDot3(impact.m_position[0] - plane.m_position[0], plane.m_normal) > -kPlaneTolerance;
}

static void RemoveImpact(phImpactListLayout* list, int index) {
    list->m_count--;
    for (int i = index; i < list->m_count; i++) {
        phImpact_Copy(&list->m_impacts[i], &list->m_impacts[i + 1]);
    }
}

/**
 * @ 0x82294F78 | size: 0x11C
 *
 * If impact `index` conflicts with `candidate`, drops it, or returns false if
 * the candidate is the one to drop.
 */
bool phImpactList_ResolveConflict(phImpactListLayout* list, const phImpactLayout* candidate, int index) {
    const phImpactLayout& impact = list->m_impacts[index];
    if (!IsInFrontOf(*candidate, impact)) {
        return true;
    }
    if (!IsInFrontOf(impact, *candidate) || impact.m_part[0] > candidate->m_part[0]) {
        return false;
    }
    if (impact.m_part[0] == candidate->m_part[0] && impact.m_depth >= candidate->m_depth) {
        return false;
    }
    RemoveImpact(list, index);
    return true;
}

static bool IsCapsulePart(uint32_t compositeAddress, int part) {
    const phBoundComposite* composite = phGuestPtr<phBoundComposite>(compositeAddress);
    const uint32_t child = phGuestPtr<const uint32_t>(composite->m_pChildren)[part];
    return phGuestPtr<phBound>(child)->m_type == PH_BOUND_CAPSULE;
}

/** @ 0x82295098 | size: 0xD8. Whether the impacts touch different elements (the ends) of a capsule. */
bool phImpactList_TouchesOtherEnd(const phImpactListLayout* list, const phImpactLayout* candidate, int index) {
    const phImpactLayout& impact = list->m_impacts[index];
    const uint8_t typeA = phGuestPtr<phBound>(list->m_pBound[0])->m_type;
    const uint8_t typeB = phGuestPtr<phBound>(list->m_pBound[1])->m_type;
    if (typeA == PH_BOUND_CAPSULE && candidate->m_element[0] != impact.m_element[0]) {
        return true;
    }
    if (typeB == PH_BOUND_CAPSULE && candidate->m_element[1] != impact.m_element[1]) {
        return true;
    }
    if (typeA == PH_BOUND_COMPOSITE && candidate->m_part[0] == impact.m_part[0] &&
        IsCapsulePart(list->m_pBound[0], candidate->m_part[0]) && candidate->m_element[0] != impact.m_element[0]) {
        return true;
    }
    return typeB == PH_BOUND_COMPOSITE && candidate->m_part[1] == impact.m_part[1] &&
           IsCapsulePart(list->m_pBound[1], candidate->m_part[1]) && candidate->m_element[1] != impact.m_element[1];
}

/**
 * @ 0x82294B90 | size: 0x174
 *
 * Compares `candidate` with every impact of the pair. Returns false if it is
 * to be dropped; otherwise drops the impacts that are not behind it.
 */
bool phImpactList_Cull(phImpactListLayout* list, const phImpactLayout* candidate) {
    for (int i = list->m_firstOfPair; i < list->m_count; i++) {
        if (!phImpactList_TouchesOtherEnd(list, candidate, i) && !phImpactList_ResolveConflict(list, candidate, i)) {
            return false;
        }
    }
    for (int i = list->m_firstOfPair; i < list->m_count; i++) {
        if (!phImpactList_TouchesOtherEnd(list, candidate, i) && IsInFrontOf(list->m_impacts[i], *candidate)) {
            RemoveImpact(list, i);
            i--;
        }
    }
    return true;
}

/** @ 0x82294D08 | size: 0x270. Like phImpactList_Cull for the impacts on the candidate's side of a plane. */
bool phImpactList_CullSameSide(phImpactListLayout* list, const phImpactLayout* candidate, const phVec4* planePoint,
                               const phVec4* planeNormal) {
    const float side = phDot3(candidate->m_position[0] - *planePoint, *planeNormal);
    for (int i = list->m_firstOfPair; i < list->m_count; i++) {
        const float otherSide = phDot3(list->m_impacts[i].m_position[0] - *planePoint, *planeNormal);
        if (!(otherSide * side <= 0.0f) && !phImpactList_ResolveConflict(list, candidate, i)) {
            return false;
        }
    }
    for (int i = list->m_firstOfPair; i < list->m_count; i++) {
        const float otherSide = phDot3(list->m_impacts[i].m_position[0] - *planePoint, *planeNormal);
        if (!(otherSide * side <= 0.0f) && IsInFrontOf(list->m_impacts[i], *candidate)) {
            RemoveImpact(list, i);
            i--;
        }
    }
    return true;
}

/**
 * @ 0x822947B0 | size: 0x304
 *
 * Adds an impact unless it repeats or conflicts with one of the same pair. With
 * `toWorld` the impact and the plane are given in the local space of object A.
 * A repeated impact is ignored for part 0 and replaces the old one for part 1.
 * Returns true once the list is full.
 */
bool phImpactList_AddCulled(phImpactListLayout* list, int partA, int cull, const phVec4* positionA,
                            const phVec4* positionB, const phVec4* normal, float depth, uint32_t kind, int32_t elementA,
                            int32_t elementB, uint8_t toWorld, const phVec4* planePoint, const phVec4* planeNormal) {
    if (list->m_count >= kMaxImpacts) {
        if (g_phCollisionFlags & kReportProblems) {
            rage_DebugLog("The maximum number of impacts in the impact list was exceeded.");
        }
        return false;
    }

    phImpactLayout* impact = &list->m_impacts[list->m_count];
    phImpact_Set(impact, kind, elementA, elementB, depth, positionA, positionB, normal, 0);
    impact->m_part[0] = partA;

    int repeated = -1;
    for (int i = list->m_firstOfPair; i < list->m_count; i++) {
        const phImpactLayout& other = list->m_impacts[i];
        if (impact->m_kind == other.m_kind && impact->m_element[0] == other.m_element[0] &&
            impact->m_element[1] == other.m_element[1]) {
            repeated = i;
            break;
        }
    }
    if (partA == 0 && repeated >= 0) {
        return false;
    }

    phVec4 point = *planePoint;
    phVec4 direction = *planeNormal;
    if (toWorld) {
        const phMat44* matrix = phGuestPtr<phMat44>(list->m_pMatrix[0]);
        phImpact_ToWorld(impact, matrix);
        if (list->m_count > 0 && cull == PH_CULL_SAME_SIDE) {
            point = phTransformPoint(*matrix, point);
            direction = phRotate(*matrix, direction);
        }
    }
    if (partA == 1 && repeated >= 0) {
        phImpact_Copy(&list->m_impacts[repeated], impact);
        return false;
    }

    if (list->m_count > 0) {
        if (cull == PH_CULL_ALL && !phImpactList_Cull(list, impact)) {
            return false;
        }
        if (cull == PH_CULL_SAME_SIDE && !phImpactList_CullSameSide(list, impact, &point, &direction)) {
            return false;
        }
    }
    phImpactLayout* end = &list->m_impacts[list->m_count];
    if (end != impact) {
        phImpact_Copy(end, impact);
    }
    list->m_count++;
    return list->m_count == kMaxImpacts;
}

/**
 * @ 0x82295170 | size: 0x25C
 *
 * Once one impact of the pair is deep enough that `direction` leads out of it
 * (1.5 * normal . direction > depth), drops the impacts that face away from
 * both it and `direction`.
 */
void phImpactList_CullBackFacing(phImpactListLayout* list, const phVec4* direction) {
    if (list->m_count - list->m_firstOfPair < 2) {
        return;
    }
    int key = list->m_firstOfPair;
    while (key < list->m_count &&
           !(phDot3(list->m_impacts[key].m_normal, *direction) * 1.5f > list->m_impacts[key].m_depth)) {
        key++;
    }
    if (key >= list->m_count) {
        return;
    }
    const phVec4* keyNormal = &list->m_impacts[key].m_normal;

    // The first impact to drop, if there is one before the key.
    int kept = list->m_firstOfPair;
    while (kept < key && !(phDot3(*keyNormal, list->m_impacts[kept].m_normal) < -kPlaneTolerance &&
                           phDot3(list->m_impacts[kept].m_normal, *direction) < 0.0f)) {
        kept++;
    }
    if (kept < key) {
        for (int i = kept + 1; i < key; i++) {
            if (phDot3(*keyNormal, list->m_impacts[i].m_normal) >= -kPlaneTolerance) {
                phImpact_Copy(&list->m_impacts[kept], &list->m_impacts[i]);
                kept = i;  // not kept + 1: with two impacts to drop here, the second one stays
            }
        }
        phImpact_Copy(&list->m_impacts[kept], &list->m_impacts[key]);
    }
    kept++;

    // From here on the key may have been overwritten; the original reads its old place too.
    for (int i = key + 1; i < list->m_count; i++) {
        const phVec4& normal = list->m_impacts[i].m_normal;
        if (phDot3(normal, *direction) > 0.0f || phDot3(normal, *keyNormal) >= -kPlaneTolerance) {
            if (kept != i) {
                phImpact_Copy(&list->m_impacts[kept], &list->m_impacts[i]);
            }
            kept++;
        }
    }
    list->m_count = kept;
}

/**
 * @ 0x822953D0 | size: 0xA4
 *
 * How far object B moved during the step, seen from the turning object A but
 * in world axes. `separation` is B's position minus A's.
 */
void phImpactList_RelativeTravel(const phMat44* matrix, const phMat44* lastMatrix, const phVec4* otherLastPosition,
                                 const phVec4* separation, phVec4* outTravel) {
    const phVec4 local = phUnrotate(*lastMatrix, lastMatrix->row[3] - *otherLastPosition);
    *outTravel = phRotate(*matrix, local) + *separation;
}

/** @ 0x8228DDB0 | size: 0xD0 */
void phSegmentHit_ToWorld(phSegmentHit* hit, const phMat44* matrix) {
    hit->m_position = phTransformPoint(*matrix, hit->m_position);
    hit->m_normal = phRotate(*matrix, hit->m_normal);
}
