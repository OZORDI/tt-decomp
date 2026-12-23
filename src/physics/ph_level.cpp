/**
 * ph_level.cpp — rage::phLevelNew: adding, removing and moving instances, and
 * the octree that holds them.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The iteration is in ph_level_iterator.cpp, the tests of points, segments and
 * shapes are in ph_level_tests.cpp.
 */

#include "ph_level.hpp"

#include "ph_heap.hpp"
#include "ph_world.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0

void phBound_GetWorldCentroid(const void* thisPtr, const phMat44* matrix, phVec4* outCentroid);  // @ 0x8228D1D0

namespace rage {

namespace {

const uint32_t kLevelBaseVtable = 0x82059F24;
const float    kSmallestNode = 6.10351562e-05f;  // half width relative to the root

uint32_t OctantOf(const phLevelNode* node, const phVec4& point) {
    return (point.x > node->m_centre.x ? 1u : 0u) | (point.y > node->m_centre.y ? 2u : 0u) |
           (point.z > node->m_centre.z ? 4u : 0u);
}
/** One instance of an octant in phLevelNode::m_smallCounts. */
uint32_t CountUnit(uint32_t octant) {
    return 1u << (octant * 4);
}
int32_t CountIn(const phLevelNode* node, uint32_t octant) {
    return static_cast<int32_t>((node->m_smallCounts >> (octant * 4)) & 15);
}
float Largest(float a, float b) {
    return phSelect(a - b, a, b);
}

/** Largest radius in a node and below it. The children can only matter if the own instances are small. */
float LargestRadiusBelow(const phLevelNew* level, uint32_t nodeIndex) {
    const phLevelNode* node = level->Node(nodeIndex);
    float largest = node->m_instanceCount != 0 ? level->LargestRadiusIn(nodeIndex) : 0.0f;
    if (largest < node->ChildHalfWidth() && node->m_childCount != 0) {
        float largestChild = 0.0f;
        for (uint16_t child : node->m_children) {
            if (child != kNoLevelIndex) {
                largestChild = Largest(largestChild, level->Node(child)->m_largestRadius);
            }
        }
        largest = Largest(largestChild, largest);
    }
    return largest;
}

/** Puts an instance at the front of a node's list. */
void PushFront(phLevelNew* level, uint32_t nodeIndex, uint32_t levelIndex) {
    phLevelNode* node = level->Node(nodeIndex);
    level->Entry(levelIndex)->m_next = node->m_firstInstance;
    node->m_firstInstance = static_cast<uint16_t>(levelIndex);
    node->m_instanceCount++;
}

void Link(phLevelNew* level, uint32_t nodeIndex, uint32_t levelIndex, int32_t octant) {
    PushFront(level, nodeIndex, levelIndex);
    phLevelEntry* entry = level->Entry(levelIndex);
    entry->SetNode(nodeIndex);
    if (octant != -1) {
        entry->SetOctant(static_cast<uint32_t>(octant));
    }
}

void SetState(phLevelNew* level, uint32_t levelIndex, uint32_t state) {
    uint8_t* states = level->States();
    states[levelIndex] = static_cast<uint8_t>((states[levelIndex] & ~7u) | state);
}

/** The common part of slots 5, 6 and 7. */
uint32_t Add(phLevelNew* level, phInst* instance, uint32_t state) {
    const uint16_t levelIndex = phGuestPtr<const uint16_t>(level->m_pFreeIndices)[level->m_instanceCount];
    level->m_instanceCount++;
    FieldAt<uint16_t>(instance, 0x08) = levelIndex;
    level->Entry(levelIndex)->m_pInstance = AddressOf(instance);
    SetState(level, levelIndex, state);

    alignas(16) const phVec4 centre = phLevel_GetCentre(instance);
    level->InsertIntoTree(levelIndex, phLevel_GetBound(instance)->m_radiusAboutCentroid, &centre);
    return levelIndex;
}

} // namespace

// =============================================================================
// Set-up
// =============================================================================

/** phLevelNew::ScalarDestructor (phLevelNew_vfn_0) @ 0x822DE2E0 | size: 0x48 */
void* phLevelNew::ScalarDestructor(uint32_t flags) {
    m_pVtable = kLevelBaseVtable;
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** phLevelNew::InitStates (xe_E328) @ 0x822DE328 | size: 0x8C */
void phLevelNew::InitStates() {
    m_pStates = AddressOf(phHeap_Allocate(m_maxInstances));
    for (int i = 0; i < m_maxInstances; i++) {
        States()[i] = PH_LEVEL_UNUSED;
    }
}

/**
 * phLevelNew::Init (phLevelNew_vfn_2) @ 0x822C50D8 | size: 0x2B4
 *
 * Allocates the arrays for the maxima that are set, and the root of the tree
 * for the extents that are set.
 */
void phLevelNew::Init() {
    InitStates();

    m_pEntries = AddressOf(phHeap_Allocate(m_maxInstances * sizeof(phLevelEntry)));
    m_pFreeIndices = AddressOf(phHeap_Allocate(m_maxInstances * sizeof(uint16_t)));
    for (int i = 0; i < m_maxInstances; i++) {
        phGuestPtr<uint16_t>(m_pFreeIndices)[i] = static_cast<uint16_t>(i);
    }
    m_pActiveColliders = AddressOf(phHeap_Allocate(m_maxActive * sizeof(uint32_t)));
    m_pActiveIndices = AddressOf(phHeap_Allocate(m_maxActive * sizeof(uint16_t)));

    // The array of nodes follows 16 bytes that hold its length.
    const uint32_t nodeCount = m_maxNodes;
    uint32_t* const block = static_cast<uint32_t*>(phHeap_Allocate(nodeCount * sizeof(phLevelNode) + 0x10));
    phLevelNode* nodes = nullptr;
    if (block != nullptr) {
        *block = nodeCount;
        nodes = reinterpret_cast<phLevelNode*>(block + 4);
        for (uint32_t i = 0; i < nodeCount; i++) {
            phLevelNode& node = nodes[i];
            node.m_largestRadius = 0.0f;
            node.m_stateFlags = 0;
            node.m_unk05 = 0;
            for (uint16_t& child : node.m_children) {
                child = kNoLevelIndex;
            }
            node.m_parent = kNoLevelIndex;
            node.m_childCount = 0;
            node.m_instanceCount = 0;
            node.m_firstInstance = kNoLevelIndex;
            node.m_centre = {0.0f, 0.0f, 0.0f, 0.0f};
            node.m_smallCounts = 0;
            node.m_halfWidth = 0.0f;
        }
    }
    m_pNodes = AddressOf(nodes);
    m_pFreeNodes = AddressOf(phHeap_Allocate(m_maxNodes * sizeof(uint16_t)));
    uint16_t* freeNodes = phGuestPtr<uint16_t>(m_pFreeNodes);
    for (int i = 0; i < m_maxNodes; i++) {
        freeNodes[i] = static_cast<uint16_t>(i);
    }

    phLevelNode* root = Node(freeNodes[m_nodeCount++]);
    root->m_centre = (m_max + m_min) * 0.5f;
    root->m_centre.w = 0.0f;
    root->m_halfWidth = m_halfWidth;
}

/** phLevelNew::Shutdown (phLevelNew_vfn_3) @ 0x822C5390 | size: 0x9C */
void phLevelNew::Shutdown() {
    rage_free(phGuestPtr(m_pFreeNodes));
    m_pFreeNodes = 0;
    if (m_pNodes != 0) {
        rage_free(phGuestPtr(m_pNodes - 0x10));
    }
    m_pNodes = 0;
    m_nodeCount = 0;
    m_maxNodes = 0;
    rage_free(phGuestPtr(m_pActiveIndices));
    m_pActiveIndices = 0;
    rage_free(phGuestPtr(m_pActiveColliders));
    m_pActiveColliders = 0;
    rage_free(phGuestPtr(m_pFreeIndices));
    m_pFreeIndices = 0;
    rage_free(phGuestPtr(m_pEntries));
    m_pEntries = 0;
    rage_free(phGuestPtr(m_pStates));
    m_pStates = 0;
}

/**
 * phLevelNew::SetExtents @ 0x822C5430 | size: 0xF8
 *
 * Makes a cube of the box: it grows to both sides in x and z, but only upwards
 * in y.
 */
void phLevelNew::SetExtents(const phVec4* min, const phVec4* max) {
    m_min = *min;
    m_max = *max;
    const phVec4 size = *max - *min;
    const float largestXY = phSelect(size.x - size.y, size.x, size.y);
    m_halfWidth = phSelect(largestXY - size.z, largestXY, size.z) * 0.5f;
    if (size.x != size.y || size.x != size.z) {
        nop_8240E6D0("phLevelNew::SetExtents : Level ");
        const float growX = m_halfWidth - size.x * 0.5f;
        const float growZ = m_halfWidth - size.z * 0.5f;
        m_min.x -= growX;
        m_max.x += growX;
        m_max.y += m_halfWidth - size.y;
        m_min.z -= growZ;
        m_max.z += growZ;
    }
}

// =============================================================================
// Instances
// =============================================================================

/** phLevelNew::GetInstance (phLevelNew_vfn_14) @ 0x822C4D68 | size: 0x10 */
phInst* phLevelNew::GetInstance(uint32_t levelIndex) const {
    return phGuestPtr<phInst>(Entry(levelIndex)->m_pInstance);
}

/** phLevelNew::RemoveAll (phLevelNew_vfn_10) @ 0x822C4D78 | size: 0x90 */
void phLevelNew::RemoveAll() {
    for (int i = 0; i < m_maxInstances; i++) {
        if (State(i) != PH_LEVEL_UNUSED) {
            phGuestVCall<8>(this, i);
        }
    }
}

/** phLevelNew::HasRoomForActive (phLevelNew_vfn_12) @ 0x822C4E08 | size: 0x24 */
bool phLevelNew::HasRoomForActive(uint32_t count) const {
    return m_activeCount + count <= m_maxActive;
}

/** phLevelNew::AddActive (phLevelNew_vfn_5) @ 0x822C5528 | size: 0x10C — returns the level index */
uint32_t phLevelNew::AddActive(phInst* instance, phCollider* collider) {
    const uint32_t levelIndex = Add(this, instance, PH_LEVEL_ACTIVE);
    AddToActive(levelIndex, collider);
    m_activeCount++;
    return levelIndex;
}

/**
 * phLevelNew::GetCollider (phLevelNew_vfn_4) @ 0x822C5638 | size: 0x5C
 *
 * Of an active instance; the result for any other one is wrong.
 */
phCollider* phLevelNew::GetCollider(uint32_t levelIndex) const {
    const uint16_t* indices = phGuestPtr<const uint16_t>(m_pActiveIndices);
    int32_t low = -1;
    int32_t high = m_activeCount;
    while (high - low > 1) {
        const int32_t middle = (low + high) / 2;
        if (indices[middle] > static_cast<int32_t>(levelIndex)) {
            high = middle;
        } else {
            low = middle;
        }
    }
    return phGuestPtr<phCollider>(phGuestPtr<const uint32_t>(m_pActiveColliders)[low]);
}

/** phLevelNew::AddFixed (phLevelNew_vfn_6) @ 0x822C5698 | size: 0xFC */
uint32_t phLevelNew::AddFixed(phInst* instance) {
    const uint32_t levelIndex = Add(this, instance, PH_LEVEL_FIXED);
    m_fixedCount++;
    return levelIndex;
}

/** phLevelNew::AddInactive (phLevelNew_vfn_7) @ 0x822C5798 | size: 0xFC */
uint32_t phLevelNew::AddInactive(phInst* instance) {
    const uint32_t levelIndex = Add(this, instance, PH_LEVEL_INACTIVE);
    m_inactiveCount++;
    return levelIndex;
}

/** phLevelNew::Remove (phLevelNew_vfn_9) @ 0x822C5898 | size: 0x14 */
void phLevelNew::Remove(phInst* instance) {
    phGuestVCall<8>(this, static_cast<uint32_t>(FieldAt<uint16_t>(instance, 0x08)));
}

/** phLevelNew::RemoveAt (phLevelNew_vfn_8) @ 0x822C58B0 | size: 0xE4 */
void phLevelNew::RemoveAt(uint32_t levelIndex) {
    switch (State(levelIndex)) {
    case PH_LEVEL_ACTIVE:
        RemoveFromActive(levelIndex);
        m_activeCount--;
        break;
    case PH_LEVEL_INACTIVE:
        m_inactiveCount--;
        break;
    default:
        m_fixedCount--;
        break;
    }
    phInst* instance = phGuestPtr<phInst>(Entry(levelIndex)->m_pInstance);
    RemoveFromTree(static_cast<uint16_t>(levelIndex), phLevel_GetBound(instance)->m_radiusAboutCentroid);
    SetState(this, levelIndex, PH_LEVEL_UNUSED);
    FieldAt<uint16_t>(instance, 0x08) = kNoLevelIndex;
    m_instanceCount--;
    phGuestPtr<uint16_t>(m_pFreeIndices)[m_instanceCount] = static_cast<uint16_t>(levelIndex);
}

/**
 * phLevelNew::UpdateLocation (phLevelNew_vfn_11) @ 0x822C5998 | size: 0x3DC
 *
 * After an instance has moved: takes it to the node where it belongs. Slot 17
 * of the instance is told when it leaves the level.
 */
void phLevelNew::UpdateLocation(uint32_t levelIndex) {
    phLevelEntry* entry = Entry(levelIndex);
    phInst* instance = phGuestPtr<phInst>(entry->m_pInstance);
    const float radius = phLevel_GetBound(instance)->m_radiusAboutCentroid;
    alignas(16) const phVec4 centre = phLevel_GetCentre(instance);

    if (!Node(0)->Contains(&centre)) {
        if (entry->Node() != kOutsideTree) {
            nop_8240E6D0("Object %d is out of the bounds of the physics level!", levelIndex);
            RemoveFromTree(static_cast<uint16_t>(levelIndex), radius);
            entry->m_location |= kOutsideTree;
            phGuestVCall<17>(instance);
        }
        return;
    }
    uint32_t nodeIndex = entry->Node();
    if (nodeIndex == kOutsideTree) {
        InsertIntoTree(static_cast<uint16_t>(levelIndex), radius, &centre);
        return;
    }

    phLevelNode* node = Node(nodeIndex);
    const uint32_t oldOctant = entry->Octant();
    const bool staysBelow = node->Contains(&centre) && (radius <= node->m_halfWidth || nodeIndex == 0);
    const bool isSmall = radius <= node->ChildHalfWidth();
    if (staysBelow) {
        if (!isSmall) {
            return;
        }
        const uint32_t octant = OctantOf(node, centre);
        if (octant == oldOctant) {
            return;
        }
        node->m_smallCounts -= CountUnit(oldOctant);
        if (node->m_children[octant] == kNoLevelIndex && CountIn(node, octant) + 1 < m_splitCount) {
            entry->SetOctant(octant);
            node->m_smallCounts += CountUnit(octant);
            return;
        }
        Unlink(nodeIndex, levelIndex);
    } else {
        if (isSmall) {
            node->m_smallCounts -= CountUnit(oldOctant);
        }
        Unlink(nodeIndex, levelIndex);
        nodeIndex = FindParentAround(nodeIndex, &centre, radius, 1u << State(levelIndex));
    }
    int32_t newOctant;
    nodeIndex = FindSmallestChild(nodeIndex, &centre, radius, 1u << State(levelIndex), &newOctant);
    Link(this, nodeIndex, levelIndex, newOctant);
}

/**
 * phLevelNew::UpdateRadius (pongCreatureInst_5D78_g) @ 0x822C5D78 | size: 0x338
 *
 * After the bound of an instance has changed its size, then slot 11.
 */
void phLevelNew::UpdateRadius(uint32_t levelIndex, float previousRadius) {
    phLevelEntry* entry = Entry(levelIndex);
    const phInst* instance = phGuestPtr<const phInst>(entry->m_pInstance);
    const float radius = phLevel_GetBound(instance)->m_radiusAboutCentroid;
    if (radius > Node(0)->m_halfWidth) {
        nop_8240E6D0("Object %d has gotten too big for the physics level!", levelIndex);
        nop_8240E6D0("The physics level will still work properly, but performance may be very poor and this is "
                     "probably an error!");
    }
    const uint32_t nodeIndex = entry->Node();
    if (nodeIndex != kOutsideTree) {
        phLevelNode* node = Node(nodeIndex);
        const float largest = node->m_largestRadius;
        if (radius > largest) {
            for (uint32_t i = nodeIndex; i != kNoLevelIndex && radius > Node(i)->m_largestRadius; i = Node(i)->m_parent) {
                Node(i)->m_largestRadius = radius;
            }
        } else if (radius < largest && previousRadius == largest) {
            const float newLargest = LargestRadiusBelow(this, nodeIndex);
            if (newLargest < largest) {
                node->m_largestRadius = newLargest;
                for (uint32_t i = node->m_parent; i != kNoLevelIndex && previousRadius == Node(i)->m_largestRadius;
                     i = Node(i)->m_parent) {
                    Node(i)->m_largestRadius = Largest(newLargest, LargestRadiusBelow(this, i));
                }
            }
        }

        const float childHalfWidth = node->ChildHalfWidth();
        if (radius > previousRadius) {
            if (previousRadius <= childHalfWidth && radius > childHalfWidth) {
                node->m_smallCounts -= CountUnit(entry->Octant());
            }
        } else if (previousRadius > childHalfWidth && radius <= childHalfWidth) {
            alignas(16) phVec4 centre;
            phBound_GetWorldCentroid(phLevel_GetBound(instance), phLevel_GetMatrix(instance), &centre);
            const uint32_t octant = OctantOf(node, centre);
            node->m_smallCounts += CountUnit(octant);
            entry->SetOctant(octant);
        }
    }
    phGuestVCall<11>(this, levelIndex);
}

/** phLevelNew::SetKeepNodes (phLevelNew_vfn_13) @ 0x822C60B0 | size: 0x8 */
void phLevelNew::SetKeepNodes(bool keepNodes) {
    m_keepNodes = keepNodes;
}

/** phLevelNew::Activate (phLevelNew_vfn_19) @ 0x822C60B8 | size: 0x7C — an inactive instance */
bool phLevelNew::Activate(uint32_t levelIndex, phCollider* collider) {
    SetState(this, levelIndex, PH_LEVEL_ACTIVE);
    AddToActive(levelIndex, collider);
    ChangeState(Entry(levelIndex)->Node(), 1u << PH_LEVEL_INACTIVE, 1u << PH_LEVEL_ACTIVE);
    m_activeCount++;
    m_inactiveCount--;
    return true;
}

/** phLevelNew::Deactivate (phLevelNew_vfn_20) @ 0x822C6138 | size: 0x80 */
bool phLevelNew::Deactivate(uint32_t levelIndex) {
    SetState(this, levelIndex, PH_LEVEL_INACTIVE);
    RemoveFromActive(levelIndex);
    ChangeState(Entry(levelIndex)->Node(), 1u << PH_LEVEL_ACTIVE, 1u << PH_LEVEL_INACTIVE);
    m_inactiveCount++;
    m_activeCount--;
    return true;
}

/** phLevelNew::FirstActive (phLevelNew_vfn_15) @ 0x822C61B8 | size: 0x18 */
uint32_t phLevelNew::FirstActive() {
    m_nextActive = 0;
    return phGuestVCall<16, uint32_t>(this);
}

/** phLevelNew::NextActive (phLevelNew_vfn_16) @ 0x822C61D0 | size: 0x38 */
uint32_t phLevelNew::NextActive() {
    if (m_nextActive >= m_activeCount) {
        return kNoLevelIndex;
    }
    return phGuestPtr<const uint16_t>(m_pActiveIndices)[m_nextActive++];
}

/** phLevelNew::Freeze (phLevelNew_vfn_17) @ 0x822DE3B8 | size: 0x14 — also of the base class */
void phLevelNew::Freeze() {
    m_frozenActiveCount = m_activeCount;
    m_isFrozen = 1;
}

/** phLevelNew::Unfreeze (phLevelNew_vfn_18) @ 0x822C6208 | size: 0xC */
void phLevelNew::Unfreeze() {
    m_isFrozen = 0;
}

/** phLevelNew::AddToActive @ 0x822C6E48 | size: 0x94 — the caller changes the count */
void phLevelNew::AddToActive(uint32_t levelIndex, phCollider* collider) {
    uint16_t* indices = phGuestPtr<uint16_t>(m_pActiveIndices);
    uint32_t* colliders = phGuestPtr<uint32_t>(m_pActiveColliders);
    int32_t position = 0;
    while (position < m_activeCount && indices[position] < static_cast<int32_t>(levelIndex)) {
        position++;
    }
    for (int32_t i = m_activeCount; i > position; i--) {
        indices[i] = indices[i - 1];
        colliders[i] = colliders[i - 1];
    }
    indices[position] = static_cast<uint16_t>(levelIndex);
    colliders[position] = AddressOf(collider);
}

/** phLevelNew::RemoveFromActive @ 0x822C6EE0 | size: 0x80 — the caller changes the count */
void phLevelNew::RemoveFromActive(uint32_t levelIndex) {
    uint16_t* indices = phGuestPtr<uint16_t>(m_pActiveIndices);
    uint32_t* colliders = phGuestPtr<uint32_t>(m_pActiveColliders);
    int32_t position = 0;
    while (position < m_activeCount && indices[position] < static_cast<int32_t>(levelIndex)) {
        position++;
    }
    for (int32_t i = position + 1; i < m_activeCount; i++) {
        indices[i - 1] = indices[i];
        colliders[i - 1] = colliders[i];
    }
}

// =============================================================================
// Octree
// =============================================================================

/** phLevelNew::InsertIntoTree @ 0x822C6218 | size: 0xE0 — the centre is passed in v1 */
void phLevelNew::InsertIntoTree(uint16_t levelIndex, float radius, const phVec4* centre) {
    const uint32_t stateFlag = 1u << State(levelIndex);
    phLevelNode* root = Node(0);
    root->m_stateFlags |= static_cast<uint8_t>(stateFlag);
    root->m_largestRadius = Largest(root->m_largestRadius, radius);
    int32_t octant;
    const uint32_t node = FindSmallestChild(0, centre, radius, stateFlag, &octant);
    Link(this, node, levelIndex, octant);
}

/** phLevelNew::RemoveFromTree @ 0x822C62F8 | size: 0xA4 */
void phLevelNew::RemoveFromTree(uint16_t levelIndex, float radius) {
    const phLevelEntry* entry = Entry(levelIndex);
    const uint32_t nodeIndex = entry->Node();
    if (nodeIndex == kOutsideTree) {
        return;
    }
    Unlink(nodeIndex, levelIndex);
    phLevelNode* node = Node(nodeIndex);
    if (radius <= node->ChildHalfWidth()) {
        node->m_smallCounts -= CountUnit(entry->Octant());
    }
    UpdateParents(nodeIndex, radius, 1u << State(levelIndex));
}

/**
 * phLevelNew::FindParentAround @ 0x822C63A0 | size: 0x168
 *
 * Goes up from `node`, which an instance has left, to the first node that
 * contains its new place. The nodes on the way are brought up to date.
 */
uint32_t phLevelNew::FindParentAround(uint32_t node, const phVec4* centre, float radius, uint32_t stateFlag) {
    node &= 0xFFFF;
    do {
        phLevelNode* left = Node(node);
        const uint32_t parent = left->m_parent;
        if (left->m_childCount == 0 && left->m_instanceCount <= m_mergeCount && !m_keepNodes) {
            MergeIntoParent(node);
        } else {
            if (left->m_largestRadius == radius) {
                left->m_largestRadius = LargestRadiusBelow(this, node);
            }
            UpdateStateFlag(node, stateFlag);
        }
        node = parent;
    } while (!Node(node)->Contains(centre) || radius > Node(node)->m_halfWidth);
    return node;
}

/**
 * phLevelNew::FindSmallestChild @ 0x822C6508 | size: 0x188
 *
 * Goes down from `node` to the node for an instance and makes a new one if an
 * octant gets full. `octant` is set to the instance's octant if it is small
 * enough for a child of the result, else to -1.
 */
uint32_t phLevelNew::FindSmallestChild(uint32_t node, const phVec4* centre, float radius, uint32_t stateFlag,
                                       int32_t* octant) {
    while (radius <= Node(node)->ChildHalfWidth()) {
        phLevelNode* parent = Node(node);
        const uint32_t childOctant = OctantOf(parent, *centre);
        node = parent->m_children[childOctant];
        if (node == kNoLevelIndex) {
            const uint32_t parentIndex = static_cast<uint32_t>(parent - Node(0));
            if (CountIn(parent, childOctant) + 1 < m_splitCount || m_keepNodes ||
                parent->m_halfWidth <= m_halfWidth * kSmallestNode) {
                *octant = static_cast<int32_t>(childOctant);
                parent->m_smallCounts += CountUnit(childOctant);
                return parentIndex;
            }
            node = Split(parentIndex, childOctant);
        }
        phLevelNode* child = Node(node);
        child->m_stateFlags |= static_cast<uint8_t>(stateFlag);
        child->m_largestRadius = Largest(child->m_largestRadius, radius);
    }
    *octant = -1;
    return node & 0xFFFF;
}

/**
 * phLevelNew::UpdateParents @ 0x822C6690 | size: 0x128
 *
 * After an instance with this radius and state has been taken out of `node`.
 */
void phLevelNew::UpdateParents(uint32_t node, float radius, uint32_t stateFlag) {
    node &= 0xFFFF;
    do {
        phLevelNode* left = Node(node);
        const uint32_t parent = left->m_parent;
        if (left->m_childCount == 0 && left->m_instanceCount <= m_mergeCount && node != 0 && !m_keepNodes) {
            MergeIntoParent(node);
        } else {
            if (left->m_largestRadius <= radius) {
                left->m_largestRadius = LargestRadiusBelow(this, node);
            }
            UpdateStateFlag(node, stateFlag);
        }
        node = parent;
    } while (node != kNoLevelIndex);
}

/** phLevelNew::ChangeState @ 0x822C67B8 | size: 0xA0 — of an instance in `node` */
void phLevelNew::ChangeState(uint32_t node, uint32_t oldFlag, uint32_t newFlag) {
    if (node == kOutsideTree) {
        return;
    }
    bool hasOldFlag = false;
    bool hadNewFlag = false;
    do {
        phLevelNode* changed = Node(node);
        if (!hadNewFlag) {
            hadNewFlag = (changed->m_stateFlags & newFlag) != 0;
            changed->m_stateFlags |= static_cast<uint8_t>(newFlag);
        }
        if (!hasOldFlag) {
            hasOldFlag = UpdateStateFlag(node, oldFlag);
        }
        node = changed->m_parent;
    } while (!(hasOldFlag && hadNewFlag) && node != kNoLevelIndex);
}

/** phLevelNew::Unlink @ 0x822C6858 | size: 0x64 */
void phLevelNew::Unlink(uint32_t node, uint32_t levelIndex) {
    phLevelNode* owner = Node(node);
    uint16_t* link = &owner->m_firstInstance;
    while (*link != levelIndex) {
        link = &Entry(*link)->m_next;
    }
    *link = Entry(*link)->m_next;
    owner->m_instanceCount--;
}

/** phLevelNew::LargestRadiusIn @ 0x822C68C0 | size: 0x58 — of the instances of the node itself */
float phLevelNew::LargestRadiusIn(uint32_t node) const {
    float largest = 0.0f;
    for (uint32_t i = Node(node)->m_firstInstance; i != kNoLevelIndex; i = Entry(i)->m_next) {
        largest = Largest(largest, phLevel_GetBound(phGuestPtr<const phInst>(Entry(i)->m_pInstance))->m_radiusAboutCentroid);
    }
    return largest;
}

/** phLevelNew::UpdateStateFlag @ 0x822C6918 | size: 0xA4 — clears the flag if nothing has the state; false then */
bool phLevelNew::UpdateStateFlag(uint32_t node, uint32_t stateFlag) {
    phLevelNode* owner = Node(node);
    for (uint16_t child : owner->m_children) {
        if (child != kNoLevelIndex && (Node(child)->m_stateFlags & stateFlag) != 0) {
            return true;
        }
    }
    for (uint32_t i = owner->m_firstInstance; i != kNoLevelIndex; i = Entry(i)->m_next) {
        if (1u << State(i) == stateFlag) {
            return true;
        }
    }
    owner->m_stateFlags &= static_cast<uint8_t>(~stateFlag);
    return false;
}

/**
 * phLevelNew::Split @ 0x822C69C0 | size: 0x30C
 *
 * Makes the node of an octant and moves the small instances there. Returns the
 * new node.
 */
uint32_t phLevelNew::Split(uint32_t node, uint32_t octant) {
    const uint16_t childIndex = phGuestPtr<const uint16_t>(m_pFreeNodes)[m_nodeCount++];
    phLevelNode* parent = Node(node);
    phLevelNode* child = Node(childIndex);
    parent->m_children[octant] = childIndex;
    parent->m_childCount++;
    child->m_parent = static_cast<uint16_t>(node);
    child->m_centre = parent->m_centre;
    child->m_centre.x += parent->m_halfWidth * ((octant & 1) ? 0.5f : -0.5f);
    child->m_centre.y += parent->m_halfWidth * ((octant & 2) ? 0.5f : -0.5f);
    child->m_centre.z += parent->m_halfWidth * ((octant & 4) ? 0.5f : -0.5f);
    child->m_halfWidth = parent->m_halfWidth * 0.5f;

    float largest = 0.0f;
    uint8_t stateFlags = 0;
    uint16_t* link = &parent->m_firstInstance;
    do {  // there is at least one instance
        const uint16_t levelIndex = *link;
        phLevelEntry* entry = Entry(levelIndex);
        const phInst* instance = phGuestPtr<const phInst>(entry->m_pInstance);
        const float radius = phLevel_GetBound(instance)->m_radiusAboutCentroid;
        if (!(radius <= parent->ChildHalfWidth()) || entry->Octant() != octant) {
            link = &entry->m_next;
            continue;
        }
        *link = entry->m_next;
        parent->m_instanceCount--;
        PushFront(this, childIndex, levelIndex);
        if (radius <= child->ChildHalfWidth()) {
            const uint32_t childOctant = OctantOf(child, phLevel_GetCentre(instance));
            child->m_smallCounts += CountUnit(childOctant);
            entry->SetOctant(childOctant);
        }
        entry->SetNode(childIndex);
        largest = Largest(largest, radius);
        stateFlags |= static_cast<uint8_t>(1u << State(levelIndex));
    } while (*link != kNoLevelIndex);

    parent->m_smallCounts &= ~(15u << (octant * 4));
    child->m_largestRadius = largest;
    child->m_stateFlags = stateFlags;
    return childIndex;
}

/** phLevelNew::MergeIntoParent @ 0x822C6CD0 | size: 0x174 — of a node without children */
void phLevelNew::MergeIntoParent(uint32_t node) {
    phLevelNode* child = Node(node);
    const uint32_t parentIndex = child->m_parent;
    phLevelNode* parent = Node(parentIndex);
    const uint32_t octant = OctantOf(parent, child->m_centre);
    while (child->m_firstInstance != kNoLevelIndex) {
        const uint32_t levelIndex = child->m_firstInstance;
        phLevelEntry* entry = Entry(levelIndex);
        child->m_firstInstance = entry->m_next;
        child->m_instanceCount--;
        PushFront(this, parentIndex, levelIndex);
        entry->SetNode(parentIndex);
        parent->m_smallCounts += CountUnit(octant);
        entry->SetOctant(octant);
    }
    parent->m_children[octant] = kNoLevelIndex;
    parent->m_childCount--;
    child->m_parent = kNoLevelIndex;
    child->m_smallCounts = 0;
    m_nodeCount--;
    phGuestPtr<uint16_t>(m_pFreeNodes)[m_nodeCount] = static_cast<uint16_t>(node);
}

} // namespace rage
