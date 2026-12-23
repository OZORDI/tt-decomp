/**
 * ph_level_iterator.cpp — rage::phLevelNew: visiting the instances near a shape.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The iterator goes down into the nodes of the octree that the shape can touch
 * and gives their instances whose bounding sphere touches it.
 */

#include "ph_level.hpp"

#include <math.h>

void phBound_GetWorldCentroid(const void* thisPtr, const phMat44* matrix, phVec4* outCentroid);      // @ 0x8228D1D0
uint8_t phBound_SegmentHitsSphere(const phVec4* centre, float radius, const phSegment* segment);     // @ 0x8228D6B0

namespace rage {

namespace {

const float kSqrt2 = 1.41421366f;
const float kSqrt3 = 1.73205078f;

/** The node has an instance with a wanted state and the shape can touch it. */
bool CanVisit(const phLevelIterator* iterator, const phLevelNode* node) {
    return (node->m_stateFlags & iterator->m_stateFlags) != 0 && phLevelIterator_AcceptsNode(node, iterator);
}

} // namespace

/** phBox_TouchesSegment (phLevelNew_E648_wrh) @ 0x8223E648 | size: 0x130 — separating axes; NaN gives true */
bool phBox_TouchesSegment(const phVec4* start, const phVec4* end, const phVec4* halfSize) {
    alignas(16) const phVec4 middle = (*end + *start) * 0.5f;
    alignas(16) const phVec4 half = (*end - *start) * 0.5f;
    const float boxX = halfSize->x + 1e-6f;
    const float boxY = halfSize->y + 1e-6f;
    const float boxZ = halfSize->z + 1e-6f;
    const float halfX = fabsf(half.x);
    const float halfY = fabsf(half.y);
    const float halfZ = fabsf(half.z);
    if (fabsf(middle.x) > halfX + boxX || fabsf(middle.y) > halfY + boxY || fabsf(middle.z) > halfZ + boxZ) {
        return false;
    }
    const phVec4 cross = phCross3(half, middle);
    return !(fabsf(cross.x) > boxZ * halfY + halfZ * boxY || fabsf(cross.y) > halfZ * boxX + boxZ * halfX ||
             fabsf(cross.z) > halfY * boxX + boxY * halfX);
}

/** phLevelNode::Contains (phLevelNew_4E30) @ 0x822C4E30 | size: 0x84 — the point is passed in v1; NaN gives true */
bool phLevelNode::Contains(const phVec4* point) const {
    return !(m_centre.x - m_halfWidth >= point->x || m_centre.x + m_halfWidth < point->x ||
             m_centre.y - m_halfWidth >= point->y || m_centre.y + m_halfWidth < point->y ||
             m_centre.z - m_halfWidth >= point->z || m_centre.z + m_halfWidth < point->z);
}

/**
 * phLevelNode::TouchesSegment (phLevelNew_4EB8_wrh) @ 0x822C4EB8 | size: 0x174
 *
 * With the cube grown by the largest radius of its instances. The points are
 * passed in v1 and v2.
 */
bool phLevelNode::TouchesSegment(const phVec4* start, const phVec4* end) const {
    const float half = m_halfWidth + m_largestRadius;
    const float startOf[3] = {start->x, start->y, start->z};
    const float endOf[3] = {end->x, end->y, end->z};
    const float centreOf[3] = {m_centre.x, m_centre.y, m_centre.z};
    for (int axis = 0; axis < 3; axis++) {
        const float difference = startOf[axis] - endOf[axis];
        if (phSelect(difference, endOf[axis], startOf[axis]) >= centreOf[axis] + half ||
            phSelect(difference, startOf[axis], endOf[axis]) <= centreOf[axis] - half) {
            return false;
        }
    }
    alignas(16) const phVec4 delta = *end - *start;
    alignas(16) const phVec4 offset = *start - m_centre;
    const phVec4 cross = phCross3(offset, delta);
    return !(fabsf(cross.x) > (fabsf(delta.y) + fabsf(delta.z)) * half ||
             fabsf(cross.y) > (fabsf(delta.x) + fabsf(delta.z)) * half ||
             fabsf(cross.z) > (fabsf(delta.x) + fabsf(delta.y)) * half);
}

/**
 * phLevelIterator_AcceptsNode (phLevelNew_73E8) @ 0x822C73E8 | size: 0x300
 *
 * The cube of the node is grown by the largest radius of its instances, except
 * for a point.
 */
bool phLevelIterator_AcceptsNode(const phLevelNode* node, const phLevelIterator* iterator) {
    const float reach = node->m_halfWidth + node->m_largestRadius;
    alignas(16) const phVec4 offset = iterator->m_start - node->m_centre;
    switch (iterator->m_shape) {
    case PH_LEVEL_SPHERE: {
        const float cornerDistance = reach * kSqrt3 + iterator->m_radius;
        if (phDot3(offset, offset) >= cornerDistance * cornerDistance) {
            return false;
        }
        const float distance = reach + iterator->m_radius;
        return fabsf(offset.x) < distance && fabsf(offset.y) < distance && fabsf(offset.z) < distance;
    }
    case PH_LEVEL_SEGMENT:
        return node->TouchesSegment(&iterator->m_start, &iterator->m_end);
    case PH_LEVEL_CYLINDER: {
        const float cornerDistance = reach * kSqrt2 + iterator->m_radius;
        if (offset.x * offset.x + offset.z * offset.z >= cornerDistance * cornerDistance) {
            return false;
        }
        const float distance = reach + iterator->m_radius;
        return fabsf(offset.x) < distance && fabsf(offset.z) < distance;
    }
    case PH_LEVEL_CAPSULE: {
        alignas(16) const phVec4 start = offset;
        alignas(16) const phVec4 end = offset + iterator->m_direction * iterator->m_length;
        alignas(16) const phVec4 halfSize = phSplat(reach + iterator->m_capsuleRadius);
        return phBox_TouchesSegment(&start, &end, &halfSize);
    }
    case PH_LEVEL_POINT:
        return node->Contains(&iterator->m_start);
    default:
        return true;
    }
}

/** phLevelIterator::AcceptsInstance (phLevelNew_E3D0) @ 0x822DE3D0 | size: 0x3F0 */
bool phLevelIterator::AcceptsInstance(const phInst* instance) const {
    const phArchetype* archetype = phLevel_GetArchetype(instance);
    if ((archetype->m_typeFlags & m_typeFlags) == 0 || (archetype->m_includeFlags & m_includeFlags) == 0) {
        return false;
    }
    if (m_shape < PH_LEVEL_SPHERE || m_shape > PH_LEVEL_POINT) {
        return true;
    }
    const phBoundLayout* bound = phLevel_GetBound(instance);
    const float boundRadius = bound->m_radiusAboutCentroid;
    alignas(16) phVec4 centre;
    phBound_GetWorldCentroid(bound, phLevel_GetMatrix(instance), &centre);

    switch (m_shape) {
    case PH_LEVEL_SPHERE: {
        alignas(16) const phVec4 offset = m_start - centre;
        const float distance = m_radius + boundRadius;
        return phDot3(offset, offset) < distance * distance;
    }
    case PH_LEVEL_SEGMENT:
        // The original contains the code of this function.
        return phBound_SegmentHitsSphere(&centre, boundRadius, reinterpret_cast<const phSegment*>(&m_start)) != 0;
    case PH_LEVEL_CYLINDER: {
        const float x = m_start.x - centre.x;
        const float z = m_start.z - centre.z;
        const float distance = m_radius + boundRadius;
        return x * x + z * z < distance * distance;
    }
    case PH_LEVEL_CAPSULE: {
        float along = phDot3(centre - m_start, m_direction);
        if (along <= 0.0f) {
            along = 0.0f;
        } else if (along >= m_length) {
            along = m_length;
        }
        alignas(16) const phVec4 offset = m_start + m_direction * along - centre;
        const float distance = m_capsuleRadius + boundRadius;
        return phDot3(offset, offset) < distance * distance;
    }
    default: {  // PH_LEVEL_POINT
        alignas(16) const phVec4 offset = m_start - centre;
        return phDot3(offset, offset) < boundRadius * boundRadius;
    }
    }
}

/** phLevelNew::FirstNode (phLevelNew_6F60) @ 0x822C6F60 | size: 0xA8 — the first node that has instances */
uint16_t phLevelNew::FirstNode(phLevelIterator* iterator) const {
    const phLevelNode* root = Node(0);
    if (!CanVisit(iterator, root)) {
        iterator->m_depth = -1;
        return kNoLevelIndex;
    }
    iterator->m_depth = 0;
    iterator->m_nodes[0] = 0;
    return root->m_instanceCount != 0 ? 0 : NextNode(iterator);
}

/** phLevelNew::NextNode (phLevelNew_7008) @ 0x822C7008 | size: 0x150 */
uint16_t phLevelNew::NextNode(phLevelIterator* iterator) const {
    const phLevelNode* node = Node(iterator->m_nodes[iterator->m_depth]);
    int octant = 0;
    for (;;) {
        if (node->m_childCount != 0) {
            while (octant < 8) {
                const uint16_t child = node->m_children[octant];
                if (child == kNoLevelIndex || !CanVisit(iterator, Node(child))) {
                    octant++;
                    continue;
                }
                iterator->m_octants[iterator->m_depth] = static_cast<uint8_t>(octant);
                iterator->m_depth++;
                iterator->m_nodes[iterator->m_depth] = child;
                node = Node(child);
                if (node->m_instanceCount != 0) {
                    return child;
                }
                octant = 0;
            }
        }
        do {
            iterator->m_depth--;
            if (iterator->m_depth == -1) {
                return kNoLevelIndex;
            }
            node = Node(iterator->m_nodes[iterator->m_depth]);
            octant = iterator->m_octants[iterator->m_depth] + 1;
        } while (octant == 8);
    }
}

/** phLevelNew::NextInstance (phLevelNew_7158) @ 0x822C7158 | size: 0xC4 — in the same node */
uint16_t phLevelNew::NextInstance(const phLevelIterator* iterator) {
    uint16_t levelIndex = Entry(iterator->m_levelIndex)->m_next;
    while (levelIndex != kNoLevelIndex) {
        const uint32_t state = State(levelIndex);
        const phInst* instance = phGuestVCall<14, const phInst*>(this, static_cast<uint32_t>(levelIndex));
        if (((1u << state) & iterator->m_stateFlags) != 0 && iterator->AcceptsInstance(instance)) {
            break;
        }
        levelIndex = Entry(levelIndex)->m_next;
    }
    return levelIndex;
}

/** phLevelNew::FirstInstance (phLevelNew_7220) @ 0x822C7220 | size: 0xAC — of a node that has instances */
uint16_t phLevelNew::FirstInstance(phLevelIterator* iterator, uint32_t node) {
    const uint16_t levelIndex = Node(node)->m_firstInstance;
    iterator->m_levelIndex = levelIndex;
    if (((1u << State(levelIndex)) & iterator->m_stateFlags) != 0 &&
        iterator->AcceptsInstance(phGuestPtr<const phInst>(Entry(levelIndex)->m_pInstance))) {
        return iterator->m_levelIndex;
    }
    return NextInstance(iterator);
}

/** phLevelNew::FirstNear (phLevelNew_vfn_28) @ 0x822C72D0 | size: 0x80 */
uint16_t phLevelNew::FirstNear(phLevelIterator* iterator) {
    for (uint16_t node = FirstNode(iterator); node != kNoLevelIndex; node = NextNode(iterator)) {
        const uint16_t levelIndex = FirstInstance(iterator, node);
        if (levelIndex != kNoLevelIndex) {
            iterator->m_levelIndex = levelIndex;
            return levelIndex;
        }
    }
    return kNoLevelIndex;
}

/** phLevelNew::NextNear (phLevelNew_vfn_29) @ 0x822C7350 | size: 0x98 */
uint16_t phLevelNew::NextNear(phLevelIterator* iterator) {
    uint16_t levelIndex = NextInstance(iterator);
    while (levelIndex == kNoLevelIndex) {
        const uint16_t node = NextNode(iterator);
        if (node == kNoLevelIndex) {
            return kNoLevelIndex;
        }
        levelIndex = FirstInstance(iterator, node);
    }
    iterator->m_levelIndex = levelIndex;
    return levelIndex;
}

} // namespace rage
