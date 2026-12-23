/**
 * ph_level_tests.cpp — rage::phLevelNew: tests of points, segments, spheres,
 * capsules and instances against the level.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each visits the instances near the shape and calls a slot of their bounds.
 * The bounds work in their own space; the final hit is taken to world space.
 */

#include "ph_level.hpp"

#include "ph_world.hpp"

#include "game/ball/pong_ball_internal.hpp"

#include <float.h>
#include <math.h>

struct phImpactListLayout;
void phImpactList_Constructor(phImpactListLayout* list);              // @ 0x822943E8
void phImpactList_SwapObjects(phImpactListLayout* list);              // @ 0x82294548
struct phSegmentHit;
void phSegmentHit_ToWorld(phSegmentHit* hit, const phMat44* matrix);  // @ 0x8228DDB0

namespace rage {

namespace {

const float kNoHitT = 2.0f;             // behind the end of a segment
const float kShallowestHit = -0.1f;     // depth; spheres and capsules hit a little before they touch

/** Argument of bound slot 25. */
struct phLevelSegmentBatch {
    int32_t  m_segmentCount;      // +0x00
    uint32_t m_pSegments;         // +0x04 — phSegment*[]
    uint8_t  _pad08[8];
    phVec4   m_boundCentre;       // +0x10
    phVec4   m_centre;            // +0x20 — of the sphere around all segments
    phMat44  m_box;               // +0x30
    float    m_radius;            // +0x70
    uint32_t m_pMatrix;           // +0x74 — of the instance
    uint32_t m_pHits;             // +0x78 — phLevelHit*[]
    int32_t  m_hitCount;          // +0x7C
    uint32_t m_pHitIndices;       // +0x80 — uint16_t[], segment of each hit
};
PH_CHECK_OFFSET(phLevelSegmentBatch, m_box, 0x30);
PH_CHECK_OFFSET(phLevelSegmentBatch, m_pMatrix, 0x74);
PH_CHECK_OFFSET(phLevelSegmentBatch, m_pHitIndices, 0x80);

/** World to local through an orthonormal matrix. The original leaves other values in the w lanes. */
phVec4 DirectionToLocal(const phMat44* matrix, const phVec4& v) {
    return {phDot3(matrix->row[0], v), phDot3(matrix->row[1], v), phDot3(matrix->row[2], v), 0.0f};
}
phVec4 PointToLocal(const phInst* instance, const phVec4& point) {
    const phMat44* matrix = phLevel_GetMatrix(instance);
    return DirectionToLocal(matrix, point - matrix->row[3]);
}

void ClearHit(phLevelHit* hit) {
    hit->m_pInstance = 0;
    hit->m_position = {0.0f, 0.0f, 0.0f, 0.0f};
    hit->m_normal = {0.0f, 0.0f, 0.0f, 0.0f};
    hit->m_t = 0.0f;
    hit->m_depth = 0.0f;
    hit->m_material = 0;
    hit->m_unk3C = -1;
    hit->m_element = 0xFFFF;
    hit->m_elementKind = 0;
    hit->m_unk44 = 0;
    hit->m_part = 0;
}

void CopyHit(phLevelHit* hit, const phLevelHit& source, const phInst* instance) {
    hit->m_position = source.m_position;
    hit->m_normal = source.m_normal;
    hit->m_t = source.m_t;
    hit->m_depth = source.m_depth;
    hit->m_material = source.m_material;
    hit->m_unk3C = source.m_unk3C;
    hit->m_element = source.m_element;
    hit->m_elementKind = source.m_elementKind;
    hit->m_unk44 = source.m_unk44;
    hit->m_part = source.m_part;
    hit->m_pInstance = AddressOf(instance);
}

/** False if nothing was hit. */
bool HitToWorld(phLevelHit* hit) {
    if (hit == nullptr || hit->m_pInstance == 0) {
        return false;
    }
    phSegmentHit_ToWorld(reinterpret_cast<phSegmentHit*>(hit), phLevel_GetMatrix(phGuestPtr<const phInst>(hit->m_pInstance)));
    return true;
}

/** Calls `test` with each instance the iterator accepts, except `ignored`, until it gives true. */
template <class Test> bool ForEachInstance(phLevelNew* level, phLevelIterator* iterator, const phInst* ignored, Test test) {
    for (uint16_t node = level->FirstNode(iterator); node != kNoLevelIndex; node = level->NextNode(iterator)) {
        for (uint32_t i = level->Node(node)->m_firstInstance; i != kNoLevelIndex; i = level->Entry(i)->m_next) {
            const phInst* instance = phGuestPtr<const phInst>(level->Entry(i)->m_pInstance);
            if (instance != ignored && ((1u << level->State(i)) & iterator->m_stateFlags) != 0 &&
                iterator->AcceptsInstance(instance) && test(instance)) {
                return true;
            }
        }
    }
    return false;
}

uint16_t FirstNearInstance(phLevelNew* level, phLevelIterator* iterator) {
    return static_cast<uint16_t>(phGuestVCall<28, uint32_t>(level, iterator));
}
uint16_t NextNearInstance(phLevelNew* level, phLevelIterator* iterator) {
    return static_cast<uint16_t>(phGuestVCall<29, uint32_t>(level, iterator));
}

} // namespace

/** phLevelNew::TestPoint (phLevelNew_vfn_21) @ 0x822C85F0 | size: 0x290 — finds the bound in which it lies least deep */
bool phLevelNew::TestPoint(const phVec4* point, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                           uint32_t includeFlags, uint8_t stateFlags) {
    if (hit != nullptr) {
        hit->m_pInstance = 0;
        hit->m_depth = FLT_MAX;
    }
    phLevelHit found;
    ClearHit(&found);
    phLevelIterator iterator;
    iterator.m_start = *point;
    iterator.m_shape = PH_LEVEL_POINT;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    for (uint16_t i = FirstNearInstance(this, &iterator); i != kNoLevelIndex; i = NextNearInstance(this, &iterator)) {
        const phInst* instance = phGuestPtr<const phInst>(Entry(i)->m_pInstance);
        if (instance == ignored) {
            continue;
        }
        alignas(16) const phVec4 local = PointToLocal(instance, *point);
        if (!phGuestVCall<18, bool>(phLevel_GetBound(instance), &local, hit != nullptr ? &found : nullptr)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (found.m_depth < hit->m_depth) {
            CopyHit(hit, found, instance);
        }
    }
    return HitToWorld(hit);
}

/** phLevelNew::TestSegment (phLevelNew_vfn_22) @ 0x822C76E8 | size: 0x350 — finds the first hit */
bool phLevelNew::TestSegment(const phSegment* segment, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                             uint32_t includeFlags, uint8_t stateFlags) {
    if (hit != nullptr) {
        hit->m_t = kNoHitT;
        hit->m_pInstance = 0;
    }
    phLevelHit found;
    ClearHit(&found);
    const phVec4 delta = segment->end - segment->start;
    phLevelIterator iterator;
    iterator.m_start = segment->start;
    iterator.m_end = segment->end;
    iterator.m_shape = PH_LEVEL_SEGMENT;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    const bool isHit = ForEachInstance(this, &iterator, ignored, [&](const phInst* instance) {
        alignas(16) const phSegment local = {PointToLocal(instance, segment->start), PointToLocal(instance, segment->end)};
        if (!phGuestVCall<19, bool>(phLevel_GetBound(instance), &local, hit != nullptr ? &found : nullptr,
                                    hit != nullptr ? hit->m_t : kNoHitT)) {
            return false;
        }
        if (hit == nullptr) {
            return true;
        }
        CopyHit(hit, found, instance);
        // What is behind the hit does not matter any more.
        iterator.m_start = segment->start;
        iterator.m_end = segment->start + delta * found.m_t;
        iterator.m_shape = PH_LEVEL_SEGMENT;
        return false;
    });
    return isHit || HitToWorld(hit);
}

/**
 * phLevelNew::TestSegmentBothWays (phLevelNew_vfn_23) @ 0x822C7A38 | size: 0x440
 *
 * Finds the first place where the segment enters a bound and the last one where
 * it leaves one. Returns the number of hits that were found.
 */
int phLevelNew::TestSegmentBothWays(const phSegment* segment, phLevelHit* enter, phLevelHit* exit, const phInst* ignored,
                                    uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags) {
    const float kNoExitT = -1.0f;
    if (enter != nullptr) {
        enter->m_t = kNoHitT;
        enter->m_pInstance = 0;
    }
    if (exit != nullptr) {
        exit->m_t = kNoExitT;
        exit->m_pInstance = 0;
    }
    phLevelHit foundEnter;
    phLevelHit foundExit;
    ClearHit(&foundEnter);
    ClearHit(&foundExit);
    phLevelIterator iterator;
    iterator.m_start = segment->start;
    iterator.m_end = segment->end;
    iterator.m_shape = PH_LEVEL_SEGMENT;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    const bool isHit = ForEachInstance(this, &iterator, ignored, [&](const phInst* instance) {
        alignas(16) const phSegment local = {PointToLocal(instance, segment->start), PointToLocal(instance, segment->end)};
        if (phGuestVCall<20, int>(phLevel_GetBound(instance), &local, enter != nullptr ? &foundEnter : nullptr,
                                  exit != nullptr ? &foundExit : nullptr, enter != nullptr ? enter->m_t : kNoHitT,
                                  exit != nullptr ? exit->m_t : kNoExitT) == 0) {
            return false;
        }
        if (enter != nullptr) {
            CopyHit(enter, foundEnter, instance);
        }
        if (exit != nullptr) {
            CopyHit(exit, foundExit, instance);
        }
        return enter == nullptr && exit == nullptr;
    });
    if (isHit) {
        return 1;
    }
    const int enterCount = HitToWorld(enter) ? 1 : 0;
    return enterCount + (HitToWorld(exit) ? 1 : 0);
}

/**
 * phLevelNew::TestSegments (phLevelNew_vfn_24) @ 0x822C7E78 | size: 0x440
 *
 * Tests up to 64 segments that lie in a sphere, and in a box with the axes and
 * the size `box`. An entry of `hits` may be null.
 */
bool phLevelNew::TestSegments(int count, const uint32_t* segments, const phVec4* centre, float radius, const phMat44* box,
                              uint32_t* hits, const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                              uint8_t stateFlags) {
    alignas(16) phLevelSegmentBatch batch;
    uint16_t hitIndices[64];
    batch.m_segmentCount = count;
    batch.m_pSegments = AddressOf(segments);
    batch.m_boundCentre = {0.0f, 0.0f, 0.0f, 0.0f};
    batch.m_centre = *centre;
    batch.m_box = *box;
    batch.m_radius = radius;
    batch.m_pMatrix = 0;
    batch.m_pHits = AddressOf(hits);
    batch.m_hitCount = 0;
    batch.m_pHitIndices = AddressOf(hitIndices);

    phLevelIterator iterator;
    iterator.m_start = *centre;
    iterator.m_radius = radius;
    iterator.m_shape = PH_LEVEL_SPHERE;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    for (int i = 0; i < count; i++) {  // without a test of `hits`
        if (phLevelHit* hit = phGuestPtr<phLevelHit>(hits[i])) {
            hit->m_pInstance = 0;
            hit->m_t = kNoHitT;
        }
    }

    bool isHit = false;
    for (uint16_t node = FirstNode(&iterator); node != kNoLevelIndex; node = NextNode(&iterator)) {
        for (uint32_t i = Node(node)->m_firstInstance; i != kNoLevelIndex; i = Entry(i)->m_next) {
            const phInst* instance = phGuestPtr<const phInst>(Entry(i)->m_pInstance);
            const phArchetype* archetype = phLevel_GetArchetype(instance);
            if (instance == ignored || ((1u << State(i)) & stateFlags) == 0 || (archetype->m_typeFlags & typeFlags) == 0 ||
                (archetype->m_includeFlags & includeFlags) == 0) {
                continue;
            }
            phBoundLayout* bound = phLevel_GetBound(instance);
            const phVec4 boundCentre = phLevel_GetCentre(instance);
            const phVec4 offset = *centre - boundCentre;
            const float distance = bound->m_radiusAboutCentroid + radius;
            if (!(phDot3(offset, offset) < distance * distance)) {
                continue;
            }
            batch.m_boundCentre = boundCentre;
            batch.m_pMatrix = AddressOf(phLevel_GetMatrix(instance));
            if (!phGuestVCall<25, bool>(bound, &batch)) {
                continue;
            }
            for (int hitNumber = 0; hitNumber < batch.m_hitCount; hitNumber++) {
                isHit = true;
                if (hits != nullptr && hits[hitIndices[hitNumber]] != 0) {
                    phGuestPtr<phLevelHit>(hits[hitIndices[hitNumber]])->m_pInstance = AddressOf(instance);
                }
            }
        }
    }
    if (hits != nullptr) {
        for (int i = 0; i < count; i++) {
            HitToWorld(phGuestPtr<phLevelHit>(hits[i]));
        }
    }
    return isHit;
}

/** phLevelNew::TestSphere (phLevelNew_vfn_25) @ 0x822C8880 | size: 0x2D0 — finds the deepest hit */
bool phLevelNew::TestSphere(const phVec4* centre, float radius, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                            uint32_t includeFlags, uint8_t stateFlags) {
    if (hit != nullptr) {
        hit->m_pInstance = 0;
        hit->m_depth = kShallowestHit;
    }
    phLevelHit found;
    ClearHit(&found);
    phLevelIterator iterator;
    iterator.m_start = *centre;
    iterator.m_radius = radius;
    iterator.m_shape = PH_LEVEL_SPHERE;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    const bool isHit = ForEachInstance(this, &iterator, ignored, [&](const phInst* instance) {
        alignas(16) const phVec4 local = PointToLocal(instance, *centre);
        if (!phGuestVCall<21, bool>(phLevel_GetBound(instance), &local, radius, hit != nullptr ? &found : nullptr)) {
            return false;
        }
        if (hit == nullptr) {
            return true;
        }
        if (found.m_depth > hit->m_depth) {
            CopyHit(hit, found, instance);
            // Only what comes nearer to the centre can be deeper.
            iterator.m_start = *centre;
            iterator.m_radius = radius - found.m_depth;
            iterator.m_shape = PH_LEVEL_SPHERE;
        }
        return false;
    });
    return isHit || HitToWorld(hit);
}

/** phLevelNew::TestCapsule (phLevelNew_vfn_26) @ 0x822C5030 | size: 0xA4 — the points are passed in v1 and v2 */
bool phLevelNew::TestCapsule(const phVec4* start, const phVec4* end, float radius, phLevelHit* hit, const phInst* ignored,
                             uint32_t typeFlags, uint32_t includeFlags, uint8_t stateFlags, uint8_t boundFlag) {
    alignas(16) const phVec4 direction = *end - *start;
    return FindDeepestCapsuleHit(start, &direction, sqrtf(phDot3(direction, direction)), radius, hit, ignored, typeFlags,
                                 includeFlags, stateFlags, boundFlag);
}

/**
 * phLevelNew::FindDeepestCapsuleHit (phBoundComposite_82B8_fw) @ 0x822C82B8 | size: 0x338
 *
 * `start` and `direction` are passed in v1 and v2. The bounds get the direction
 * as it is, the iterator a unit vector.
 */
bool phLevelNew::FindDeepestCapsuleHit(const phVec4* start, const phVec4* direction, float length, float radius,
                                       phLevelHit* hit, const phInst* ignored, uint32_t typeFlags, uint32_t includeFlags,
                                       uint8_t stateFlags, uint8_t boundFlag) {
    if (hit != nullptr) {
        hit->m_pInstance = 0;
        hit->m_depth = kShallowestHit;
        hit->m_t = kNoHitT;
    }
    phLevelHit found;
    ClearHit(&found);
    phLevelIterator iterator;
    iterator.m_start = *start;
    iterator.m_direction = phNormalize3(*direction);
    iterator.m_length = length;
    iterator.m_capsuleRadius = radius;
    iterator.m_shape = PH_LEVEL_CAPSULE;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    for (uint16_t i = FirstNearInstance(this, &iterator); i != kNoLevelIndex; i = NextNearInstance(this, &iterator)) {
        const phInst* instance = phGuestPtr<const phInst>(Entry(i)->m_pInstance);
        if (instance == ignored) {
            continue;
        }
        alignas(16) const phVec4 localStart = PointToLocal(instance, *start);
        alignas(16) const phVec4 localDirection = DirectionToLocal(phLevel_GetMatrix(instance), *direction);
        if (!phGuestVCall<22, bool>(phLevel_GetBound(instance), &localStart, &localDirection, radius, length,
                                    hit != nullptr ? &found : nullptr, boundFlag)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (found.m_depth > hit->m_depth) {
            CopyHit(hit, found, instance);
        }
    }
    return HitToWorld(hit);
}

/**
 * phLevelNew::TestInstance (phLevelNew_vfn_27) @ 0x822C8B50 | size: 0x41C
 *
 * Finds the deepest impact of an instance with the level. The hit names the
 * other instance; its position is in world space. The caller sets its m_pInstance to 0. The
 * original also reads that field if `hit` is null and nothing was hit.
 */
bool phLevelNew::TestInstance(phInst* instance, phLevelHit* hit, const phInst* ignored, uint32_t typeFlags,
                              uint32_t includeFlags, uint8_t stateFlags) {
    if (hit != nullptr) {
        hit->m_depth = 0.0f;
    }
    phBoundLayout* bound = phLevel_GetBound(instance);
    const phVec4 centre = phLevel_GetCentre(instance);

    alignas(16) phImpactList impacts;
    pongImpactList* const pongImpacts = reinterpret_cast<pongImpactList*>(&impacts);
    phImpactListLayout* const impactLayout = reinterpret_cast<phImpactListLayout*>(&impacts);
    pongImpacts->Clear();
    phImpactList_Constructor(impactLayout);

    phLevelIterator iterator;
    iterator.m_start = centre;
    iterator.m_radius = bound->m_radiusAboutCentroid;
    iterator.m_shape = PH_LEVEL_SPHERE;
    iterator.SetFilter(typeFlags, includeFlags, stateFlags);

    for (uint16_t i = FirstNearInstance(this, &iterator); i != kNoLevelIndex; i = NextNearInstance(this, &iterator)) {
        phInst* other = phGuestPtr<phInst>(Entry(i)->m_pInstance);
        if (other == instance || other == ignored) {
            continue;
        }
        pongImpacts->Clear();
        phInst* const objects[2] = {instance, other};
        for (int side = 0; side < 2; side++) {
            impacts.m_lastMatrix[side] = *phGuestVCall<2, const phMat44*>(objects[side]);
            impacts.m_pCollider[side] = 0;
            impacts.m_pInst[side] = AddressOf(objects[side]);
            impacts.m_pBound[side] = AddressOf(phLevel_GetBound(objects[side]));
            impacts.m_pMatrix[side] = AddressOf(phLevel_GetMatrix(objects[side]));
        }
        if (bound->m_type < phLevel_GetBound(other)->m_type) {
            phImpactList_SwapObjects(impactLayout);
        }
        if (!phGuestVCall<27, bool>(phGuestPtr(impacts.m_pBound[0]), &impacts)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        const int count = impacts.m_count;
        for (int impactIndex = 0; impactIndex < count; impactIndex++) {
            const phImpact& impact = impacts.m_impacts[impactIndex];
            if (!(impact.m_depth > hit->m_depth)) {
                continue;
            }
            // The sides can have been swapped above.
            const bool isFirst = impacts.LastInst(0) == AddressOf(other);
            const int side = isFirst ? 0 : 1;
            if (impact.m_kind == 0) {
                hit->m_elementKind = 1;
            } else if (impact.m_kind == 1) {
                hit->m_elementKind = isFirst ? 0 : 2;
            } else {
                hit->m_elementKind = isFirst ? 2 : 0;
            }
            hit->m_t = 0.0f;
            hit->m_unk44 = 1;
            hit->m_material = 0;
            hit->m_unk3C = -1;
            hit->m_pInstance = AddressOf(other);
            hit->m_position = impact.m_position[1 - side];
            hit->m_normal = isFirst ? phVec4{0.0f, 0.0f, 0.0f, 0.0f} - impact.m_normal : impact.m_normal;
            hit->m_element = static_cast<uint16_t>(impact.m_element[side]);
            hit->m_part = static_cast<uint8_t>(impact.m_part[side]);
            hit->m_depth = impact.m_depth;
        }
    }
    return hit->m_pInstance != 0;
}

} // namespace rage
