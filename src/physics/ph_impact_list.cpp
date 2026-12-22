/**
 * ph_impact_list.cpp — the contact list filled by the bound pair tests.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_impact_list.hpp"

extern "C" uint32_t g_phCollisionFlags;        // @ 0x825C48E8
void nop_8240E6D0(const char* fmt, ...);       // @ 0x8240E6D0, prints nothing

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

/** @ 0x82411168 | size: 0xB0. Friction, restitution and the solver fields start at zero. */
void phImpact_Set(phImpactLayout* impact, uint32_t kind, int32_t elementA, int32_t elementB, float depth,
                  const phVec4* positionA, const phVec4* positionB, const phVec4* normal, uint8_t unk5C) {
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    impact->m_kind = kind;
    impact->m_element[0] = elementA;
    impact->m_element[1] = elementB;
    impact->m_depth = depth;
    impact->m_position[0] = *positionA;
    impact->m_position[1] = *positionB;
    impact->m_normal = *normal;
    impact->m_unk5C = unk5C;
    impact->m_friction = 0.0f;
    impact->m_restitution = 0.0f;
    impact->m_unk60 = zero;
    impact->m_unk70[0] = zero;
    impact->m_unk70[1] = zero;
    impact->m_unk90 = zero;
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
    impact->m_unk60 = Negate(impact->m_unk60);
    Swap(impact->m_unk70[0], impact->m_unk70[1]);
    impact->m_unk90 = Negate(impact->m_unk90);
    Swap(impact->m_pInstance[0], impact->m_pInstance[1]);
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
        impact.m_unk5C = 0;
        impact.m_unk60 = zero;
        impact.m_unk70[0] = zero;
        impact.m_unk70[1] = zero;
        impact.m_unk90 = zero;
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
    const phBoundLayout* boundA = phGuestPtr<phBoundLayout>(list->m_pBound[0]);
    const phBoundLayout* boundB = phGuestPtr<phBoundLayout>(list->m_pBound[1]);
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

/** @ 0x822946B8 | size: 0xD8. Returns true once the list is full. `unk60` may be null. */
bool phImpactList_Add(phImpactListLayout* list, const phVec4* positionA, const phVec4* positionB, const phVec4* normal,
                      float depth, uint32_t kind, int32_t elementA, int32_t elementB, const phVec4* unk60,
                      uint8_t unk5C) {
    if (list->m_count >= kMaxImpacts) {
        if (g_phCollisionFlags & 0x200) {
            nop_8240E6D0("The maximum number of impacts in the impact list was exceeded.");
        }
        return true;
    }
    phImpact_Set(&list->m_impacts[list->m_count], kind, elementA, elementB, depth, positionA, positionB, normal, unk5C);
    if (unk60 != nullptr) {
        list->m_impacts[list->m_count].m_unk60 = *unk60;
    }
    list->m_count++;
    return list->m_count == kMaxImpacts;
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
