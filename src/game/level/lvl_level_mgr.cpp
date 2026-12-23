/**
 * lvl_level_mgr.cpp — loads the levels and the tables
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "lvl_level_mgr.hpp"

#include <cstdio>
#include <new>

#include "game/data/gd_level_data.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_reflections.hpp"
#include "graphics/grc_texture.hpp"
#include "lvl_level.hpp"
#include "lvl_table.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_update_object.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/game_loop_types.h"
#include "rage/pgStreamer.hpp"
#include "rage/resource_memory.hpp"
#include "rage/sys_param.hpp"

extern gameLoop* g_pShell;                              // @ 0x825EAB30
extern void* g_animState;                               // @ 0x826063C4  pongReflections
extern int32_t g_levelVersion;                          // @ 0x826064F8

extern "C" void rage_free(void* memory);                // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);   // @ 0x820C29E0
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);       // @ 0x820C0B40
extern "C" void XMemFree(void* memory, uint32_t attributes);                            // @ 0x820C02D0
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game
/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern "C" void RegisterSerializationField(void* object, const char* name, void* field, const void* type, int flags);

/** In the image it holds its own address. */
uint32_t g_lvlLevelMgr_typeId = 0x825C5844;             // @ 0x825C5844

constexpr int kMaxEdgeModels = 50;
grmEdgeModel* g_levelEdgeModels[kMaxEdgeModels];        // @ 0x82619C30  each only once; nothing else that uses it is known

sysParam g_noLevelDrawOption("noleveldraw");            // @ 0x825CB930
sysParam g_noTableDrawOption("notabledraw");            // @ 0x825CB944
sysParam g_clothNetOption("clothnet");                  // @ 0x825CB958

namespace {

constexpr uint32_t kVtable     = 0x8204F2C4;
constexpr uint32_t kSinkVtable = 0x8204F348;

constexpr float    kMegabyte       = 1048576.0f;        // @ 0x8207A294
constexpr int32_t  kFirstVersion   = 0x90;              // of the resource files
constexpr uint32_t kPhysicalMemory = 0xE0010000;        // attributes for XMemFree
constexpr int      kAudioTargets   = 0xC0;


xmlNode* AsNode(sgNodeLayout* node) {
    return reinterpret_cast<xmlNode*>(node);
}
xmlNode* AsNode(lvlTable* table) {
    return AsNode(&table->m_base.m_node);
}

pongMessageSink* SinkOf(lvlLevelMgr* manager) {
    return reinterpret_cast<pongMessageSink*>(&manager->m_sinkVtable);
}
lvlLevelMgr* ManagerOf(void* sink) {
    return reinterpret_cast<lvlLevelMgr*>(static_cast<uint8_t*>(sink) - offsetof(lvlLevelMgr, m_sinkVtable));
}

int32_t ToBytes(float megabytes) {
    return static_cast<int32_t>(megabytes * kMegabyte);
}

grcTextureReference* CreateReference(const char* name, const char* registeredName) {
    grcTexture* const reference = new grcTextureReference(name, g_pNoneTexture);
    g_textureRegistry.Insert(registeredName, reference);
    return static_cast<grcTextureReference*>(reference);
}

void ReleaseReference(grcTextureReference*& reference) {
    if (reference != nullptr) {
        reference->Release();
        reference = nullptr;
    }
}

void FreeBuffer(void*& buffer) {
    if (buffer != nullptr) {
        rage_UntrackMemory(buffer);
        XMemFree(buffer, kPhysicalMemory);
        buffer = nullptr;
    }
}

/** Removes an object that is a part of a buffer, which can then be used again. */
template <typename T>
void DeleteInBuffer(T*& object, const char* message) {
    if (object != nullptr) {
        rage_debugLog(message);
        AsNode(object)->Unlink();
        phGuestVCall<0, void, uint32_t>(object, 0);
        object = nullptr;
    }
}

/** Restores an object that the streamer has read. */
template <typename T>
void PlaceLoaded(T*& object, const pgFileLoad& load) {
    auto* const header = static_cast<pgResourceHeader*>(load.m_buffer);
    object = reinterpret_cast<T*>(header + 1);
    const rage::ResourceMap map(object, header->m_base + sizeof(*header), header->m_size);
    if (object != nullptr) {
        new (object) T(map);
    }
}

/** Waits for the end of a load, unless its object is there already. */
template <typename T>
bool FinishLoad(T*& object, bool isLoaded, pgFileLoad* load) {
    if (object != nullptr && !isLoaded) {
        return true;
    }
    if (!pgFileLoad_Finish(load, true)) {
        return false;
    }
    PlaceLoaded(object, *load);
    return true;
}

void SetReverb(const gdLevelData& level) {
    const float volume = level.m_reverbLevel;
    PostGameMessage(msgAudio::kReverbParamChange, kAudioTargets, 0, nullptr);
    PostGameMessagef(msgAudio::kSetReverbVolume, kAudioTargets, "f", volume);
}

void AddEdgeModels(const atArray<grmEdgeModel*>& models) {
    for (int i = 0; i < models.GetCount(); ++i) {
        for (grmEdgeModel*& entry : g_levelEdgeModels) {
            if (entry == models[i]) {
                break;
            }
            if (entry == nullptr) {
                entry = models[i];
                break;
            }
        }
    }
}

}  // namespace

// ── Creation ────────────────────────────────────────────────────────────────

/** lvlLevelMgr::Construct @ 0x8223FB70 | size: 0x180 (was ph_ctor_FB70) */
lvlLevelMgr* lvlLevelMgr::Construct() {
    g_pLevelMgr = this;
    m_pParent = m_pNextSibling = m_pFirstChild = 0;
    m_pVtable    = kVtable;
    m_sinkVtable = kSinkVtable;
    m_currentLevel       = -1;
    m_levelBufferSize    = 0.0f;
    m_pLevelBuffer       = nullptr;
    m_frontEndBufferSize = 0.0f;
    m_pFrontEndBuffer    = nullptr;
    m_tableBufferSize    = 0.0f;
    m_pTableBuffer       = nullptr;
    m_pLevelLoad         = nullptr;
    m_pTableLoad         = nullptr;
    m_isLevelLoaded      = false;
    m_isTableLoaded      = false;
    m_drawsLevel         = !g_noLevelDrawOption.IsSet();
    m_drawsTable         = !g_noTableDrawOption.IsSet();
    m_usesClothNet       = g_clothNetOption.IsSet();
    m_pLevel             = nullptr;
    m_pTable             = nullptr;
    m_pTableTop          = nullptr;
    m_pFrontEndLevel     = nullptr;
    m_pEnvironmentMap    = nullptr;
    m_pEnvironmentMap2   = nullptr;
    m_pGroundMap         = nullptr;
    m_pRefractionMap     = nullptr;
    m_isLevelRequested   = false;
    m_isTableRequested   = false;

    constexpr uint32_t kGameMessages   = 1u << (msgGame::kEnterFrontend >> 11);
    constexpr uint32_t kInlineMessages = 1u << (msgInline::kEnvelopeStart >> 11);
    RegisterMessageSink(SinkOf(this), kGameMessages | kInlineMessages);
    return this;
}

/** lvlLevelMgr::DeletingDestructor @ 0x8223FCF0 | size: 0x88 */
lvlLevelMgr* lvlLevelMgr::DeletingDestructor(uint32_t flags) {
    m_pVtable    = kVtable;
    m_sinkVtable = kSinkVtable;
    UnregisterMessageSink(SinkOf(this));
    g_pLevelMgr = nullptr;
    sgNode_ScalarDtor(this, 0);     // inlined in the original
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** lvlLevelMgr::SinkDeletingDestructor @ 0x82241280 | size: 0x8 */
lvlLevelMgr* lvlLevelMgr::SinkDeletingDestructor(void* sink, uint32_t flags) {
    return ManagerOf(sink)->DeletingDestructor(flags);
}

/** lvlLevelMgr::IsType @ 0x8223FD78 | size: 0x38 */
bool lvlLevelMgr::IsType(uint32_t typeId) const {
    return typeId == g_lvlLevelMgr_typeId || typeId == g_sgNode_typeId;
}

/** lvlLevelMgr::GetTypeName @ 0x8223FDB0 | size: 0xC */
const char* lvlLevelMgr::GetTypeName() const {
    return "lvlLevelMgr";
}

/** lvlLevelMgr::RegisterFields @ 0x8223FE28 | size: 0x88 */
void lvlLevelMgr::RegisterFields() {
    RegisterSerializationField(this, "LevelBufferSize", &m_levelBufferSize, &g_floatFieldType, 0);
    RegisterSerializationField(this, "FELvlBufferSize", &m_frontEndBufferSize, &g_floatFieldType, 0);
    RegisterSerializationField(this, "TableBufferSize", &m_tableBufferSize, &g_floatFieldType, 0);
}

/** lvlLevelMgr::Initialize @ 0x82240010 | size: 0x368 */
void lvlLevelMgr::Initialize() {
    m_pLevelLoad = static_cast<pgFileLoad*>(::operator new(sizeof(pgFileLoad)));
    m_pTableLoad = static_cast<pgFileLoad*>(::operator new(sizeof(pgFileLoad)));

    m_pEnvironmentMap  = CreateReference("LevelCubemapRef", "__envcubemap");
    m_pEnvironmentMap2 = CreateReference("LevelCubemap2Ref", "__envcubemap2");
    m_pGroundMap       = CreateReference("LevelGroundmapRef", "__groundmap");
    m_pRefractionMap   = CreateReference("LevelGlassmapRef", "__refractmap");
    g_pRefraction->m_pTarget = g_pGrcTextureFactory->CreateRenderTarget(
        "refraction_tex", grcRenderTarget::kFrontBuffer, g_screenWidth, g_screenHeight, 32, nullptr);
    g_textureRegistry.Insert("__framebuffer", g_pRefraction->m_pTarget);

    m_pLevelBuffer    = rage_AllocateResourceMemory(ToBytes(m_levelBufferSize));
    m_pFrontEndBuffer = rage_AllocateResourceMemory(ToBytes(m_frontEndBufferSize));
    m_pTableBuffer    = rage_AllocateResourceMemory(ToBytes(m_tableBufferSize));

    LoadFrontEndLevel();

    if (m_pTableTop == nullptr) {
        m_pTableTop = lvlTableTop::Create();
        char* const name = rage_strDuplicate("tabletop");
        rage_free(phGuestPtr(m_pTableTop->m_base.m_pName));
        m_pTableTop->m_base.m_pName = AddressOf(name);
        m_pTableTop->m_isFixed = 1;
        phGuestVCall<23>(m_pTableTop);
        m_pTableTop->PublishTableSize();
    }
}

/**
 * lvlLevelMgr::Terminate @ 0x82240378 | size: 0x140
 *
 * The memory of the front end's level is not freed.
 */
void lvlLevelMgr::Terminate() {
    m_pFirstChild = 0;
    ReleaseReference(m_pEnvironmentMap);
    ReleaseReference(m_pEnvironmentMap2);
    ReleaseReference(m_pGroundMap);
    ReleaseReference(m_pRefractionMap);
    if (m_pTableTop != nullptr) {
        sgPhysicalObject_RemoveFromLevel(m_pTableTop);
    }
    if (m_pTable != nullptr) {
        sgPhysicalObject_RemoveFromLevel(m_pTable);
    }
    if (m_pLevel != nullptr) {
        m_pLevel->RemoveFromLevel();
    }
    if (m_pFrontEndLevel != nullptr) {
        m_pFrontEndLevel->RemoveFromLevel();
        phGuestVCall<0, void, uint32_t>(m_pFrontEndLevel, 1);
    }
    FreeBuffer(m_pTableBuffer);
    m_pFrontEndBuffer = nullptr;
    FreeBuffer(m_pLevelBuffer);
    m_pTableTop      = nullptr;
    m_pTable         = nullptr;
    m_pLevel         = nullptr;
    m_pFrontEndLevel = nullptr;
}

// ── Messages ────────────────────────────────────────────────────────────────

/** lvlLevelMgr::OnMessage @ 0x8223FEB0 | size: 0x160 */
void lvlLevelMgr::OnMessage(void* sink, const pongMessage* message) {
    lvlLevelMgr* const self = ManagerOf(sink);
    switch (message->m_id) {
    case msgGame::kShotChange:
    case msgInline::kEnvelopeStart:
        self->UpdateVisiblePieces(true);
        break;
    case msgInline::kEnvelopeStop:
    case msgInline::kEnvelopeCutOut:
        self->UpdateVisiblePieces(false);
        break;
    case msgGame::kEnterFrontend:
    case msgGame::kEnterCharViewState:
        while (self->m_pFirstChild != 0) {
            phGuestPtr<xmlNode>(self->m_pFirstChild)->Unlink();
        }
        AsNode(self->m_pFrontEndLevel)->AppendTo(AsNode(self));
        self->SetTextures(*self->m_pFrontEndLevel);
        break;
    case msgGame::kExitFrontend:
        AsNode(self->m_pFrontEndLevel)->Unlink();
        self->ClearTextures();
        break;
    default:
        break;
    }
}

/** lvlLevelMgr::UpdateVisiblePieces @ 0x822404B8 | size: 0x80 (was lvlLevelMgr_04B8_h) */
void lvlLevelMgr::UpdateVisiblePieces(bool checksCinematic) {
    const bool isFrontEnd = g_pShell->m_bClearColor;
    const int32_t index = isFrontEnd ? g_pLevelDataManager->m_frontEndLevel : m_currentLevel;
    if (index <= -1) {
        return;
    }
    if (lvlLevel* const level = isFrontEnd ? m_pFrontEndLevel : m_pLevel) {
        level->UpdateVisiblePieces(*g_pLevelDataManager->GetLevel(index), checksCinematic);
    }
}

// ── Textures and edges ──────────────────────────────────────────────────────

/** lvlLevelMgr::ClearTextures @ 0x82240538 | size: 0x64 (was rage_0538) */
void lvlLevelMgr::ClearTextures() {
    m_pEnvironmentMap->SetReference(g_pNoneTexture);
    m_pEnvironmentMap2->SetReference(g_pNoneTexture);
    m_pGroundMap->SetReference(g_pNoneTexture);
    m_pRefractionMap->SetReference(g_pNoneTexture);
}

/** lvlLevelMgr::SetTextures @ 0x822405A0 | size: 0x80 (was rage_05A0) */
void lvlLevelMgr::SetTextures(const lvlLevel& level) {
    const pongReflections& reflections = *static_cast<const pongReflections*>(g_animState);
    m_pRefractionMap->SetReference(reflections.m_floorBlurCount > 0 ? reflections.m_pRefraction : reflections.m_pFloor);
    m_pEnvironmentMap->SetReference(level.m_pEnvironmentMap);
    m_pEnvironmentMap2->SetReference(level.m_pEnvironmentMap2);
    m_pGroundMap->SetReference(level.m_pGroundMap);
}

/** lvlLevelMgr::CollectEdgeModels @ 0x82241110 | size: 0x170 (was game_1110) */
void lvlLevelMgr::CollectEdgeModels() {
    for (grmEdgeModel*& entry : g_levelEdgeModels) {
        entry = nullptr;
    }
    const bool isFrontEnd = g_pShell->m_bClearColor;
    if (const lvlLevel* const level = isFrontEnd ? m_pFrontEndLevel : m_pLevel) {
        AddEdgeModels(level->m_edgeModels);
    }
    if (!isFrontEnd && m_pTable != nullptr) {
        const phDemoObject* const object = phGuestPtr<phDemoObject>(m_pTable->m_pObject);
        if (object->m_pDrawable != 0) {
            AddEdgeModels(phGuestPtr<pongDrawable>(object->m_pDrawable)->m_edgeModels);
        }
    }
}

// ── The level behind the menus ──────────────────────────────────────────────

/** lvlLevelMgr::LoadFrontEndLevel @ 0x82240620 | size: 0x1E0 (was ke_0620) */
void lvlLevelMgr::LoadFrontEndLevel() {
    gdLevelData* const data = g_pLevelDataManager->GetLevel(g_pLevelDataManager->m_levelCount - 1);
    rage_debugLog("loading level: %s", data->m_pFriendlyName);
    fiAssetManager_PushFolder(&g_assetManager, "$/level");
    const char* const name = data->m_pName;
    DeleteInBuffer(m_pFrontEndLevel, "Deleting old front end level");

    char path[256];
    rage_snprintf(path, sizeof(path), "%s/%s", "$/resource/level", name);
    const int32_t version = g_levelVersion + kFirstVersion;
    uint32_t fileBase;
    uint32_t size;
    void* const memory = rage_ReloadResource(m_pFrontEndBuffer, ToBytes(m_frontEndBufferSize), path, version,
                                             &fileBase, &size);
    if (memory != nullptr) {
        const rage::ResourceMap map(memory, fileBase, size);
        new (memory) lvlLevel(map);
    }
    m_pFrontEndLevel = static_cast<lvlLevel*>(memory);
    m_pFrontEndLevel->AddPiecesToLevel();       // a missing file is not expected

    CollectEdgeModels();
    SetReverb(*data);
    data->m_version = version;
    --g_assetManager.m_folderDepth;
    rage_debugLog("finished loading level.");
}

// ── The level of a match ────────────────────────────────────────────────────

/** lvlLevelMgr::LoadLevel @ 0x82240800 | size: 0x60 (was pg_0800_g) */
void lvlLevelMgr::LoadLevel(int32_t level) {
    const gdLevelData* const data = BeginLoad(level);
    if (data == nullptr) {
        return;
    }
    bool isRequested;
    do {
        isRequested = UpdateRequests(*data);
        while (!UpdateStreaming()) {
        }
    } while (!isRequested);
}

/** lvlLevelMgr::BeginLoad @ 0x82240860 | size: 0xD0 (was rage_0860) */
const gdLevelData* lvlLevelMgr::BeginLoad(int32_t level) {
    const gdLevelData* const data = g_pLevelDataManager->GetLevel(level);
    if (level == m_currentLevel) {
        if (m_pFirstChild == 0) {
            AsNode(m_pLevel)->AppendTo(AsNode(this));
            AsNode(m_pTable)->AppendTo(AsNode(this));
            SetTextures(*m_pLevel);
        }
        rage_debugLog("already loaded level: %s", data->m_pFriendlyName);
        return nullptr;
    }
    ClearTextures();
    if (m_pLevel != nullptr) {
        m_pLevel->RemoveFromLevel();
    }
    if (m_pTable != nullptr) {
        sgPhysicalObject_RemoveFromLevel(m_pTable);
    }
    m_currentLevel     = level;
    m_isLevelRequested = false;
    m_isTableRequested = false;
    rage_debugLog("loading level: %s", data->m_pFriendlyName);
    return data;
}

/** lvlLevelMgr::UpdateRequests @ 0x82240930 | size: 0x160 (was ref_net_0930) */
bool lvlLevelMgr::UpdateRequests(const gdLevelData& level) {
    fiAssetManager_PushFolder(&g_assetManager, "$/level");
    bool isDone = false;
    if (!m_isLevelRequested) {
        m_isLevelRequested = true;
        const char* const name = level.m_pName;
        DeleteInBuffer(m_pLevel, "Deleting old level");
        char path[256];
        rage_snprintf(path, sizeof(path), "%s/%s", "$/resource/level", name);
        m_isLevelLoaded = false;
        rage_debugLog("Begun streaming of the level");
        pgFileLoad_Start(path, m_pLevelLoad, m_pLevelBuffer);
    } else if (!m_isTableRequested) {
        RequestTable(level);
    } else {
        isDone = true;
    }
    --g_assetManager.m_folderDepth;
    return isDone;
}

/** lvlLevelMgr::RequestTable @ 0x82240A90 | size: 0x118 (was ref_net_0A90) */
void lvlLevelMgr::RequestTable(const gdLevelData& level) {
    m_isTableRequested = true;
    const char* const name = level.m_pTableName;
    if (name == nullptr || name[0] == '\0') {
        rage_debugLog("invalid table name for level '%s', skipping table loading", level.m_pName);
        return;
    }
    DeleteInBuffer(m_pTable, "Deleting old table");
    char path[256];
    rage_snprintf(path, sizeof(path), "%s/%s", "$/resource/table", name);
    m_isTableLoaded = false;
    rage_debugLog("Begun streaming of the table");
    pgFileLoad_Start(path, m_pTableLoad, m_pTableBuffer);
}

/** lvlLevelMgr::UpdateStreaming @ 0x82240BA8 | size: 0x1A0 (was pg_0BA8) */
bool lvlLevelMgr::UpdateStreaming() {
    const int32_t version = g_levelVersion + kFirstVersion;
    const bool wasLoaded = IsLoaded();
    bool isDone = true;
    if (m_currentLevel != -1) {
        if (m_isLevelRequested && !m_isLevelLoaded) {
            FinishLevel();
            isDone = m_isLevelLoaded;
        } else if (m_isTableRequested && !m_isTableLoaded) {
            FinishTable();
            isDone = m_isTableLoaded;
        }
    }
    if (!wasLoaded && IsLoaded()) {
        CollectEdgeModels();
        gdLevelData* const data = g_pLevelDataManager->GetLevel(m_currentLevel);
        SetReverb(*data);
        data->m_version = version;
        rage_debugLog("finished loading level.");
    }
    return isDone;
}

/** lvlLevelMgr::FinishLevel @ 0x82240D48 | size: 0x110 (was ke_0D48) */
void lvlLevelMgr::FinishLevel() {
    if (!FinishLoad(m_pLevel, m_isLevelLoaded, m_pLevelLoad)) {
        return;
    }
    pgStreamer::Drain();
    rage_debugLog("Finished streaming the level");
    m_pLevel->AddPiecesToLevel();
    AddLevel();
    m_isLevelLoaded = true;
}

/** lvlLevelMgr::FinishTable @ 0x82240E58 | size: 0xE8 (was ke_0E58) */
void lvlLevelMgr::FinishTable() {
    if (!FinishLoad(m_pTable, m_isTableLoaded, m_pTableLoad)) {
        return;
    }
    rage_debugLog("Finished streaming the table");
    sgPhysicalObject_AddToLevel(m_pTable);
    AddTable();
    m_isTableLoaded = true;
}

/** lvlLevelMgr::AddLevel @ 0x82240F40 | size: 0xF0 (was game_0F40) */
void lvlLevelMgr::AddLevel() {
    AsNode(m_pLevel)->AppendTo(AsNode(this));
    m_drawsLevel = !g_noLevelDrawOption.IsSet();
    if (m_pLevel != nullptr) {
        m_pLevel->SetActive(m_drawsLevel);
    }
}

/** lvlLevelMgr::AddTable @ 0x82241030 | size: 0xE0 (was game_1030) */
void lvlLevelMgr::AddTable() {
    m_pTable->FindShaderVars();
    AsNode(m_pTable)->AppendTo(AsNode(this));
    m_drawsTable = !g_noTableDrawOption.IsSet();
    if (m_pTable != nullptr) {
        phGuestVCall<35, void, bool>(m_pTable, m_drawsTable);
        m_pTable->m_usesClothNet = m_usesClothNet;
    }
    if (m_pTableTop != nullptr) {
        phGuestVCall<35, void, bool>(m_pTableTop, m_drawsTable);
    }
}
