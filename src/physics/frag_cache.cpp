/**
 * frag_cache.cpp — rage::fragCache and its entries.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache.hpp"

#include "frag_type_child.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_world.hpp"

#include <float.h>
#include <string.h>

struct phArchetypeRef;  // an archetype

extern void*       g_phSimulatorPtr;        // @ 0x825F5BD0
extern void*       lbl_826065E4;            // @ 0x826065E4  the physics level
extern void*       g_creatureManager;       // @ 0x826063B8  the manager of breakable objects
extern uint8_t     g_phBoundRefCounting;    // @ 0x826064E1  bounds and archetypes are only released when this is set
extern const float g_identityMatrixRef[16];  // @ 0x825CB800

int   phBound_Release(void* bound, int destroyAtZero);                  // @ 0x8228CEE0
int   phArchetype_Release(phArchetypeRef* archetype, bool destroy);     // @ 0x822C9D98
struct AnimSkeletonData;
int   AnimSkeletonData_Release(AnimSkeletonData* data);                 // @ 0x82126A90
void  evtPlayer_Stop(rage::evtPlayerLayout* player, float time);  // @ 0x82221110
void  phBoundComposite_CalculateCentreOfGravity(void* self);            // @ 0x8228F098
void  phBoundComposite_CalculateCentroid(void* self);                   // @ 0x8228F250
void  phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                  const phVec4* inertias);              // @ 0x8228EF10
extern "C" void pongCreatureInst_E828_v12(void* bound, unsigned int flags);  // recomputes the extents @ 0x8228E828

// Not decompiled yet; the names are those of the symbol list.
void* ke_D220(void* memory, void* type, const float* matrix, int unk);  // constructor of rage::fragInst @ 0x8211D220
void  pongCreatureInst_F060_g(void* inst);                              // @ 0x8211F060
float pongCreatureInst_1328_2hr(void* inst, float unk, int unk2, void* const* camera, int unk3);  // @ 0x82121328
bool  util_84E0(const void* bone, bool* x, bool* y, bool* z);  // whether a bone can turn, and how @ 0x821184E0

namespace rage {

namespace {

const uint16_t kNotInLevel = 0xFFFF;

// Virtual functions of fragInst
const int kLosesCacheEntry = 42;  // @ 0x8211ECC0  called for an own instance
const int kKeepsCacheEntry = 44;  // @ 0x821212B0
const int kBeforeReset = 51;      // empty in fragInst
const int kAfterReset = 52;       // @ 0x82121488

// In the manager of breakable objects
const uint32_t kManagerView = 0x20;         // the view that instances are tested with
const uint32_t kManagerCamera = 0x100;
const uint32_t kManagerClock = 0x2F0;       // pointer to an object with the number of the frame at +8
const uint32_t kManagerOnNewInst = 0x31C;   // phFunctor

const uint32_t kViewPlanes = 0x1B0;  // phVec4[6]; the distance is in w
const int kViewPlaneCount = 6;

phSimulator* Simulator() {
    return static_cast<phSimulator*>(g_phSimulatorPtr);
}

uint32_t CurrentFrame() {
    return FieldAt<uint32_t>(PointerAt(g_creatureManager, kManagerClock), 8);
}

const fragTypeLayout* GetType(const fragInstLayout* inst) {
    const uint32_t type =
        inst->m_pTypeHolder != 0 ? FieldAt<uint32_t>(phGuestPtr(inst->m_pTypeHolder), 0x18) : inst->m_pType;
    return phGuestPtr<const fragTypeLayout>(type);
}

const fragTypeChildLayout* GetChild(const fragTypeLayout* type, int index) {
    return phGuestPtr<const fragTypeChildLayout>(phGuestPtr<const uint32_t>(type->m_pChildren)[index]);
}

/** `missing` is the address of a pointer to the bits. */
bool IsMissing(uint32_t missing, int child) {
    const uint32_t* bits = phGuestPtr<const uint32_t>(*phGuestPtr<const uint32_t>(missing));
    return (bits[child >> 5] & (1u << (child & 31))) != 0;
}

bool IsVisible(const uint8_t* view, const phVec4& centre, float radius) {
    const phVec4* planes = reinterpret_cast<const phVec4*>(view + kViewPlanes);
    for (int i = 0; i < kViewPlaneCount; i++) {
        if (phDot3(planes[i], centre) - planes[i].w > radius) {
            return false;
        }
    }
    return true;
}

void ReleaseBound(uint32_t* bound) {
    if (*bound != 0) {
        phBound_Release(phGuestPtr(*bound), 1);
    }
    *bound = 0;
}

void ReleaseArchetype(uint32_t archetype) {
    if (archetype != 0) {
        phArchetype_Release(phGuestPtr<phArchetypeRef>(archetype), true);
    }
}

float BoundRadius(const fragInstLayout* inst) {
    const phArchetype* archetype = phGuestPtr<const phArchetype>(inst->m_pArchetype);
    return phGuestPtr<const phBoundLayout>(archetype->m_pBound)->m_radiusAboutCentroid;
}

}  // namespace

// ── Lists ───────────────────────────────────────────────────────────────────

template <class Entry> void fragList<Entry>::InsertAfterLast(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    if (m_pLast != 0) {
        const uint32_t last = m_pLast;
        fragListLinks* lastLinks = phGuestPtr<Entry>(last)->GetLinks();
        links->m_pNext = lastLinks->m_pNext;
        if (links->m_pNext != 0) {
            phGuestPtr<Entry>(links->m_pNext)->GetLinks()->m_pPrevious = AddressOf(entry);
        } else {
            m_pLast = AddressOf(entry);
        }
        lastLinks->m_pNext = AddressOf(entry);
        links->m_pPrevious = last;
    } else {
        m_pLast = AddressOf(entry);
        m_pFirst = AddressOf(entry);
        links->m_pPrevious = 0;
        links->m_pNext = 0;
    }
    m_count++;
}

template <class Entry> void fragList<Entry>::InsertBeforeFirst(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    if (m_pLast != 0) {
        const uint32_t first = m_pFirst;
        fragListLinks* firstLinks = phGuestPtr<Entry>(first)->GetLinks();
        links->m_pPrevious = firstLinks->m_pPrevious;
        if (links->m_pPrevious != 0) {
            phGuestPtr<Entry>(links->m_pPrevious)->GetLinks()->m_pNext = AddressOf(entry);
        } else {
            m_pFirst = AddressOf(entry);
        }
        firstLinks->m_pPrevious = AddressOf(entry);
        links->m_pNext = first;
    } else {
        m_pLast = AddressOf(entry);
        m_pFirst = AddressOf(entry);
        links->m_pPrevious = 0;
        links->m_pNext = 0;
    }
    m_count++;
}

/** For the entries of the cache @ 0x82126858 | size: 0x84; inline for nodes */
template <class Entry> Entry* fragList<Entry>::Remove(Entry* entry) {
    fragListLinks* links = entry->GetLinks();
    const uint32_t previous = links->m_pPrevious;
    const uint32_t next = links->m_pNext;
    if (next != 0) {
        phGuestPtr<Entry>(next)->GetLinks()->m_pPrevious = previous;
    } else {
        m_pLast = previous;
    }
    if (previous != 0) {
        phGuestPtr<Entry>(previous)->GetLinks()->m_pNext = next;
    } else {
        m_pFirst = next;
    }
    links->m_pPrevious = 0;
    links->m_pNext = 0;
    m_count--;
    return phGuestPtr<Entry>(previous);
}

template struct fragList<fragCacheEntry>;
template struct fragList<fragCacheNode>;

// ── Map ─────────────────────────────────────────────────────────────────────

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
            nodes[i].m_unk04 = 0;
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
        phFunctor* onNewInst = reinterpret_cast<phFunctor*>(static_cast<uint8_t*>(g_creatureManager) + kManagerOnNewInst);
        typedef void (*Invoke)(phFunctor*, void*);
        reinterpret_cast<Invoke>(static_cast<uintptr_t>(onNewInst->m_pInvoke))(
            onNewInst, &phGuestPtr<fragCacheEntry>(m_pEntries)[i].m_ownInst);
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
    const uint8_t* view = static_cast<const uint8_t*>(g_creatureManager) + kManagerView;
    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_entries.m_pFirst);
    for (uint32_t i = 0; taken == nullptr && i < m_usedCount; i++) {
        if (canTake(entry)) {
            const fragInstLayout* inst = phGuestPtr<const fragInstLayout>(entry->m_pInst);
            if (!IsVisible(view, inst->m_viewCentre, inst->m_viewRadius)) {
                taken = entry;
            }
        }
        entry = phGuestPtr<fragCacheEntry>(entry->m_links.m_pNext);
    }

    if (taken == nullptr) {
        void* camera = static_cast<uint8_t*>(g_creatureManager) + kManagerCamera;
        float least = FLT_MAX;
        entry = phGuestPtr<fragCacheEntry>(m_entries.m_pFirst);
        for (uint32_t i = 0; i < m_usedCount; i++) {
            if (canTake(entry)) {
                const float size =
                    pongCreatureInst_1328_2hr(phGuestPtr(entry->m_pInst), 0.00333333341f, 0, &camera, 1);
                if (size < least) {
                    least = size;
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
    entry->m_nodes.m_pFirst = 0;
    entry->m_nodes.m_pLast = 0;
    entry->m_nodes.m_count = 0;
    entry->m_unk010 = 0;
    phArchetypeDamp::Construct(&entry->m_archetype);
    ke_D220(&entry->m_ownInst, nullptr, g_identityMatrixRef, 0);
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
        if (m_pConstraints[i] != 0) {
            simulator->Contacts()->ReleaseConstraint(phGuestPtr<phPointConstraint>(m_pConstraints[i]));
        }
    }
    if (m_pUpdateObject != 0) {
        simulator->RemoveEntry(phGuestPtr(m_pUpdateObject));
    }

    for (int i = 0; i < GetType(phGuestPtr<const fragInstLayout>(m_pInst))->m_childCount; i++) {
        uint32_t* players = phGuestPtr<uint32_t>(m_pEventPlayers);
        if (players[i] != 0) {
            evtPlayer_Stop(phGuestPtr<evtPlayerLayout>(players[i]), 1.0f);
            phGuestPtr<uint32_t>(m_pEventPlayers)[i] = 0;
        }
    }
    if (m_pSkeleton != 0) {
        AnimSkeletonData_Release(static_cast<AnimSkeletonData*>(PointerAt(phGuestPtr(m_pSkeleton), 4)));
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
            pongCreatureInst_F060_g(inst);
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
                static_cast<phLevelNew*>(lbl_826065E4)->UpdateRadius(inst->m_levelIndex, oldRadius);
            }
            phGuestVCall<kAfterReset>(phGuestPtr(m_pInst));
        }
    }

    for (fragCacheNode* node = phGuestPtr<fragCacheNode>(m_nodes.m_pLast); node != nullptr;) {
        fragCacheNode* previous = m_nodes.Remove(node);
        fragNodePool* pool = phGuestPtr<fragNodePool>(node->m_pPool);
        node->m_pNextFree = pool->m_pFirstFree;
        pool->m_pFirstFree = AddressOf(node);
        pool->m_freeCount++;
        node = previous;
    }
    ReleaseBound(&m_archetype.m_pBound);
    m_unk010 = 0;
    m_pInst = 0;
}

/** fragCacheEntry::HasTurningChildren @ 0x82127C48 (was pongCreatureInst_7C48_p46) | size: 0x108 */
bool fragCacheEntry::HasTurningChildren() const {
    const fragTypeLayout* type = GetType(phGuestPtr<const fragInstLayout>(m_pInst));
    const fragDrawableLayout* drawable = phGuestPtr<const fragDrawableLayout>(type->m_pCommonDrawable);
    if (drawable == nullptr || drawable->m_pSkeletonData == 0) {
        return false;
    }
    const uint32_t bones = FieldAt<uint32_t>(phGuestPtr(drawable->m_pSkeletonData), 0);
    const uint32_t kBoneSize = 0xC0;

    bool foundOne = false;
    for (int i = 0; i < type->m_childCount; i++) {
        if (IsMissing(m_pMissingChildren, i)) {
            continue;
        }
        const int16_t bone = GetChild(type, i)->m_boneIndex;
        bool x, y, z;
        if (util_84E0(phGuestPtr(bones + bone * kBoneSize), &x, &y, &z)) {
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
    pongCreatureInst_E828_v12(phGuestPtr(m_pBound), 0);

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
        if (IsMissing(m_pMissingChildren, i)) {
            continue;
        }
        const bool damaged = phGuestPtr<const float>(m_pDamageHealth)[i] <= 0.0f;
        inertias[i] = phGuestPtr<const phVec4>(damaged ? type->m_pDamagedInertias : type->m_pPristineInertias)[i];
        masses[i] = damaged ? GetChild(type, i)->m_damagedMass : GetChild(type, i)->m_pristineMass;
    }
    alignas(16) phVec4 inertia;
    phBoundComposite_SumInertia(&inertia, phGuestPtr(m_archetype.m_pBound), 0.0f, masses, inertias);
    phGuestVCall<14>(&m_archetype, AddressOf(&inertia));  // phArchetypePhys::SetAngInertia
}

// ── Types ───────────────────────────────────────────────────────────────────

/** fragDamage_GetMass @ 0x82127340 (was pongCreatureInst_7340_w) | size: 0xA4 */
float fragDamage_GetMass(const void* /*unused*/, const void* type, const uint32_t* damage) {
    const fragTypeLayout* layout = static_cast<const fragTypeLayout*>(type);
    float mass = 0.0f;
    for (int i = 0; i < layout->m_childCount; i++) {
        if (IsMissing(damage[2], i)) {
            continue;
        }
        const bool damaged = phGuestPtr<const float>(damage[0])[i] <= 0.0f;
        const fragTypeChildLayout* child = GetChild(layout, i);
        mass += damaged ? child->m_damagedMass : child->m_pristineMass;
    }
    return mass;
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
