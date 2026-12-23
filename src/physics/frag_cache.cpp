/**
 * frag_cache.cpp — rage::fragCache and its entries.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache.hpp"

#include "frag_cache_internal.hpp"
#include "ph_articulated_body.hpp"
#include "ph_articulated_collider.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_rope.hpp"
#include "ph_world.hpp"

#include <float.h>
#include <string.h>

struct phArchetypeRef;  // an archetype

extern void*       g_phSimulatorPtr;        // @ 0x825F5BD0
extern void*       g_pPhLevel;              // @ 0x826065E4  the physics level
extern uint8_t g_phBoundTypeDescriptor[];  // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t g_phBoundCompositeTypeDescriptor[];  // @ 0x825D2C94  rage::phBoundComposite
extern uint8_t lbl_825D4520[];  // @ 0x825D4520  rage::phInstBehavior
extern uint8_t lbl_825D4544[];  // @ 0x825D4544  rage::phRope
extern const float g_identityMatrix[16];     // @ 0x825CB800

void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                       int isReference);                                    // @ 0x82430978  __RTDynamicCast
int   phArchetype_Release(phArchetypeRef* archetype, bool destroy);     // @ 0x822C9D98
struct AnimSkeletonData;
int   AnimSkeletonData_Release(AnimSkeletonData* data);                 // @ 0x82126A90
void  evtPlayer_Stop(rage::evtPlayerLayout* player, float time);  // @ 0x82221110
void  phBoundComposite_CalculateCentreOfGravity(void* self);            // @ 0x8228F098
void  phBoundComposite_CalculateCentroid(void* self);                   // @ 0x8228F250
void  phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                  const phVec4* inertias);              // @ 0x8228EF10
extern "C" void phBoundComposite_UpdateExtents(void* bound, unsigned int flags);  // recomputes the extents @ 0x8228E828 (was pongCreatureInst_E828_v12)

namespace rage {

namespace {

const uint16_t kNotInLevel = 0xFFFF;

// Virtual functions of fragInst
const int kLosesCacheEntry = 42;  // @ 0x8211ECC0  called for an own instance
const int kKeepsCacheEntry = 44;  // @ 0x821212B0
const int kBeforeReset = 51;      // empty in fragInst
const int kAfterReset = 52;       // @ 0x82121488

phSimulator* Simulator() {
    return static_cast<phSimulator*>(g_phSimulatorPtr);
}

uint32_t CurrentFrame() {
    return Cache()->m_frame;
}

bool IsVisible(const spdShaftLayout& view, const phVec4& centre, float radius) {
    for (const phVec4& plane : view.m_planes) {
        if (phDot3(plane, centre) - plane.w > radius) {
            return false;
        }
    }
    return true;
}

void ReleaseArchetype(uint32_t archetype) {
    if (archetype != 0) {
        phArchetype_Release(phGuestPtr<phArchetypeRef>(archetype), true);
    }
}

void AddBits(uint32_t set, const uint32_t* bits) {
    const BitSetLayout* target = phGuestPtr<const BitSetLayout>(set);
    const int wordCount = target->m_wordCount < 4 ? target->m_wordCount : 4;
    for (int i = 0; i < wordCount; i++) {
        phGuestPtr<uint32_t>(target->m_pWords)[i] |= bits[i];
    }
}

/** Takes the links that have no children any more out of the articulated body. */
void RemoveUnusedLinks(const fragState& state, int childCount) {
    phArticulatedBody* body = phGuestPtr<phArticulatedBody>(state.m_pBody);
    phArticulatedCollider* collider = phGuestPtr<phArticulatedCollider>(state.m_pCollider);
    uint8_t isUsed[32] = {};
    for (int i = childCount - 1; i > 0; i--) {
        if (!state.IsMissing(i)) {
            isUsed[collider->LinkOfComponent(i)] = 1;
        }
    }
    for (int link = body->m_linkCount - 1; link > 0; link--) {
        if (isUsed[link]) {
            continue;
        }
        void* bound = PointerAt(PointerAt(phGuestPtr(collider->m_pInstance), 4), 0xC);
        const phBoundCompositeLayout* composite =
            static_cast<const phBoundCompositeLayout*>(rage_DynamicCast(bound, 0, g_phBoundTypeDescriptor, g_phBoundCompositeTypeDescriptor, 0));
        const int partCount = composite->m_childCount;
        for (int i = 0; i < partCount; i++) {
            int32_t& linkOfPart = collider->m_componentLink[i];
            linkOfPart = linkOfPart > link ? linkOfPart - 1 : linkOfPart == link ? 0 : linkOfPart;
        }
        body->RemoveLink(link);
    }
}

float BoundRadius(const fragInstLayout* inst) {
    const phArchetype* archetype = phGuestPtr<const phArchetype>(inst->m_pArchetype);
    return phGuestPtr<const phBoundLayout>(archetype->m_pBound)->m_radiusAboutCentroid;
}

}  // namespace

// ── Map ─────────────────────────────────────────────────────────────────────

template struct fragList<fragCacheEntry>;
template struct fragList<fragPage>;

// ── Counts per key ──────────────────────────────────────────────────────────

/**
 * fragCacheMap::Init @ 0x82126648 (was atSingleton_6648_wrh) | size: 0x1A0
 *
 * The number of slots is the next power of two above one and a half times the
 * capacity.
 */
void fragCacheMap::Init(uint32_t capacity) {
    if (m_slotCount != 0) {
        rage_free(phGuestPtr(m_pSlots));
        rage_free(phGuestPtr(m_pNodes));
    }
    uint32_t bits = (capacity >> 1) + capacity;
    for (int shift = 1; shift <= 16; shift *= 2) {
        bits |= bits >> shift;
    }
    m_slotCount = bits + 1;

    m_pSlots = phHeap_Allocate(phHeap_ArraySize(m_slotCount, sizeof(uint32_t)));
    Node* nodes = phGuestPtr<Node>(phHeap_Allocate(phHeap_ArraySize(capacity, sizeof(Node))));
    if (nodes != nullptr) {
        for (int i = 0; i <= static_cast<int>(capacity - 1); i++) {
            nodes[i].m_count = 0;
        }
    }
    m_pNodes = AddressOf(nodes);
    m_pFirstFree = AddressOf(nodes);
    m_count = 0;
    for (uint32_t i = 0; i != capacity - 1; i++) {
        nodes[i].m_pNext = AddressOf(&nodes[i + 1]);
    }
    nodes[capacity - 1].m_pNext = 0;
    memset(phGuestPtr(m_pSlots), 0, m_slotCount * sizeof(uint32_t));
}

/** fragCacheMap::Find @ 0x82121660 (was pongCreatureInst_1660_w) | size: 0xB0 */
fragCacheMap::Node* fragCacheMap::Find(const uint32_t* key) const {
    Node* node = phGuestPtr<Node>(phGuestPtr<const uint32_t>(m_pSlots)[SlotOf(*key)]);
    while (node != nullptr && node->m_key != *key) {
        node = phGuestPtr<Node>(node->m_pNext);
    }
    return node;
}

// ── Cache ───────────────────────────────────────────────────────────────────

/** fragCache::Init @ 0x82126148 (was cmOperatorCtor_6148_w) | size: 0x1D4 */
void fragCache::Init() {
    fragCacheMap* map = phGuestPtr<fragCacheMap>(phHeap_Allocate(sizeof(fragCacheMap)));
    if (map != nullptr) {
        map->m_pSlots = 0;
        map->m_pNodes = 0;
        map->m_slotCount = 0;
        map->m_count = 0;
    }
    m_pMap = AddressOf(map);
    map->Init(m_capacity);

    const uint32_t count = m_capacity;
    m_usedCount = 0;
    const uint32_t size = phHeap_ArraySize(count, sizeof(fragCacheEntry));
    uint8_t* block = phGuestPtr<uint8_t>(phHeap_Allocate(size > 0xFFFFFFEF ? 0xFFFFFFFF : size + 0x10));
    fragCacheEntry* entries = nullptr;
    if (block != nullptr) {
        *reinterpret_cast<uint32_t*>(block) = count;  // for the destructor of the array
        entries = reinterpret_cast<fragCacheEntry*>(block + 0x10);
        for (int i = 0; i <= static_cast<int>(count - 1); i++) {
            fragCacheEntry::Construct(&entries[i]);
        }
    }
    m_pEntries = AddressOf(entries);

    for (uint32_t i = m_capacity; i != 0; i--) {
        m_entries.InsertAfterLast(entries);
        entries++;
    }
    for (uint32_t i = 0; i < m_capacity; i++) {
        fragManager::Call(Manager()->m_onNewInst, &phGuestPtr<fragCacheEntry>(m_pEntries)[i].m_ownInst);
    }
}

/** fragCache::CountAvailable @ 0x82126320 (was pongCreatureInst_6320_h) | size: 0x94 */
int fragCache::CountAvailable() const {
    uint32_t available = m_capacity - m_usedCount;
    if (available >= 1) {
        return available;
    }
    const fragCacheEntry* entry = phGuestPtr<const fragCacheEntry>(m_entries.m_pFirst);
    for (uint32_t i = 0; i < m_usedCount; i++) {
        if (entry->m_lastFrame < m_frame - 1 &&
            !phGuestVCall<kKeepsCacheEntry, bool>(phGuestPtr(entry->m_pInst))) {
            available++;
            if (available >= 1) {
                break;
            }
        }
        entry = phGuestPtr<const fragCacheEntry>(entry->m_links.m_pNext);
    }
    return available;
}

/**
 * How much an instance counts for a camera: less the farther away it is, nothing from 1 / distanceScale on, and up to
 * twice as much in front of the camera as behind it. A larger instance counts less.
 * The original takes the length of the vector from an estimate that it refines, so its last bits differ.
 * fragInst_GetWeight @ 0x82121328 (was pongCreatureInst_1328_2hr) | size: 0x15C
 */
static float fragInst_GetWeight(const fragInstLayout* inst, float distanceScale, bool /*unused*/,
                                const phMat44* const* camera, bool /*unused2*/) {
    const phVec4 position = phTransformPoint(**camera, inst->m_viewCentre);
    const float distance = sqrtf(phDot3(position, position));
    float share = distance * distanceScale;
    if (share > 1.0f) {
        share = 1.0f;
    }
    const float ahead = 1.0f - position.z / distance;    // 0 behind the camera to 2 in front of it
    const float weight = (ahead * 0.25f + 0.5f) * (1.0f - share);
    return (weight > 0.0f ? weight : 0.0f) / inst->m_viewRadius;
}

/**
 * fragCache::Acquire @ 0x821263B8 (was pongCreatureInst_63B8) | size: 0x28C
 *
 * Without a free entry, takes the first whose instance is out of view, or else
 * the one that counts least for the camera.
 */
fragCacheEntry* fragCache::Acquire() {
    if (m_usedCount < m_capacity) {
        fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_entries.m_pLast);
        m_entries.Remove(entry);
        m_entries.InsertBeforeFirst(entry);
        m_usedCount++;
        entry->m_lastFrame = CurrentFrame();
        return entry;
    }

    const auto canTake = [this](const fragCacheEntry* entry) {
        return entry->m_lastFrame < m_frame - 1 &&
               !phGuestVCall<kKeepsCacheEntry, bool>(phGuestPtr(entry->m_pInst));
    };

    fragCacheEntry* taken = nullptr;
    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_entries.m_pFirst);
    for (uint32_t i = 0; taken == nullptr && i < m_usedCount; i++) {
        if (canTake(entry)) {
            const fragInstLayout* inst = phGuestPtr<const fragInstLayout>(entry->m_pInst);
            if (!IsVisible(Manager()->m_view, inst->m_viewCentre, inst->m_viewRadius)) {
                taken = entry;
            }
        }
        entry = phGuestPtr<fragCacheEntry>(entry->m_links.m_pNext);
    }

    if (taken == nullptr) {
        const phMat44* const camera = &Manager()->m_view.m_camera;
        float least = FLT_MAX;
        entry = phGuestPtr<fragCacheEntry>(m_entries.m_pFirst);
        for (uint32_t i = 0; i < m_usedCount; i++) {
            if (canTake(entry)) {
                const float weight = fragInst_GetWeight(phGuestPtr<const fragInstLayout>(entry->m_pInst),
                                                        0.00333333341f, false, &camera, true);
                if (weight < least) {
                    least = weight;
                    taken = entry;
                }
            }
            entry = phGuestPtr<fragCacheEntry>(entry->m_links.m_pNext);
        }
    }

    if (taken != nullptr) {
        taken->Release();
        taken->m_lastFrame = CurrentFrame();
    }
    return taken;
}

// ── Entries ─────────────────────────────────────────────────────────────────

/** fragCacheEntry::Construct @ 0x82126F60 (was ke_6F60) | size: 0x98 */
fragCacheEntry* fragCacheEntry::Construct(void* memory) {
    fragCacheEntry* entry = static_cast<fragCacheEntry*>(memory);
    entry->m_pages.m_pFirst = 0;
    entry->m_pages.m_pLast = 0;
    entry->m_pages.m_count = 0;
    entry->m_flags = 0;
    phArchetypeDamp::Construct(&entry->m_archetype);
    entry->m_ownInst.Construct();
    entry->m_pBound = 0;
    entry->m_pInst = 0;
    entry->m_links.m_pPrevious = 0;
    entry->m_links.m_pNext = 0;
    if (g_phBoundRefCounting != 0) {
        entry->m_archetype.m_refCount++;
    }
    return entry;
}

/** fragCacheEntry::Release @ 0x82127808 (was pongCreatureInst_7808_g) | size: 0x3D0 */
void fragCacheEntry::Release() {
    phSimulator* simulator = Simulator();
    for (int i = 2; i >= 0; i--) {
        if (m_state.m_pConstraints[i] != 0) {
            simulator->Contacts()->ReleaseConstraint(phGuestPtr<phPointConstraint>(m_state.m_pConstraints[i]));
        }
    }
    if (m_state.m_pRope != 0) {
        simulator->RemoveEntry(phGuestPtr(m_state.m_pRope));
    }

    for (int i = 0; i < GetType(phGuestPtr<const fragInstLayout>(m_pInst))->m_childCount; i++) {
        uint32_t* players = phGuestPtr<uint32_t>(m_state.m_pEventPlayers);
        if (players[i] != 0) {
            evtPlayer_Stop(phGuestPtr<evtPlayerLayout>(players[i]), 1.0f);
            phGuestPtr<uint32_t>(m_state.m_pEventPlayers)[i] = 0;
        }
    }
    if (m_state.m_pSkeleton != 0) {
        AnimSkeletonData_Release(static_cast<AnimSkeletonData*>(PointerAt(phGuestPtr(m_state.m_pSkeleton), 4)));
    }
    for (int i = 0; i < phGuestPtr<const phBoundCompositeLayout>(m_pBound)->m_childCount; i++) {
        ReleaseBound(&phGuestPtr<uint32_t>(phGuestPtr<phBoundCompositeLayout>(m_pBound)->m_pChildren)[i]);
    }

    fragInstLayout* inst = phGuestPtr<fragInstLayout>(m_pInst);
    if (inst == &m_ownInst) {
        m_ownInst.m_pCacheEntry = 0;
        phGuestVCall<kLosesCacheEntry>(inst);
    } else {
        inst->m_pCacheEntry = 0;
        inst = phGuestPtr<fragInstLayout>(m_pInst);
        if ((inst->m_flags & fragInstLayout::kRemovedWithCacheEntry) != 0) {
            if (inst->m_levelIndex != kNotInLevel) {
                Simulator()->RemoveInstance(inst->m_levelIndex);
                inst = phGuestPtr<fragInstLayout>(m_pInst);
                ReleaseArchetype(inst->m_pArchetype);
                inst->m_pArchetype = 0;
                ReleaseBound(&m_archetype.m_pBound);
            }
        } else {
            // Back to the archetype of its type.
            inst->Reset();
            phGuestVCall<kBeforeReset>(phGuestPtr(m_pInst));
            inst = phGuestPtr<fragInstLayout>(m_pInst);
            const float oldRadius = BoundRadius(inst);
            ReleaseArchetype(inst->m_pArchetype);
            inst->m_pArchetype = 0;
            ReleaseBound(&m_archetype.m_pBound);

            inst = phGuestPtr<fragInstLayout>(m_pInst);
            const fragTypeLayout* type = GetType(inst);
            if (type != nullptr) {
                phArchetype* archetype = phGuestPtr<phArchetype>(type->m_pArchetype);
                if (archetype != nullptr && g_phBoundRefCounting != 0) {
                    archetype->m_refCount++;
                }
                ReleaseArchetype(inst->m_pArchetype);
                inst->m_pArchetype = AddressOf(archetype);
            }
            inst = phGuestPtr<fragInstLayout>(m_pInst);
            if (oldRadius != BoundRadius(inst)) {
                static_cast<phLevelNew*>(g_pPhLevel)->UpdateRadius(inst->m_levelIndex, oldRadius);
            }
            phGuestVCall<kAfterReset>(phGuestPtr(m_pInst));
        }
    }

    for (fragPage* node = phGuestPtr<fragPage>(m_pages.m_pLast); node != nullptr;) {
        fragPage* previous = m_pages.Remove(node);
        fragPagePool* pool = phGuestPtr<fragPagePool>(node->m_pPool);
        node->m_pFree = pool->m_pFirstFree;
        pool->m_pFirstFree = AddressOf(node);
        pool->m_freeCount++;
        node = previous;
    }
    ReleaseBound(&m_archetype.m_pBound);
    m_flags = 0;
    m_pInst = 0;
}

/** fragCacheEntry::HasTwoChildren @ 0x82127BD8 (was pongCreatureInst_7BD8_h) | size: 0x6C */
bool fragCacheEntry::HasTwoChildren(const fragTypeLayout* type) const {
    int count = 0;
    for (int i = 0; i < type->m_childCount; i++) {
        if (!m_state.IsMissing(i)) {
            if (count > 0) {
                return true;
            }
            count++;
        }
    }
    return false;
}

/** fragCacheEntry::HasTurningChildren @ 0x82127C48 (was pongCreatureInst_7C48_p46) | size: 0x108 */
bool fragCacheEntry::HasTurningChildren() const {
    const fragTypeLayout* type = GetType(phGuestPtr<const fragInstLayout>(m_pInst));
    const fragDrawable* drawable = phGuestPtr<const fragDrawable>(type->m_pCommonDrawable);
    if (drawable == nullptr || drawable->m_pSkeleton == nullptr) {
        return false;
    }
    const fragBoneLayout* bones =
        phGuestPtr<const fragBoneLayout>(FieldAt<uint32_t>(drawable->m_pSkeleton, 0));

    bool foundOne = false;
    for (int i = 0; i < type->m_childCount; i++) {
        if (m_state.IsMissing(i)) {
            continue;
        }
        const int16_t bone = GetChild(type, i)->m_boneIndex;
        bool x, y, z;
        if (fragBone_GetTurnAxes(&bones[bone], &x, &y, &z)) {
            if (foundOne) {
                return true;
            }
            foundOne = true;
        }
    }
    return false;
}

/** fragCacheEntry::SetMass @ 0x821270F0 (was util_70F0) | size: 0x250 */
void fragCacheEntry::SetMass(float mass) {
    const fragInstLayout* inst = phGuestPtr<const fragInstLayout>(m_pInst);
    const fragTypeLayout* type = GetType(inst);
    if (HasTurningChildren()) {
        const phBoundLayout* typeBound = phGuestPtr<const phBoundLayout>(type->m_pBound);
        phBoundLayout* bound = phGuestPtr<phBoundLayout>(m_pBound);
        bound->m_hasCGOffset = 1;
        bound->m_cgOffset = typeBound->m_cgOffset;
    } else {
        phBoundComposite_CalculateCentreOfGravity(phGuestPtr(m_pBound));
    }
    phBoundComposite_CalculateCentroid(phGuestPtr(m_pBound));
    phBoundComposite_UpdateExtents(phGuestPtr(m_pBound), 0);

    inst = phGuestPtr<const fragInstLayout>(m_pInst);
    if (inst->m_levelIndex != kNotInLevel) {
        void* collider = phLevel_GetCollider(Simulator()->Level(), inst->m_levelIndex);
        if (collider != nullptr) {
            phGuestVCall<7>(collider);  // phCollider::SyncWithInstance
        }
    }

    m_archetype.m_mass = mass;
    if (mass != 0.0f) {
        m_archetype.m_invMass = 1.0f / mass;
    }

    const int childCount = type->m_childCount;
    phVec4* inertias = static_cast<phVec4*>(__builtin_alloca(childCount * sizeof(phVec4)));
    float* masses = static_cast<float*>(__builtin_alloca(childCount * sizeof(float)));
    for (int i = 0; i < childCount; i++) {
        // The bound has no children that are missing, so their values are not needed.
        if (m_state.IsMissing(i)) {
            continue;
        }
        const bool damaged = m_state.IsDamaged(i);
        inertias[i] = phGuestPtr<const phVec4>(damaged ? type->m_pDamagedInertias : type->m_pPristineInertias)[i];
        masses[i] = damaged ? GetChild(type, i)->m_damagedMass : GetChild(type, i)->m_pristineMass;
    }
    alignas(16) phVec4 inertia;
    phBoundComposite_SumInertia(&inertia, phGuestPtr(m_archetype.m_pBound), 0.0f, masses, inertias);
    phGuestVCall<14>(&m_archetype, AddressOf(&inertia));  // phArchetypePhys::SetAngInertia
}

/** fragCacheEntry::RemoveParts @ 0x821273E8 (was phArticulatedCollider_73E8) | size: 0x420 */
float fragCacheEntry::RemoveParts(const uint32_t* childBits, const uint32_t* groupBits) {
    const fragTypeLayout* type = GetType(Inst());
    AddBits(m_state.m_pMissingChildren, childBits);
    AddBits(m_state.m_pMissingGroups, groupBits);

    if (m_state.m_pBody != 0) {
        RemoveUnusedLinks(m_state, type->m_childCount);
    }
    if (m_state.m_pRope != 0) {
        phRopeLayout* rope =
            static_cast<phRopeLayout*>(rage_DynamicCast(phGuestPtr(m_state.m_pRope), 0, lbl_825D4520, lbl_825D4544, 0));
        for (int i = type->m_childCount - 1; i > 0; i--) {
            const int32_t edge = phGuestPtr<const int32_t>(rope->m_pEdgeOfPart)[i];
            if (m_state.IsMissing(i) && edge != -1) {
                rope->RemoveEdge(edge);
            }
        }
    }

    float mass = 0.0f;
    for (int i = 0; i < type->m_childCount; i++) {
        if (m_state.IsMissing(i)) {
            ReleaseBound(&phGuestPtr<uint32_t>(phGuestPtr<phBoundCompositeLayout>(m_pBound)->m_pChildren)[i]);
        } else {
            const fragTypeChildLayout* child = GetChild(type, i);
            mass += m_state.IsDamaged(i) ? child->m_damagedMass : child->m_pristineMass;
        }
    }
    for (int i = 0; i < type->m_childCount; i++) {
        evtPlayerLayout* player = phGuestPtr<evtPlayerLayout>(phGuestPtr<uint32_t>(m_state.m_pEventPlayers)[i]);
        if (player != nullptr && m_state.IsMissing(i)) {
            evtPlayer_Stop(player, 1.0f);
            phGuestPtr<uint32_t>(m_state.m_pEventPlayers)[i] = 0;
        }
    }
    return mass;
}

// ── Types ───────────────────────────────────────────────────────────────────

/** fragState::GetMass @ 0x82127340 (was pongCreatureInst_7340_w) | size: 0xA4 */
float fragState::GetMass(const void* /*unusedObject*/, const void* type, const fragState* state) {
    const fragTypeLayout* layout = static_cast<const fragTypeLayout*>(type);
    float mass = 0.0f;
    for (int i = 0; i < layout->m_childCount; i++) {
        if (!state->IsMissing(i)) {
            const fragTypeChildLayout* child = GetChild(layout, i);
            mass += state->IsDamaged(i) ? child->m_damagedMass : child->m_pristineMass;
        }
    }
    return mass;
}

/** fragType_CopyDamping @ 0x821192F8 (was pongCreatureInst_92F8_p42) | size: 0xA0 */
void fragType_CopyDamping(const void* type, phArchetypeDamp* archetype) {
    if (archetype == nullptr) {
        return;
    }
    for (int i = 0; i < phArchetypeDamp::kDampingTypeCount; i++) {
        const phVec4& damping = static_cast<const fragTypeLayout*>(type)->m_damping[i];
        const bool isSet = damping.x != 0.0f || damping.y != 0.0f || damping.z != 0.0f;
        archetype->m_dampingEnabled[i] = isSet;
        if (isSet) {
            memcpy(archetype->m_damping[i], &damping, sizeof(damping));
        }
    }
}

/** fragType_CollectGroup @ 0x82126FF8 (was util_6FF8) | size: 0xF8 */
void fragType_CollectGroup(const void* unused, const void* type, uint16_t group, uint32_t* childBits,
                           uint32_t* groupBits, uint16_t without) {
    const uint32_t* groups = phGuestPtr<const uint32_t>(static_cast<const fragTypeLayout*>(type)->m_pGroups);
    const fragTypeGroupLayout* layout = phGuestPtr<const fragTypeGroupLayout>(groups[group]);
    if (layout->m_firstChild != fragTypeGroupLayout::kNone) {
        for (int i = 0; i < layout->m_childCount; i++) {
            const int child = layout->m_firstChild + i;
            childBits[child >> 5] |= 1u << (child & 31);
        }
    }
    groupBits[group >> 5] |= 1u << (group & 31);
    for (uint16_t i = 0; i < layout->m_groupCount; i++) {
        const int inner = layout->m_firstGroup + i;
        if (inner != without) {
            fragType_CollectGroup(unused, type, static_cast<uint16_t>(inner), childBits, groupBits, without);
        }
    }
}

}  // namespace rage
