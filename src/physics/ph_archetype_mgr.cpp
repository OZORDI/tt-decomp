/**
 * ph_archetype_mgr.cpp — rage::phArchetypeMgr and CreatePhysicsInstance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_update_object.hpp"

#include <string.h>

extern "C" {
int _snprintf(char* buffer, size_t size, const char* format, ...);  // @ 0x820C0B40
}

// String hash map used by the manager. Not decompiled.
extern void* ph_6FC8(void* map, const char* name);                     // Find @ 0x82176FC8
extern bool atSingleton_6B60_g(void* map, const char* name, void* value);  // Insert @ 0x82176B60
extern bool rage_6D50(void* map, const char* name);                    // Remove @ 0x82176D50
extern void* game_64E0(int bucketCount, int unknown2, int unknown3, int unknown4, int unknown5);  // new map @ 0x821764E0
extern void rage_6788(void* map, int bucketCount);                     // empties the map @ 0x82176788
extern "C" void rage_88D8(void* map, int unknown);                     // deletes the map @ 0x820C88D8

extern void* ph_C3C0(const char* name);  // loads a bound file @ 0x8228C3C0

// Mass and angular inertia of a triangle mesh @ 0x82411C18
extern void ph_1C18(int unknown, const phVec4* vertices, const phPolygonLayout* polygons, uint32_t polygonCount,
                    const phVec4* cgOffset, float* outMass, float* outInertia, int unknown2, int unknown3,
                    float density);

extern void phInst_SetArchetype(void* instance, void* archetype);              // @ 0x822C9030 (was pongCreatureInst_9030_g)

struct phArchetypeRef;  // an archetype
int phArchetype_Release(phArchetypeRef* archetype, bool destroy);  // @ 0x822C9D98, in pong_creature_inst.cpp

extern rage::phArchetypeMgr* g_phArchetypeMgr;  // @ 0x826065EC
extern float g_phDefaultDensity;                // @ 0x825C4890  0.3, relative to water

namespace rage {

namespace {

const float kWaterDensity = 1000.0f;
const float kSphereMassFactor = 4188.7798f;    // 4/3 pi * 1000
const float kCylinderMassFactor = 3141.5928f;  // pi * 1000
const int kNameBufferSize = 256;
const int kDefaultCapacity = 400;

const uint32_t kVtableBase = 0x820276C4;
const uint32_t kVtableArchetypeMgr = 0x82059F18;

/**
 * While this object exists the thread allocates from its base heap: the
 * thread-local block holds the current heap, the base heap, a nesting depth and
 * the heap to go back to.
 */
class BaseHeapScope {
public:
    BaseHeapScope() : m_heaps(phGuestPtr<HeapSelection>(g_sda_base[0])) {
        if (m_heaps->m_pCurrent == m_heaps->m_pBase) {
            m_heaps->m_depth++;
        } else {
            m_heaps->m_pPrevious = m_heaps->m_pCurrent;
            m_heaps->m_pCurrent = m_heaps->m_pBase;
        }
    }

    ~BaseHeapScope() {
        if (m_heaps->m_depth != 0) {
            m_heaps->m_depth--;
        } else {
            m_heaps->m_pCurrent = m_heaps->m_pPrevious;
            m_heaps->m_pPrevious = 0;
        }
    }

    BaseHeapScope(const BaseHeapScope&) = delete;
    BaseHeapScope& operator=(const BaseHeapScope&) = delete;

private:
    struct HeapSelection {
        uint32_t m_unk00;      // +0x00
        uint32_t m_pCurrent;   // +0x04
        uint32_t m_pBase;      // +0x08
        int32_t  m_depth;      // +0x0C
        uint32_t m_pPrevious;  // +0x10
    };

    HeapSelection* m_heaps;
};

phArchetype* ArchetypeOf(const phArchetypeMgr::Entry* entry) {
    return phGuestPtr<phArchetype>(entry->m_pArchetype);
}

/** Drops one reference; `destroy` deletes the archetype with the last one. */
void Release(phArchetype* archetype, bool destroy) {
    phArchetype_Release(reinterpret_cast<phArchetypeRef*>(archetype), destroy);
}

/** Writes `name`, or `name` followed by the first free number, to `out`. */
void MakeUniqueName(const phArchetypeMgr* manager, const char* name, char (&out)[kNameBufferSize]) {
    out[kNameBufferSize - 1] = '\0';
    strncpy(out, name, kNameBufferSize - 1);
    for (int suffix = 1;; suffix++) {
        const void* entry = ph_6FC8(phGuestPtr(manager->m_pNameMap), out);
        if (entry == nullptr || static_cast<const phArchetypeMgr::Entry*>(entry)->m_pArchetype == 0) {
            return;
        }
        _snprintf(out, kNameBufferSize - 1, "%s_%i", name, suffix);
    }
}

} // namespace

/** phArchetypeMgr::Create (game_D600) @ 0x822DD600 | size: 0xE4 — makes the global manager, with 400 entries */
phArchetypeMgr* phArchetypeMgr::Create() {
    phArchetypeMgr* manager = static_cast<phArchetypeMgr*>(phHeap_Allocate(sizeof(phArchetypeMgr)));
    if (manager != nullptr) {
        manager->m_pVtable = kVtableArchetypeMgr;
        phArchetype::Construct(&manager->m_default);
        manager->m_pEntries = 0;
        manager->m_capacity = kDefaultCapacity;
        manager->m_pNameMap = AddressOf(game_64E0(kDefaultCapacity, 0, 0x20, 0, 0));
        if (g_phBoundRefCounting != 0) {
            manager->m_default.m_refCount++;
        }
        manager->Init(kDefaultCapacity);
    }
    g_phArchetypeMgr = manager;
    return manager;
}

/** phArchetypeMgr::ScalarDestructor @ 0x822DD6E8 | size: 0x68 | slot 0 */
phArchetypeMgr* phArchetypeMgr::ScalarDestructor(uint32_t flags) {
    m_pVtable = kVtableArchetypeMgr;
    Clear();
    Release(&m_default, false);
    m_default.Destruct();
    m_pVtable = kVtableBase;
    if ((flags & 1) != 0) {
        rage_free(this);
    }
    return this;
}

/** phArchetypeMgr::Init (game_D750) @ 0x822DD750 | size: 0x11C — the table always gets 400 entries */
void phArchetypeMgr::Init(int capacity) {
    (void)capacity;
    Clear();
    m_capacity = kDefaultCapacity;
    void* map = phGuestPtr(m_pNameMap);
    FieldAt<uint8_t>(map, 2) = 0;
    rage_6788(map, kDefaultCapacity);

    {
        BaseHeapScope heap;
        m_pEntries = AddressOf(phHeap_Allocate(phHeap_ArraySize(m_capacity, sizeof(Entry))));
    }
    Entry* entries = phGuestPtr<Entry>(m_pEntries);
    for (int i = 0; i < m_capacity; i++) {
        entries[i].m_pName = 0;
        entries[i].m_pArchetype = 0;
    }
}

/**
 * phArchetypeMgr::Clear (phArchetypeMgr_D870_w) @ 0x822DD870 | size: 0x218
 *
 * Releases the archetypes and frees the table and the name map, whose pointer
 * stays. Also takes this manager out of the global pointer.
 */
void phArchetypeMgr::Clear() {
    if (Entry* entries = phGuestPtr<Entry>(m_pEntries)) {
        for (int i = 0; i < m_capacity; i++) {
            if (phArchetype* archetype = ArchetypeOf(&entries[i])) {
                Release(archetype, true);
            }
        }
        if (m_pNameMap != 0) {
            rage_88D8(phGuestPtr(m_pNameMap), 1);
        }
        for (int i = 0; i < m_capacity; i++) {
            {
                BaseHeapScope heap;
                phHeap_Free(phGuestPtr(entries[i].m_pName));
            }
            entries[i].m_pName = 0;
            entries[i].m_pArchetype = 0;
        }
        {
            BaseHeapScope heap;
            phHeap_Free(entries);
        }
        m_pEntries = 0;
    }
    if (g_phArchetypeMgr == this) {
        g_phArchetypeMgr = nullptr;
    }
}

/**
 * phArchetypeMgr::Get (ph_DA88) @ 0x822DDA88 | size: 0x108
 *
 * Returns the archetype with this name, making it from the bound file if needed.
 * A name whose bound cannot be loaded is stored with the default archetype, for
 * which this returns null. Bit 6 of the collision flags silences the message.
 */
phArchetype* phArchetypeMgr::Get(const char* name) {
    const Entry* entry = static_cast<const Entry*>(ph_6FC8(phGuestPtr(m_pNameMap), name));
    if (entry != nullptr && entry->m_pArchetype != 0) {
        phArchetype* archetype = ArchetypeOf(entry);
        return archetype == &m_default ? nullptr : archetype;
    }

    void* bound = ph_C3C0(name);
    if (bound != nullptr) {
        const int type = phGuestVCall<26, bool>(bound) ? PH_ARCHETYPE_PHYS : PH_ARCHETYPE_BASE;
        return LoadOrCreate(bound, name, g_phDefaultDensity, type);
    }
    if ((g_phCollisionFlags & 0x40) == 0) {
        nop_8240E6D0("phArchetypeMgr:GetArchetype - unable to load bound file '%s'", name);
    }
    Add(&m_default, name);
    return nullptr;
}

/**
 * phArchetypeMgr::LoadOrCreate (ph_DB90) @ 0x822DDB90 | size: 0xFC
 *
 * Takes over the caller's reference to the bound. An archetype made here gets
 * its mass from the bound, except for the base type, which has none.
 */
phArchetype* phArchetypeMgr::LoadOrCreate(void* bound, const char* name, float density, int type) {
    phArchetype* archetype = phArchetype::Load(name, bound);
    if (archetype == nullptr) {
        archetype = phArchetype_CreateByType(type);
        if (type == PH_ARCHETYPE_PHYS || type == PH_ARCHETYPE_DAMP) {
            SetMassFromBound(archetype, bound, density);
        }
    }
    archetype->SetBound(bound);
    phBound_Release(bound, 1);
    return Add(archetype, name);
}

/** phArchetypeMgr::AddWithUniqueName (ph_DC90) @ 0x822DDC90 | size: 0x94 */
phArchetype* phArchetypeMgr::AddWithUniqueName(phArchetype* archetype, const char* name) {
    char uniqueName[kNameBufferSize];
    MakeUniqueName(this, name, uniqueName);
    return Add(archetype, uniqueName);
}

/**
 * phArchetypeMgr::AllocateEntry (ph_DD28) @ 0x822DDD28 | size: 0x14C
 *
 * Gives the first free entry a copy of the name and adds it to the name map. Null
 * when every entry is in use.
 */
phArchetypeMgr::Entry* phArchetypeMgr::AllocateEntry(const char* name) {
    Entry* entries = phGuestPtr<Entry>(m_pEntries);
    for (int i = 0; i < m_capacity; i++) {
        Entry* entry = &entries[i];
        if (entry->m_pArchetype != 0) {
            continue;
        }

        const uint32_t size = static_cast<uint32_t>(strlen(name)) + 1;
        char* copy;
        {
            BaseHeapScope heap;
            rage_free(phGuestPtr(entry->m_pName));
            copy = static_cast<char*>(rage_Alloc(size));
            entry->m_pName = AddressOf(copy);
        }
        memcpy(copy, name, size);
        atSingleton_6B60_g(phGuestPtr(m_pNameMap), name, entry);
        return entry;
    }
    return nullptr;
}

/**
 * phArchetypeMgr::Remove (rage_DE78) @ 0x822DDE78 | size: 0x194
 *
 * Frees one entry. For a composite bound the entries of its parts, named
 * "<name><part number>", are freed first. Returns whether the name was in the map.
 */
bool phArchetypeMgr::Remove(int index) {
    Entry* entries = phGuestPtr<Entry>(m_pEntries);
    const phBoundLayout* bound = phGuestPtr<const phBoundLayout>(ArchetypeOf(&entries[index])->m_pBound);
    if (bound->m_type == PH_BOUND_COMPOSITE) {
        const int partCount = static_cast<const phBoundCompositeLayout*>(bound)->m_childCount;
        for (int part = partCount - 1; part >= 0; part--) {
            char partName[0x40];
            _snprintf(partName, sizeof partName, "%s%i", phGuestPtr<const char>(entries[index].m_pName), part);
            for (int i = 0; i < m_capacity; i++) {
                const char* name = phGuestPtr<const char>(entries[i].m_pName);
                if (name != nullptr && strcmp(partName, name) == 0) {
                    Remove(i);
                    break;
                }
            }
        }
    }

    Entry* entry = &entries[index];
    const bool removed = rage_6D50(phGuestPtr(m_pNameMap), phGuestPtr<const char>(entry->m_pName));
    if (removed) {
        {
            BaseHeapScope heap;
            rage_free(phGuestPtr(entry->m_pName));
        }
        entry->m_pName = 0;
        entry->m_pArchetype = 0;
    }
    return removed;
}

/** phArchetypeMgr::Add (ph_E010) @ 0x822DE010 | size: 0x74 — null when the table is full */
phArchetype* phArchetypeMgr::Add(phArchetype* archetype, const char* name) {
    Entry* entry = AllocateEntry(name);
    if (entry == nullptr) {
        return nullptr;
    }
    entry->m_pArchetype = AddressOf(archetype);
    if (g_phBoundRefCounting != 0) {
        archetype->m_refCount++;
    }
    return archetype;
}

/**
 * phArchetypeMgr::SetMassFromBound (ph_E088) @ 0x822DE088 | size: 0x254
 *
 * Computes the mass and angular inertia of a solid of the bound's shape. The
 * density is relative to water. Without a bound, or for a grid, ribbon or type 8,
 * both are one.
 */
void phArchetypeMgr::SetMassFromBound(phArchetype* archetype, const void* bound, float density) {
    float mass = 1.0f;
    phVec4 inertia;  // w is only written for a sphere or composite
    inertia.x = inertia.y = inertia.z = 1.0f;

    switch (bound != nullptr ? static_cast<const phBoundLayout*>(bound)->m_type : uint8_t(PH_BOUND_UNSET)) {
    case PH_BOUND_SPHERE: {
        const float radius = static_cast<const phBoundLayout*>(bound)->m_radiusAboutCentroid;
        const float radiusSq = radius * radius;
        mass = radiusSq * radius * density * kSphereMassFactor;
        inertia = phSplat(radiusSq * mass * 0.4f);
        break;
    }
    case PH_BOUND_CAPSULE: {
        const phBoundCapsuleLayout* capsule = static_cast<const phBoundCapsuleLayout*>(bound);
        const float radius = capsule->m_radius.x;
        const float length = capsule->m_length.x;
        mass = (radius * 1.3333333f + length) * radius * radius * density * kCylinderMassFactor;
        phBound_CapsuleInertia(mass, radius, length, &inertia.x);
        break;
    }
    case PH_BOUND_BOX: {
        const phBoundLayout* box = static_cast<const phBoundLayout*>(bound);
        const phVec4 size = box->m_boxMax - box->m_boxMin;
        const float xx = size.x * size.x;
        const float yy = size.y * size.y;
        const float zz = size.z * size.z;
        mass = size.x * size.y * size.z * density * kWaterDensity;
        inertia.x = (zz + yy) * mass * (1.0f / 12.0f);
        inertia.y = (zz + xx) * mass * (1.0f / 12.0f);
        inertia.z = (yy + xx) * mass * (1.0f / 12.0f);
        break;
    }
    case PH_BOUND_GEOMETRY:
    case PH_BOUND_OCTREE:
    case PH_BOUND_QUADTREE: {
        const phBoundGeometryLayout* mesh = static_cast<const phBoundGeometryLayout*>(bound);
        ph_1C18(0, phGuestPtr<const phVec4>(mesh->m_pVertices), phGuestPtr<const phPolygonLayout>(mesh->m_pPolygons),
                mesh->m_polygonCount, &mesh->m_cgOffset, &mass, &inertia.x, 0, 0, density);
        break;
    }
    case PH_BOUND_COMPOSITE: {
        mass = phGuestVCall<8, float>(const_cast<void*>(bound)) * density * kWaterDensity;
        phVec4 result;
        memcpy(&inertia, phBound_CalcInertia(bound, mass, &result.x), sizeof inertia);
        break;
    }
    default:
        break;
    }

    phGuestVCall<13>(archetype, mass);
    phGuestVCall<14>(archetype, &inertia);
}

} // namespace rage

/**
 * CreatePhysicsInstance @ 0x8227F6A8 | size: 0x168
 *
 * Adds an object to the demo world: loads the entity asset, gives its bound
 * (+0xD4 of the drawable) an archetype under a unique name, assigns that to the
 * physics instance and passes the instance to slot 6 of the level.
 */
extern "C" void* CreatePhysicsInstance(void* world, void* instance, void* assetName) {
    const char* asset = static_cast<const char*>(assetName);
    phDemoObject* object = phDemoWorld_AddObject(world);
    object->m_pDrawable = 0;
    phDemoObject_Load(object, asset);

    void* bound = PointerAt(phGuestPtr<void>(object->m_pDrawable), 0xD4);
    rage::phArchetypeMgr* manager = g_phArchetypeMgr;
    char name[rage::kNameBufferSize];
    rage::MakeUniqueName(manager, asset, name);

    rage::phArchetype* archetype = rage::phArchetype::Load(name, bound);
    if (archetype == nullptr) {
        archetype = phArchetype_CreateByType(rage::PH_ARCHETYPE_PHYS);
        manager->SetMassFromBound(archetype, bound, g_phDefaultDensity);
    }
    archetype->SetBound(bound);
    phBound_Release(bound, 1);
    phInst_SetArchetype(instance, manager->Add(archetype, name));

    phDemoObject_SetInstance(object, instance, &FieldAt<phMat44>(instance, 0x10));
    phGuestVCall<6>(PointerAt(PointerAt(world, 0x14), 4), phGuestPtr<void>(object->m_pInstance));
    object->m_updateMode = PH_UPDATE_ACTIVE;
    return object;
}
