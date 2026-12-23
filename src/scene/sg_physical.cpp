/**
 * sg_physical.cpp — sgPhysicalObject, a node with a physics object
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "sg_physical.hpp"

#include <new>

#include "game/camera/pong_camera.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_demo_world.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_heap.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

extern void* g_physicsSystem;                   // @ 0x82606568  the current phDemoWorld
extern rage::phArchetypeMgr* g_phArchetypeMgr;  // @ 0x826065EC
extern void* g_pCameraMgr;                      // @ 0x8260641C  the camera machine
extern void* g_pDrawBucketManager;              // @ 0x826064F4
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn

extern "C" void* CreatePhysicsInstance(void* physics, rage::phInst* instance, void* name);     // @ 0x8227F6A8
extern "C" void* CreateSimplePhysicsInstance(void* physics, rage::phInst* instance);           // @ 0x8227F810

namespace {

phDemoWorld* World() {
    return static_cast<phDemoWorld*>(g_physicsSystem);
}

phDemoObject* ObjectOf(const sgPhysicalObject& node) {
    return phGuestPtr<phDemoObject>(node.m_pObject);
}

uint32_t ReadWord(uint32_t address, uint32_t offset) {
    return FieldAt<uint32_t>(phGuestPtr(address), offset);
}

uint32_t GetDrawMatrix(const phDemoObject* object) {
    if (object->m_pCloth != 0) {
        const uint32_t part = ReadWord(object->m_pCloth, 0x0C);
        return ReadWord(ReadWord(part, 0x40), 0x14) + ReadWord(part, 0x44) * sizeof(phMat44);
    }
    return object->m_pMatrixOverride != 0
        ? object->m_pMatrixOverride
        : phGuestAddress(&phGuestPtr<rage::phInst>(object->m_pInstance)->m_matrix);
}

}  // namespace

// ── Constructors and destructor ─────────────────────────────────────────────

/** sgPhysicalObject::sgPhysicalObject @ 0x823D99A0 | size: 0x104 (was game_99A0) */
sgPhysicalObject::sgPhysicalObject(const rage::ResourceMap& map)
    : sgRMDrawable(map), m_isFixed(m_isFixed), m_isVisible(m_isVisible), m_hasOwnArchetype(m_hasOwnArchetype),
      m_pInstance(m_pInstance), m_pArchetype(m_pArchetype), m_pObject(m_pObject) {
    rage::phArchetype_PlacePointer(map, m_pArchetype);
    rage::Relocate(m_pObject, map);
    if (m_pObject != 0)
        new (ObjectOf(*this)) phDemoObject(map);
    rage::Relocate(m_pInstance, map);
}

/** sgPhysicalObject::~sgPhysicalObject @ 0x823D90A0 | size: 0xBC (was game_90A0) */
sgPhysicalObject::~sgPhysicalObject() {
    if (g_physicsSystem != nullptr) {
        RemoveFromLevel();
        if (m_pObject != 0)
            delete ObjectOf(*this);
    }
    if (m_pArchetype != 0)
        delete phGuestPtr<rage::phArchetype>(m_pArchetype);
}

// ── Type and fields ─────────────────────────────────────────────────────────

/** sgPhysicalObject::GetTypeName @ 0x823D9090 | size: 0xC */
const char* sgPhysicalObject::GetTypeName() const {
    return "sgPhysicalObject";
}

/** The same function as GetTypeName in the original. */
const char* sgPhysicalObject::GetName() const {
    return "sgPhysicalObject";
}

/** sgPhysicalObject::IsType @ 0x823D9048 | size: 0x48 */
bool sgPhysicalObject::IsType(uint32_t typeId) const {
    return typeId == TYPE_SG_PHYSICAL_OBJECT || sgRMDrawable::IsType(typeId);
}

/** sgPhysicalObject::RegisterFields @ 0x823D94C0 | size: 0x4C */
void sgPhysicalObject::RegisterFields() {
    sgRMDrawable::RegisterFields();
    RegisterSerializedField(this, "Fixed", &m_isFixed, &g_boolFieldType, 0);
}

// ── Creation ────────────────────────────────────────────────────────────────

/** sgPhysicalObject::Initialize @ 0x823D9160 | size: 0x68 (was lvlTableTop_vfn_23) */
void sgPhysicalObject::Initialize() {
    CreateInstance();
    if (m_isFixed)
        CreateFixedObject();
    else
        CreateObject();
}

/**
 * sgPhysicalObject::CreateInstance @ 0x823D9708 | size: 0x150
 *
 * If there is an archetype with the name of the node already, the node gets a
 * copy of it.
 */
void sgPhysicalObject::CreateInstance() {
    auto* const instance = static_cast<rage::phInst*>(NewInstance());
    m_pInstance = AddressOf(instance);
    instance->m_matrix = m_matrix;
    instance->SetLastMatrix(&m_matrix);
    if (m_hasOwnArchetype)
        return;

    fiAssetManager_PushFolder(&g_assetManager, "$/bound");
    const auto* const entry = static_cast<const rage::phArchetypeMgr::Entry*>(
        phGuestPtr<atStringMap>(g_phArchetypeMgr->m_pNameMap)->Find(m_pName));
    rage::phArchetype* archetype;
    if (entry != nullptr && entry->m_pArchetype != 0) {
        archetype = new rage::phArchetypePhys;
        archetype->CopyFrom(phGuestPtr<rage::phArchetype>(entry->m_pArchetype));
        g_phArchetypeMgr->AddWithUniqueName(archetype, m_pName);
    } else {
        archetype = g_phArchetypeMgr->Get(m_pName);
    }
    --g_assetManager.m_folderDepth;
    m_pArchetype = AddressOf(archetype);
    phGuestPtr<rage::phInst>(m_pInstance)->SetArchetype(archetype);
}

/** sgPhysicalObject::NewInstance @ 0x823D9858 | size: 0x64 */
void* sgPhysicalObject::NewInstance() {
    return new rage::phInst;
}

/** sgPhysicalObject::CreateFixedObject @ 0x823D98C0 | size: 0x7C */
void sgPhysicalObject::CreateFixedObject() {
    auto* const instance = phGuestPtr<rage::phInst>(m_pInstance);
    if (m_hasOwnArchetype) {
        m_pObject    = AddressOf(CreatePhysicsInstance(g_physicsSystem, instance, m_pName));
        m_pArchetype = instance->m_pArchetype;
    } else {
        void* const object = CreateSimplePhysicsInstance(g_physicsSystem, instance);
        m_pObject = AddressOf(object);
        static_cast<phDemoObject*>(object)->Load(m_pName);
    }
}

/** sgPhysicalObject::CreateObject @ 0x823D9940 | size: 0x60 */
void sgPhysicalObject::CreateObject() {
    const uint32_t stays = StaysInLevel();
    m_pObject = AddressOf(World()->CreateObject(m_pName, &m_matrix, 0, stays, phGuestPtr<rage::phInst>(m_pInstance)));
}

// ── Physics level ───────────────────────────────────────────────────────────

/** sgPhysicalObject::AddToLevel @ 0x823D95F8 | size: 0x110 (was game_95F8) */
void sgPhysicalObject::AddToLevel() {
    phDemoWorld* const world   = World();
    phDemoObject* const object = ObjectOf(*this);
    uint32_t* const objects    = phGuestPtr<uint32_t>(world->m_pObjects);
    if (m_isFixed) {
        int index = 0;
        while (index < world->m_maxObjects && objects[index] != 0)
            ++index;
        if (index >= world->m_objectCount)
            world->m_objectCount = index + 1;
        objects[index]  = AddressOf(object);
        object->m_unk84 = 0;
        world->Simulator()->Level()->AddFixed(phGuestPtr<rage::phInst>(object->m_pInstance));
        object->m_updateMode = PH_UPDATE_ACTIVE;
    } else {
        objects[world->m_objectCount++] = AddressOf(object);
        object->m_unk84 = 0;
        world->AddToSimulation(object, 0);
    }
    g_phArchetypeMgr->AddWithUniqueName(phGuestPtr<rage::phArchetype>(m_pArchetype), m_pName);
}

/** sgPhysicalObject::RemoveFromLevel @ 0x823D9510 | size: 0xE4 (was game_9510) */
void sgPhysicalObject::RemoveFromLevel() {
    if (phDemoWorld* const world = World()) {
        const phDemoObject* const object = ObjectOf(*this);
        for (int i = 0; i < world->m_objectCount; ++i) {
            if (phGuestPtr<uint32_t>(world->m_pObjects)[i] != m_pObject)
                continue;
            uint16_t& levelIndex = phGuestPtr<rage::phInst>(object->m_pInstance)->m_levelIndex;
            world->Level()->RemoveAt(levelIndex);
            phGuestPtr<uint32_t>(world->m_pObjects)[i] = 0;
            levelIndex = rage::kInvalidLevelIndex;
            break;
        }
    }
    const auto* const entries = phGuestPtr<const rage::phArchetypeMgr::Entry>(g_phArchetypeMgr->m_pEntries);
    for (int i = 0; i < g_phArchetypeMgr->m_capacity; ++i) {
        if (entries[i].m_pArchetype == m_pArchetype) {
            g_phArchetypeMgr->Remove(i);
            break;
        }
    }
}

/** sgPhysicalObject::Reset @ 0x823D91C8 | size: 0x14 */
void sgPhysicalObject::Reset() {
    SetMatrix(m_matrix);
}

/** sgPhysicalObject::Restart @ 0x823D91E0 | size: 0x24 */
void sgPhysicalObject::Restart() {
    ObjectOf(*this)->Reset(rage::phLevel_Current(), rage::phSimulator_Current());
}

/** sgPhysicalObject::GetMatrix @ 0x823D9380 | size: 0x1C */
phMat44& sgPhysicalObject::GetMatrix() {
    return m_pInstance != 0 ? phGuestPtr<rage::phInst>(m_pInstance)->m_matrix : m_matrix;
}

/** sgPhysicalObject::SetMatrix @ 0x823D93A0 | size: 0xF8 */
void sgPhysicalObject::SetMatrix(const phMat44& matrix) {
    if (m_pInstance == 0) {
        m_matrix = matrix;
        return;
    }
    auto* const instance = phGuestPtr<rage::phInst>(m_pInstance);
    instance->m_matrix = matrix;
    instance->SetLastMatrix(&matrix);
    rage::phLevel_Current()->UpdateLocation(instance->m_levelIndex);
}

// ── Drawing ─────────────────────────────────────────────────────────────────

/** sgPhysicalObject::SetVisible @ 0x823D94B0 | size: 0x10 */
void sgPhysicalObject::SetVisible(bool isVisible) {
    m_isVisible = isVisible;
    ObjectOf(*this)->m_isVisible = isVisible;
}

/**
 * sgPhysicalObject::Draw @ 0x823D9208 | size: 0x130
 *
 * Queues the renderable for drawing if its drawable passes the visibility
 * test (slot 9). Slot 10 of the drawable gives the draw buckets.
 */
void sgPhysicalObject::Draw() {
    const phDemoObject* const object = ObjectOf(*this);
    if (object->m_pDrawable == 0)
        return;

    uint8_t byteResult = 0;
    float floatResult  = 0.0f;
    const cameraViewport* const viewport = static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera->m_pViewport;
    const auto& matrix = *phGuestPtr<const rage::cmMatrix34>(GetDrawMatrix(object));
    if (phGuestPtr<rmcDrawable>(object->m_pDrawable)->IsVisible(matrix, *viewport, byteResult, &floatResult) != 0) {
        m_sortKey = floatResult;
        m_unk08   = byteResult;
        const uint32_t bucketMask = phGuestPtr<rmcDrawable>(ObjectOf(*this)->m_pDrawable)->GetBucketMask(byteResult);
        pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), static_cast<pongRenderable*>(this), bucketMask);
    } else if (!m_isFixed) {
        OnAdded();
    }
}

/** sgPhysicalObject::DrawShadow @ 0x823D9368 | size: 0x14 */
void sgPhysicalObject::DrawShadow(bool useThirdLod, float scale) {
    ObjectOf(*this)->DrawShadow(useThirdLod, scale);
}

/** sgPhysicalObject::Draw @ 0x823D9338 | size: 0x2C */
void sgPhysicalObject::Draw(int bucket) {
    phDemoObject* const object = ObjectOf(*this);
    object->DrawMatrix(phGuestPtr<const phMat44>(object->m_pFrameMatrices) + g_phFrameCounter, bucket);
}

/** sgPhysicalObject::OnAdded @ 0x823D9498 | size: 0x14 */
void sgPhysicalObject::OnAdded() {
    ObjectOf(*this)->OnAdded();
}
