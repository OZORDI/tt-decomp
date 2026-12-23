/**
 * ph_bound_composite_tests.cpp — tests of a composite bound: every child is
 * tested in its own space, and the best result is kept.
 *
 * A hit and an impact name the part of the composite that was touched, counted
 * as in phBoundComposite_FindPart.
 */

#include "ph_bound_layout.hpp"
#include "ph_impact_list.hpp"

#include <cfloat>

int  phBoundComposite_CountParts(const void* self);          // @ 0x8228E750
void Matrix_PostMultiply(void* matrix, void* parent);        // @ 0x820C3AD8, matrix = matrix * parent

/** Copies a hit without the three words that the tests do not write. */
static void CopyHit(phSegmentHit* hit, const phSegmentHit& source) {
    hit->m_position = source.m_position;
    hit->m_normal = source.m_normal;
    hit->m_t = source.m_t;
    hit->m_depth = source.m_depth;
    hit->m_materialId = source.m_materialId;
    hit->m_unk3C = source.m_unk3C;
    hit->m_part = source.m_part;
    hit->m_feature = source.m_feature;
    hit->m_startsOutside = source.m_startsOutside;
    hit->m_compositePart = source.m_compositePart;
}

/** Goes through the children that exist and counts the parts of nested composites. */
struct ChildWalk {
    const phBoundCompositeLayout* composite;
    int index;
    int nestedStart;  // part number of the first part inside the next nested composite

    explicit ChildWalk(const void* self)
        : composite(phLayout<phBoundCompositeLayout>(self)), index(-1), nestedStart(composite->m_childCount) {}

    bool Next() {
        if (index >= 0 && IsComposite()) {
            nestedStart += phBoundComposite_CountParts(Child());
        }
        do {
            index++;
        } while (index < composite->m_childCount && Child() == nullptr);
        return index < composite->m_childCount;
    }
    void* Child() const {
        return phGuestPtr(phGuestPtr<const uint32_t>(composite->m_pChildren)[index]);
    }
    bool IsComposite() const {
        const void* child = Child();
        return child != nullptr && phLayout<phBoundLayout>(child)->m_type == PH_BOUND_COMPOSITE;
    }
    const phMat44& Matrix() const {
        return phGuestPtr<const phMat44>(composite->m_pChildMatrices)[index];
    }
    phVec4 ToChild(const phVec4& point) const {
        return phUnrotate(Matrix(), point - Matrix().row[3]);
    }
    int PartOf(const phSegmentHit& hit) const {
        return IsComposite() ? hit.m_compositePart + nestedStart : index;
    }
};

/** The hit that is kept: which child it is from, and the part it names. */
struct KeptHit {
    phSegmentHit* hit;
    int child;
    int part;

    explicit KeptHit(phSegmentHit* target) : hit(target), child(-1), part(-1) {}

    void Keep(const ChildWalk& walk, const phSegmentHit& source) {
        CopyHit(hit, source);
        child = walk.index;
        part = walk.PartOf(source);
    }
    /** Moves the hit to the space of the composite. Returns false if there is none. */
    bool Finish(const phBoundCompositeLayout* composite) const {
        if (child == -1) {
            return false;
        }
        phSegmentHit_ToWorld(hit, &phGuestPtr<const phMat44>(composite->m_pChildMatrices)[child]);
        hit->m_compositePart = static_cast<uint16_t>(part);
        return true;
    }
};

/** Slot 18 @ 0x8228F910 | size: 0x24C. Keeps the child with the least depth. */
bool phBoundComposite_ContainsPoint(void* self, const phVec4* point, phSegmentHit* hit) {
    phSegmentHit childHit;
    phSegmentHit_Reset(&childHit);
    KeptHit kept(hit);
    float least = FLT_MAX;
    ChildWalk walk(self);
    while (walk.Next()) {
        const phVec4 local = walk.ToChild(*point);
        if (!phGuestVCall<18, bool>(walk.Child(), static_cast<const phVec4*>(&local),
                                    hit != nullptr ? &childHit : nullptr)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (childHit.m_depth < least) {
            least = childHit.m_depth;
            kept.Keep(walk, childHit);
        }
    }
    return kept.Finish(walk.composite);
}

/** Slot 19 @ 0x8228FB60 | size: 0x27C. Every hit shortens the segment for the children after it. */
bool phBoundComposite_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    phSegmentHit childHit;
    phSegmentHit_Reset(&childHit);
    KeptHit kept(hit);
    ChildWalk walk(self);
    while (walk.Next()) {
        const phSegment local = {walk.ToChild(segment->start), walk.ToChild(segment->end)};
        if (!phGuestVCall<19, bool>(walk.Child(), static_cast<const phSegment*>(&local),
                                    hit != nullptr ? &childHit : nullptr, maxT)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        maxT = childHit.m_t;
        kept.Keep(walk, childHit);
    }
    return kept.Finish(walk.composite);
}

/** Slot 20 @ 0x8228FDE0 | size: 0x3DC. Returns the number of ends that were found. */
int phBoundComposite_TestSegmentBothWays(void* self, const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                         float firstT, float lastT) {
    phSegmentHit childFirst, childLast;
    phSegmentHit_Reset(&childFirst);
    phSegmentHit_Reset(&childLast);
    KeptHit keptFirst(first);
    KeptHit keptLast(last);
    int foundFirst = 0;
    int foundLast = 0;
    ChildWalk walk(self);
    while (walk.Next()) {
        const phSegment local = {walk.ToChild(segment->start), walk.ToChild(segment->end)};
        const int count = phGuestVCall<20, int>(walk.Child(), static_cast<const phSegment*>(&local),
                                                first != nullptr ? &childFirst : nullptr,
                                                last != nullptr ? &childLast : nullptr, 2.0f, -1.0f);
        if (count <= 0) {
            continue;
        }
        if (childFirst.m_t < firstT || (childFirst.m_startsOutside != 0 && childFirst.m_t == firstT)) {
            foundFirst = 1;
            if (first != nullptr) {
                firstT = childFirst.m_t;
                keptFirst.Keep(walk, childFirst);
            }
        }
        if (count == 2 &&
            (childLast.m_t > lastT || (childLast.m_startsOutside == 0 && childLast.m_t == lastT))) {
            foundLast = 1;
            if (last != nullptr) {
                lastT = childLast.m_t;
                keptLast.Keep(walk, childLast);
            }
        }
    }
    keptFirst.Finish(walk.composite);
    keptLast.Finish(walk.composite);
    return foundLast + foundFirst;
}

/** Slot 21 @ 0x822901C0 | size: 0x264. Keeps the child with the greatest depth. */
bool phBoundComposite_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    phSegmentHit childHit;
    phSegmentHit_Reset(&childHit);
    KeptHit kept(hit);
    float deepest = -1.0f;
    ChildWalk walk(self);
    while (walk.Next()) {
        const phVec4 local = walk.ToChild(*centre);
        if (!phGuestVCall<21, bool>(walk.Child(), static_cast<const phVec4*>(&local), radius,
                                    hit != nullptr ? &childHit : nullptr)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (childHit.m_depth > deepest) {
            deepest = childHit.m_depth;
            kept.Keep(walk, childHit);
        }
    }
    return kept.Finish(walk.composite);
}

/** Slot 22 @ 0x82290428 | size: 0x2C4. Keeps the child with the greatest depth, also for the first contact. */
bool phBoundComposite_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                       float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    phSegmentHit childHit;
    phSegmentHit_Reset(&childHit);
    KeptHit kept(hit);
    float deepest = -1.0f;
    ChildWalk walk(self);
    while (walk.Next()) {
        const phVec4 localStart = walk.ToChild(*start);
        const phVec4 localTravel = phUnrotate(walk.Matrix(), *travel);
        if (!phGuestVCall<22, bool>(walk.Child(), static_cast<const phVec4*>(&localStart),
                                    static_cast<const phVec4*>(&localTravel), radius, travelLength,
                                    hit != nullptr ? &childHit : nullptr, firstContact)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (childHit.m_depth > deepest) {
            deepest = childHit.m_depth;
            kept.Keep(walk, childHit);
        }
    }
    return kept.Finish(walk.composite);
}

/** Centre of a bound in world space. */
static phVec4 WorldCentre(const phBoundLayout* bound, const phMat44& matrix) {
    return phBound_HasCentroidOffset(bound) ? phRotate(matrix, bound->m_centroidOffset) + matrix.row[3] : matrix.row[3];
}

/**
 * Slot 27 @ 0x822909F0 | size: 0x45C
 *
 * Finds the impacts of this composite, object A of the list, with object B. Each
 * child whose sphere touches that of B takes the place of A for its own pair
 * test. The object with the lower type has to be B there, so the list may have
 * to be turned around and back.
 */
bool phBoundComposite_FindImpacts(void* self, phImpactListLayout* list) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    const phBoundLayout* other = phGuestPtr<const phBoundLayout>(list->m_pBound[1]);
    const uint32_t matrixAddress = list->m_pMatrix[0];
    const int firstOfPair = list->m_firstOfPair;
    const phMat44 lastMatrix = list->m_lastMatrix[0];

    bool found = false;
    ChildWalk walk(self);
    while (walk.Next()) {
        phBoundLayout* child = phLayout<phBoundLayout>(walk.Child());
        phMat44 matrix = walk.Matrix();
        Matrix_PostMultiply(&matrix, phGuestPtr(matrixAddress));
        const phMat44& otherMatrix = *phGuestPtr<const phMat44>(list->m_pMatrix[1]);
        const phVec4 offset = WorldCentre(child, matrix) - WorldCentre(other, otherMatrix);
        const float reach = child->m_radiusAboutCentroid + other->m_radiusAboutCentroid;
        if (!(phDot3(offset, offset) < reach * reach)) {
            continue;
        }

        list->m_pBound[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(child));
        list->m_pMatrix[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&matrix));
        phMat44 childLastMatrix = phGuestPtr<const phMat44>(composite->m_pLastChildMatrices)[walk.index];
        Matrix_PostMultiply(&childLastMatrix, const_cast<phMat44*>(&lastMatrix));
        list->m_lastMatrix[0] = childLastMatrix;
        const bool isTurned = child->m_type < phGuestPtr<const phBoundLayout>(list->m_pBound[1])->m_type;
        if (isTurned) {
            phImpactList_SwapObjects(list);
        }
        const bool touches = phGuestVCall<27, bool>(phGuestPtr(list->m_pBound[0]), list);
        if (isTurned) {
            phImpactList_Reverse(list, list->m_firstOfPair);
        }
        if (!touches) {
            continue;
        }
        found = true;
        for (int i = list->m_firstOfPair; i < list->m_count; i++) {
            int32_t* part = &list->m_impacts[i].m_part[0];
            *part = walk.IsComposite() ? *part + walk.nestedStart : walk.index;
        }
        const bool isFull = phImpactList_IsFull(list);
        list->m_firstOfPair = list->m_count;
        if (isFull) {
            break;
        }
    }

    list->m_pBound[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self));
    list->m_pMatrix[0] = matrixAddress;
    list->m_lastMatrix[0] = lastMatrix;
    list->m_firstOfPair = firstOfPair;
    return found;
}
