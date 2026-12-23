#include "sg_physical.hpp"

#include "physics/ph_archetype.hpp"
#include "physics/ph_demo_world.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_heap.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"

#include <new>

struct fiAssetManager;
struct pongDrawBucketManager;

extern void* g_physicsSystem;                   // @ 0x82606568  the current phDemoWorld
extern rage::phArchetypeMgr* g_phArchetypeMgr;  // @ 0x826065EC
extern void* lbl_826065E4;                      // @ 0x826065E4  the current level
extern void* g_phSimulatorPtr;                  // @ 0x825F5BD0
extern void* g_pCameraMgr;                      // @ 0x8260641C  the camera machine
extern void* g_pDrawBucketManager;              // @ 0x826064F4
extern uint32_t g_assetManager[];               // @ 0x825D0080  the depth of its folder stack is at +0x600
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn

extern "C" void rage_free(void* memory);        // @ 0x820C00C0
/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern "C" void RegisterSerializationField(void* object, const char* name, void* field, const void* type, int flags);
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);    // @ 0x822E2E60
/** @ 0x822278D8, in pong_render.cpp */
extern void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);
extern void phInst_SetArchetype(void* instance, void* archetype);                      // @ 0x822C9030
extern "C" void* CreatePhysicsInstance(void* physics, void* instance, void* name);     // @ 0x8227F6A8
extern "C" void* CreateSimplePhysicsInstance(void* physics, void* instance);           // @ 0x8227F810
namespace rage {
void* phInst_Construct(void* object);                                                  // @ 0x822C8F70
}

/** In the image it holds its own address. */
uint32_t g_sgPhysicalObject_typeId = 0;         // @ 0x825C2D74

namespace {

constexpr uint32_t kVtable           = 0x8204F35C;
constexpr uint32_t kRenderableVtable = 0x8204F408;

sgPhysicalObjectLayout* Layout(void* self) {
    return static_cast<sgPhysicalObjectLayout*>(self);
}

phDemoWorld* World() {
    return static_cast<phDemoWorld*>(g_physicsSystem);
}

phDemoObject* ObjectOf(const sgPhysicalObjectLayout* node) {
    return phGuestPtr<phDemoObject>(node->m_pObject);
}

const char* NameOf(const sgPhysicalObjectLayout* node) {
    return phGuestPtr<const char>(node->m_base.m_pName);
}

/** The object that belongs to the renderable at +0x60 of a node. */
phDemoObject* ObjectOfRenderable(void* renderable) {
    return ObjectOf(Layout(static_cast<uint8_t*>(renderable) - offsetof(sgPhysicalObjectLayout, m_pRenderableVtable)));
}

uint32_t ReadWord(uint32_t address, uint32_t offset) {
    return FieldAt<uint32_t>(phGuestPtr(address), offset);
}

uint32_t GetDrawMatrix(const phDemoObject* object) {
    if (object->m_pCloth != 0) {
        const uint32_t part = ReadWord(object->m_pCloth, 0x0C);
        return ReadWord(ReadWord(part, 0x40), 0x14) + ReadWord(part, 0x44) * sizeof(phMat44);
    }
    return object->m_pMatrixOverride != 0 ? object->m_pMatrixOverride : object->m_pInstance + 0x10;
}

}  // namespace

// ── Constructors and destructor ─────────────────────────────────────────────

/** sgPhysicalObject_Construct @ 0x8223FA58 | size: 0xC0 (was ph_ctor_FA58) */
void* sgPhysicalObject_Construct(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    node->m_base.m_node      = {};
    for (int row = 0; row < 3; ++row) {  // the fourth components are not set
        phVec4& axis = node->m_base.m_matrix.row[row];
        axis.x = row == 0 ? 1.0f : 0.0f;
        axis.y = row == 1 ? 1.0f : 0.0f;
        axis.z = row == 2 ? 1.0f : 0.0f;
    }
    node->m_base.m_matrix.row[3] = {};
    node->m_base.m_pName     = 0;
    node->m_base.m_pDrawable = 0;
    node->m_sortKey          = 0.0f;
    node->m_unk68            = 0;
    node->m_lightGroup       = -1;
    node->m_base.m_node.m_pVtable = kVtable;
    node->m_pRenderableVtable     = kRenderableVtable;
    node->m_isFixed          = 0;
    node->m_isVisible        = 1;
    node->m_hasOwnArchetype  = 0;
    node->m_pInstance        = 0;
    node->m_pArchetype       = 0;
    node->m_pObject          = 0;
    return self;
}

/** sgPhysicalObject_PlaceResource @ 0x823D99A0 | size: 0x104 (was game_99A0) */
void* sgPhysicalObject_PlaceResource(void* self, const rage::ResourceMap& map) {
    sgPhysicalObjectLayout* const node = Layout(self);
    sgRMDrawable_PlaceResource(self, map);
    node->m_sortKey    = 0.0f;
    node->m_unk68      = 0;
    node->m_lightGroup = -1;
    node->m_base.m_node.m_pVtable = kVtable;
    node->m_pRenderableVtable     = kRenderableVtable;
    rage::phArchetype_PlacePointer(map, node->m_pArchetype);
    rage::Relocate(node->m_pObject, map);
    if (node->m_pObject != 0)
        phDemoObject_Restore(ObjectOf(node), map);
    rage::Relocate(node->m_pInstance, map);
    return self;
}

/** sgPhysicalObject_Destruct @ 0x823D90A0 | size: 0xBC (was game_90A0) */
void sgPhysicalObject_Destruct(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    node->m_base.m_node.m_pVtable = kVtable;
    node->m_pRenderableVtable     = kRenderableVtable;
    if (g_physicsSystem != nullptr) {
        sgPhysicalObject_RemoveFromLevel(self);
        if (node->m_pObject != 0)
            phGuestVCall<2, void, uint32_t>(ObjectOf(node), 1);
    }
    if (node->m_pArchetype != 0)
        phGuestVCall<0, void, uint32_t>(phGuestPtr(node->m_pArchetype), 1);
    sgRMDrawable_ScalarDtor(self, 0);  // inlined in the original
}

// ── Type and fields ─────────────────────────────────────────────────────────

/** sgPhysicalObject_GetTypeName @ 0x823D9090 | size: 0xC */
const char* sgPhysicalObject_GetTypeName(const void*) {
    return "sgPhysicalObject";
}

/** sgPhysicalObject_IsType @ 0x823D9048 | size: 0x48 */
bool sgPhysicalObject_IsType(const void* self, uint32_t typeId) {
    return typeId == g_sgPhysicalObject_typeId || sgRMDrawable_IsType(self, typeId);
}

/** sgPhysicalObject_RegisterFields @ 0x823D94C0 | size: 0x4C */
void sgPhysicalObject_RegisterFields(void* self) {
    sgRMDrawable_RegisterFields(self);
    RegisterSerializationField(self, "Fixed", &Layout(self)->m_isFixed, &g_boolFieldType, 0);
}

// ── Creation ────────────────────────────────────────────────────────────────

/** sgPhysicalObject_Initialize @ 0x823D9160 | size: 0x68 (was lvlTableTop_vfn_23) */
void sgPhysicalObject_Initialize(void* self) {
    phGuestVCall<36>(self);
    if (Layout(self)->m_isFixed)
        phGuestVCall<39>(self);
    else
        phGuestVCall<40>(self);
}

/**
 * sgPhysicalObject_CreateInstance @ 0x823D9708 | size: 0x150
 *
 * If there is an archetype with the name of the node already, the node gets a
 * copy of it.
 */
void sgPhysicalObject_CreateInstance(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    void* const instance = phGuestVCall<37, void*>(self);
    node->m_pInstance = AddressOf(instance);
    FieldAt<phMat44>(instance, 0x10) = node->m_base.m_matrix;
    phGuestVCall<3>(phGuestPtr(node->m_pInstance));
    if (node->m_hasOwnArchetype)
        return;

    fiAssetManager_PushFolder(reinterpret_cast<fiAssetManager*>(g_assetManager), "$/bound");
    const auto* const entry = static_cast<const rage::phArchetypeMgr::Entry*>(
        phGuestPtr<atStringMap>(g_phArchetypeMgr->m_pNameMap)->Find(NameOf(node)));
    rage::phArchetype* archetype;
    if (entry != nullptr && entry->m_pArchetype != 0) {
        void* const source = phGuestPtr(entry->m_pArchetype);
        void* const memory = ::operator new(sizeof(rage::phArchetypePhys));
        archetype = memory != nullptr ? rage::phArchetypePhys::Construct(memory) : nullptr;
        phGuestVCall<5, void, void*>(archetype, source);
        g_phArchetypeMgr->AddWithUniqueName(archetype, NameOf(node));
    } else {
        archetype = g_phArchetypeMgr->Get(NameOf(node));
    }
    --g_assetManager[0x600 / 4];
    node->m_pArchetype = AddressOf(archetype);
    phInst_SetArchetype(phGuestPtr(node->m_pInstance), archetype);
}

/** sgPhysicalObject_NewInstance @ 0x823D9858 | size: 0x64 */
void* sgPhysicalObject_NewInstance(void*) {
    void* const memory = phGuestPtr(phHeap_Allocate(0x50));
    return memory != nullptr ? rage::phInst_Construct(memory) : nullptr;
}

/** sgPhysicalObject_CreateFixedObject @ 0x823D98C0 | size: 0x7C */
void sgPhysicalObject_CreateFixedObject(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    void* const instance = phGuestPtr(node->m_pInstance);
    void* const name     = phGuestPtr(node->m_base.m_pName);
    if (node->m_hasOwnArchetype) {
        node->m_pObject    = AddressOf(CreatePhysicsInstance(g_physicsSystem, instance, name));
        node->m_pArchetype = ReadWord(node->m_pInstance, 4);
    } else {
        void* const object = CreateSimplePhysicsInstance(g_physicsSystem, instance);
        node->m_pObject = AddressOf(object);
        phDemoObject_Load(static_cast<phDemoObject*>(object), static_cast<const char*>(name));
    }
}

/** sgPhysicalObject_CreateObject @ 0x823D9940 | size: 0x60. Slot 38 tells whether the object stays in the level. */
void sgPhysicalObject_CreateObject(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    const uint32_t stays = phGuestVCall<38, uint32_t>(self);
    node->m_pObject = AddressOf(World()->CreateObject(NameOf(node), &node->m_base.m_matrix, 0, stays,
                                                      phGuestPtr(node->m_pInstance)));
}

// ── Physics level ───────────────────────────────────────────────────────────

/** sgPhysicalObject_AddToLevel @ 0x823D95F8 | size: 0x110 (was game_95F8) */
void sgPhysicalObject_AddToLevel(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    phDemoWorld* const world   = World();
    phDemoObject* const object = ObjectOf(node);
    uint32_t* const objects    = phGuestPtr<uint32_t>(world->m_pObjects);
    if (node->m_isFixed) {
        int index = 0;
        while (index < world->m_maxObjects && objects[index] != 0)
            ++index;
        if (index >= world->m_objectCount)
            world->m_objectCount = index + 1;
        objects[index]  = AddressOf(object);
        object->m_unk84 = 0;
        void* const level = PointerAt(world->Simulator(), 0x04);
        phGuestVCall<6, void, uint32_t>(level, object->m_pInstance);
        object->m_updateMode = PH_UPDATE_ACTIVE;
    } else {
        objects[world->m_objectCount++] = AddressOf(object);
        object->m_unk84 = 0;
        world->AddToSimulation(object, 0);
    }
    g_phArchetypeMgr->AddWithUniqueName(phGuestPtr<rage::phArchetype>(node->m_pArchetype), NameOf(node));
}

/** sgPhysicalObject_RemoveFromLevel @ 0x823D9510 | size: 0xE4 (was game_9510) */
void sgPhysicalObject_RemoveFromLevel(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    if (phDemoWorld* const world = World()) {
        const phDemoObject* const object = ObjectOf(node);
        for (int i = 0; i < world->m_objectCount; ++i) {
            if (phGuestPtr<uint32_t>(world->m_pObjects)[i] != node->m_pObject)
                continue;
            uint16_t& levelIndex = FieldAt<uint16_t>(phGuestPtr(object->m_pInstance), 0x08);
            phGuestVCall<8, void, uint32_t>(world->Level(), levelIndex);
            phGuestPtr<uint32_t>(world->m_pObjects)[i] = 0;
            levelIndex = rage::kInvalidLevelIndex;
            break;
        }
    }
    const auto* const entries = phGuestPtr<const rage::phArchetypeMgr::Entry>(g_phArchetypeMgr->m_pEntries);
    for (int i = 0; i < g_phArchetypeMgr->m_capacity; ++i) {
        if (entries[i].m_pArchetype == node->m_pArchetype) {
            g_phArchetypeMgr->Remove(i);
            break;
        }
    }
}

/** sgPhysicalObject_Reset @ 0x823D91C8 | size: 0x14 */
void sgPhysicalObject_Reset(void* self) {
    phGuestVCall<32, void, const phMat44*>(self, &Layout(self)->m_base.m_matrix);
}

/** sgPhysicalObject_Restart @ 0x823D91E0 | size: 0x24 */
void sgPhysicalObject_Restart(void* self) {
    phGuestVCall<3, void, void*, void*>(ObjectOf(Layout(self)), lbl_826065E4, g_phSimulatorPtr);
}

/** sgPhysicalObject_GetMatrix @ 0x823D9380 | size: 0x1C */
phMat44* sgPhysicalObject_GetMatrix(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    return node->m_pInstance != 0 ? &FieldAt<phMat44>(phGuestPtr(node->m_pInstance), 0x10) : &node->m_base.m_matrix;
}

/** sgPhysicalObject_SetMatrix @ 0x823D93A0 | size: 0xF8 */
void sgPhysicalObject_SetMatrix(void* self, const phMat44* matrix) {
    sgPhysicalObjectLayout* const node = Layout(self);
    if (node->m_pInstance == 0) {
        node->m_base.m_matrix = *matrix;
        return;
    }
    FieldAt<phMat44>(phGuestPtr(node->m_pInstance), 0x10) = *matrix;
    phGuestVCall<3>(phGuestPtr(node->m_pInstance));
    phGuestVCall<11, void, uint32_t>(lbl_826065E4, FieldAt<uint16_t>(phGuestPtr(node->m_pInstance), 0x08));
}

// ── Drawing ─────────────────────────────────────────────────────────────────

/** sgPhysicalObject_SetVisible @ 0x823D94B0 | size: 0x10 */
void sgPhysicalObject_SetVisible(void* self, bool isVisible) {
    Layout(self)->m_isVisible = isVisible;
    ObjectOf(Layout(self))->m_isVisible = isVisible;
}

/**
 * sgPhysicalObject_Draw @ 0x823D9208 | size: 0x130
 *
 * Queues the renderable for drawing if its drawable passes the visibility
 * test (slot 9). Slot 10 of the drawable gives the draw buckets.
 */
void sgPhysicalObject_Draw(void* self) {
    sgPhysicalObjectLayout* const node = Layout(self);
    const phDemoObject* const object = ObjectOf(node);
    if (object->m_pDrawable == 0)
        return;

    uint8_t byteResult = 0;
    float floatResult  = 0.0f;
    const uint32_t view     = FieldAt<uint32_t>(g_pCameraMgr, 0x28);
    const uint32_t viewData = ReadWord(ReadWord(view, 0x2C), 0x98);
    void* const renderable  = &node->m_pRenderableVtable;
    if (phGuestVCall<9, int, uint32_t, uint32_t, uint8_t*, float*>(
            phGuestPtr(object->m_pDrawable), GetDrawMatrix(object), viewData, &byteResult, &floatResult) != 0) {
        node->m_sortKey = floatResult;
        node->m_unk68   = byteResult;
        const uint32_t bucketMask = phGuestVCall<10, uint32_t>(phGuestPtr(ObjectOf(node)->m_pDrawable));
        pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable, bucketMask);
    } else if (!node->m_isFixed) {
        phGuestVCall<1>(renderable);
    }
}

/** sgPhysicalObject_DrawShadow @ 0x823D9368 | size: 0x14. Passes its further arguments on to the object. */
void sgPhysicalObject_DrawShadow(void* self) {
    phGuestVCall<5>(ObjectOf(Layout(self)));
}

/** sgPhysicalObject_DrawBucket @ 0x823D9338 | size: 0x2C */
void sgPhysicalObject_DrawBucket(void* renderable, int bucket) {
    phDemoObject* const object = ObjectOfRenderable(renderable);
    phGuestVCall<6, void, const phMat44*, uint32_t>(
        object, phGuestPtr<const phMat44>(object->m_pFrameMatrices) + g_phFrameCounter, bucket);
}

/** sgPhysicalObject_StoreFrameMatrix @ 0x823D9498 | size: 0x14 */
void sgPhysicalObject_StoreFrameMatrix(void* renderable) {
    phGuestVCall<1>(ObjectOfRenderable(renderable));
}
