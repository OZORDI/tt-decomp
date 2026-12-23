/**
 * player_mgr.cpp — plrPlayerMgr, which owns the two players and loads their characters
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * player_slots.cpp has the small functions that other code uses.
 */

#include "game/data/player_slots.hpp"

#include <cstddef>
#include <cstdio>

#include "game/data/gd_cr_data.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_context.hpp"
#include "game/network/pong_network_props.hpp"
#include "game/network/pong_remote_player.hpp"
#include "graphics/grc_texture.hpp"
#include "pong_player_internal.hpp"
#include "rage/pgStreamer.hpp"
#include "rage/resource_map.hpp"
#include "rage/resource_memory.hpp"
#include "rage/sys_param.hpp"
#include "rage/sys_thread.h"
#include "xam/xapi.h"

using namespace pongGuest;

struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;                              // +0x600
};

/** An input sequence, 0x1C bytes in the original [vtable @ 0x82049890]. */
struct gdInputSeq {
    void*       m_pVtable;
    const char* m_pName;        // +0x04
    uint8_t     m_unk08[4];     // +0x08
    int32_t     m_minFrames;    // +0x0C  not usable if either is more than the frames per second allow
    int32_t     m_maxFrames;    // +0x10
    uint8_t     m_unk14[8];     // +0x14
};
static_assert(sizeof(void*) != 4 || sizeof(gdInputSeq) == 0x1C, "gdInputSeq size");

/** The sequences that turn on "in the zone". */
struct ControllerSequenceSet {
    const char* m_pName;            // +0x00
    int32_t     m_count;            // +0x04
    gdInputSeq* m_pSequences[32];   // +0x08
};

extern fiAssetManager g_assetManager;                   // @ 0x825D0080
extern void*    g_pPlayerMgr;                           // @ 0x82606430
extern void*    g_pMatchData;                           // @ 0x825EAB2C  MatchScore
extern void*    g_pCharDataMgr;                         // @ 0x8271A2E4
extern ControllerSequenceSet* g_pZoneSequences;         // @ 0x8271A390
extern uint8_t* g_vibrationStateArray;                  // @ 0x8271A364  the options
extern uint8_t lbl_825C5EC8[];                           // @ 0x825C5EC8  options
extern uint32_t g_unk825CAEE0;                          // @ 0x825CAEE0  frame number
extern "C" int32_t lbl_825C9A2C;                        // @ 0x825C9A2C  network mode: 2 in a network match

sysParam g_dirtyPlayerOption("dirtyPlayerAssert");      // @ 0x825CAF18

extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);   // @ 0x8225E480
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0
extern "C" int32_t SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);  // @ 0x8225E408
extern "C" int io_Input_poll_9D68(void* gameData);      // @ 0x821C9D68  whether it is a network match under way

extern "C" void rage_free(void* memory);                // @ 0x820C00C0
extern "C" void XMemFreeDefault(void* memory, uint32_t attributes);  // @ 0x82566C20
namespace rage { void ReleaseSingleton(void* object); } // @ 0x821A9420  rage::xmlNode destructor body
extern void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

extern gdInputSeq* gdInputSeq_CreateArray(int32_t count);                       // @ 0x8220D158, not decompiled
extern uint32_t game_88C8(const char* characterName, int lod);                  // @ 0x822288C8, not decompiled
extern void plrPropMgr_LoadPaddle(plrPropMgr* manager, int slot, int character);  // @ 0x823D4930, not decompiled
extern void pcrPostPointBlender_4DA0_2hr();                                     // @ 0x820D4DA0, not decompiled
extern void pongPlayer_Draw(void* player, int isFrontEnd);                      // @ 0x8218E1E0, not decompiled
/** Finds the shapes and bones of the blend targets in a model. @ 0x821D0F48, not decompiled */
extern void gdCrData_FindBlendTargets(gdCrData* data, void* drawable, void* skeleton, int32_t variation);
/** Constructs a player over its loaded image. @ 0x82198BA0, not decompiled */
extern void pongPlayer_PlaceResource(pongPlayer* image, const rage::datResourceMap* map);
extern void atSingleton_C100_g(void* replay);                                   // @ 0x821CC100, not decompiled
extern void xe_BB68(void* replay, void* firstAnims, void* secondAnims);         // @ 0x821CBB68, not decompiled
extern void pongPlayer_AED0_p39(const void* controller, uint32_t controllerIndex, const void* sequence);  // @ 0x8218AED0

namespace {

constexpr uint32_t kForever = 0xFFFFFFFF;
constexpr uint32_t kPhysicalMemory = 0xE0010000;
constexpr float    kMegabyte = 1048576.0f;
constexpr int      kFramesPerSecond = 58;   // least number of frames per second, for the input sequences
constexpr int      kResourceHeaderSize = 0x20;

constexpr uint32_t kReplayMode = 0x68CF0;
constexpr uint32_t kReplayUnk68CF4 = 0x68CF4;

enum MessageId : uint16_t {
    kMsgLoadPlayer      = 0x814,
    kMsgPlayerLoading   = 0x815,
    kMsgPlayerLoaded    = 0x816,
    kMsgResetServe      = 0x81B,
    kMsgMakeRemote      = 0x3837,
    kMsgSwapSides       = 0x383A,
};

const char* const kCharacterFolders[] = { "$/resource/characters", "$/resource/charlowres" };  // @ 0x8202D98C

/** Of a character: its body, and the memory for each level of detail. */
struct CharacterData {
    uint8_t   m_unk00[0x2C];
    gdCrData* m_pBody;          // +0x2C
    uint8_t   m_unk30[0x30];
    uint32_t  m_unk60[2];       // +0x60  by level of detail, see game_88C8
};

/** Beginning of a loaded resource file. */
struct ResourceHeader {
    uint8_t  m_unk00[8];
    uint32_t m_fileBase;        // +0x08
    uint32_t m_size;            // +0x0C
};

/** Characters and variations in the match data. */
struct MatchCharacters {
    struct Entry {
        int32_t m_character;
        int32_t m_variation;
        int32_t m_unk08;
    };
    uint8_t m_unk00[0x4C];
    Entry   m_entries[2];       // +0x4C
    Entry   m_copies[2];        // +0x64
};

pongPlayer* PlayerOf(PlayerView* view) {
    return reinterpret_cast<pongPlayer*>(view);
}

CharacterData* GetCharacter(int character) {
    return ReadGuestPtr<CharacterData>(ReadGuestPtr<void>(g_pCharDataMgr, 0x18), 4 * character);
}

int32_t GetCharacterCount() {
    return FieldAt<int32_t>(g_pCharDataMgr, 0x1C);
}

bool IsReplay() {
    return FieldAt<int32_t>(GuestPtr<void>(g_pReplayMgr), kReplayMode) == 1;
}

bool HasPauseFlag() {
    return FieldAt<uint8_t>(g_pShell, 0x240) != 0;
}

void PostLoaded(int slot, int32_t character) {
    PostGameMessage(kMsgPlayerLoaded, SlotMask(slot), 1, &character);
}

/** Lets other threads wait while a value is used. */
class ScopedLock {
public:
    explicit ScopedLock(void* semaphore) : m_semaphore(semaphore) { sysThread_WaitTimeout(semaphore, kForever); }
    ~ScopedLock() { sysIpcReleaseSema(m_semaphore, 1, nullptr); }

private:
    void* m_semaphore;
};

void Place(pongPlayer* player, int32_t side, bool isRemote) {
    player->m_unk1D4 = isRemote ? 1 : 0;
    player->m_unk1D8 = side == 0 ? 1 : 0;
    pongPlayer_3628_g(player, static_cast<uint8_t>(side));
}

/** What Place does if there is no player of the second slot. */
void PlaceMissing(int32_t side) {
    MatchSlots()->m_side[1] = static_cast<uint8_t>(side);
    ShotEntry(1)->m_side = static_cast<uint8_t>(side);
}

/** Watches a controller for a set of sequences; an object with callbacks. */
struct ControllerSequences {
    struct Entry {
        uint32_t    m_flags;        // +0x00  1 on, 4 usable at the frame rate, 8 entered
        gdInputSeq* m_pSequence;    // +0x04
        float       m_unk08;        // +0x08
        int32_t     m_unk0C;        // +0x0C
    };
    enum { kMaxSequences = 32 };

    bool              m_isOn;       // +0x00
    void*             m_pObject;    // +0x04  a netCallback: called with the object, the argument and the sequence
    void*             m_pFunction;  // +0x08
    uint32_t          m_argument;   // +0x0C
    int32_t           m_kind;       // +0x10
    ControllerRecord* m_pOwner;     // +0x14
    ControllerSequenceSet* m_pSet;  // +0x18
    Entry             m_entries[kMaxSequences];  // +0x1C

    ControllerSequences() : m_isOn(true), m_pObject(nullptr), m_pFunction(nullptr), m_argument(0), m_kind(0),
                            m_pOwner(nullptr), m_pSet(nullptr) {
        for (Entry& entry : m_entries) {
            entry = { 1, nullptr, 0.0f, 0 };
        }
    }

    static void CheckRange(Entry* entry, int framesPerSecond) {
        const gdInputSeq* const sequence = entry->m_pSequence;
        const bool isUsable = sequence->m_minFrames < framesPerSecond && sequence->m_maxFrames < framesPerSecond;
        entry->m_flags = isUsable ? entry->m_flags | 4 : entry->m_flags & ~4u;
        if (!isUsable) {
            nop_8240E6D0("desired range for sequence %s is invalid - min: %d max: %d, got: %d", sequence->m_pName,
                         sequence->m_minFrames, sequence->m_maxFrames, framesPerSecond);
        }
    }

    void SetSequences(ControllerSequenceSet* set) {
        const int framesPerSecond = m_pOwner != nullptr ? kFramesPerSecond : 0;
        m_pSet = set;
        for (int i = 0; i < kMaxSequences; ++i) {
            Entry& entry = m_entries[i];
            entry.m_flags &= ~4u;
            if (i < set->m_count) {
                entry.m_pSequence = set->m_pSequences[i];
                if (m_pOwner != nullptr) {
                    CheckRange(&entry, framesPerSecond);
                }
            } else {
                entry.m_pSequence = nullptr;
                entry.m_unk08 = 0.0f;
                entry.m_unk0C = 0;
            }
        }
    }

    void Restart() {
        m_isOn = true;
        for (Entry& entry : m_entries) {
            entry.m_unk08 = 0.0f;
            entry.m_unk0C = 0;
        }
    }
};
static_assert(sizeof(void*) != 4 || sizeof(ControllerSequences) == 0x21C, "ControllerSequences size");

}  // namespace

// ── Construction ────────────────────────────────────────────────────────────

/** plrPlayerMgr::CharacterStream::Construct @ 0x821883B0 | size: 0x28 (was phJoint3Dof_83B0_2hr) */
plrPlayerMgr::CharacterStream* plrPlayerMgr::CharacterStream::Construct() {
    m_pBuffer   = nullptr;
    m_character = -1;
    m_variation = -1;
    m_bReady    = 0;
    m_bLoading  = 0;
    m_pLoad     = nullptr;
    m_pPlayer   = nullptr;
    return this;
}

static void ConstructStream(plrPlayerMgr::CharacterStream* stream) {
    stream->Construct();
}

void plrPlayerMgr::ClearRequests() {
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        m_requests[slot] = { -1, -1, 0 };
        m_bDeactivateRequested[slot] = 0;
        m_toLoad[slot] = { -1, -1, 0 };
        m_loaded[slot] = { -1, -1, 0 };
    }
}

/** plrPlayerMgr::Construct @ 0x82188BE8 | size: 0x154 (was phJoint3Dof_8BE8_fw) */
plrPlayerMgr* plrPlayerMgr::Construct() {
    m_pParent      = nullptr;
    m_pNextSibling = nullptr;
    m_pFirstChild  = nullptr;
    m_sinkVtable = 0x82039AB0;
    m_pVtable    = GuestPtr<void*>(0x82039A24);
    for (auto& streams : m_streams) {
        for (CharacterStream& stream : streams) {
            ConstructStream(&stream);
        }
    }
    m_pSkinCubeMap  = nullptr;
    m_sequenceCount = 0;
    m_pSequences    = nullptr;
    m_ppSequences   = nullptr;
    g_pPlayerMgr = this;
    ClearRequests();
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        m_pPlayers[slot]    = nullptr;
        m_slotPlayers[slot] = slot;
        m_bLoading[slot]    = 0;
    }
    m_bufferSizes[0] = 0.0f;
    m_bufferSizes[1] = 0.0f;
    return this;
}

/** plrPlayerMgr_ReleaseResourcePairs @ 0x8218B2E0 | size: 0x90. Destructor of the two streams of a player. */
void plrPlayerMgr_ReleaseResourcePairs(plrPlayerMgr::CharacterStream* streams) {
    for (int lod = plrPlayerMgr::STREAMS_PER_PLAYER - 1; lod >= 0; --lod) {
        if (streams[lod].m_pBuffer != nullptr) {
            rage_UntrackMemory(streams[lod].m_pBuffer);
            XMemFreeDefault(streams[lod].m_pBuffer, kPhysicalMemory);
        }
        delete streams[lod].m_pLoad;
    }
}

/** plrPlayerMgr::DeletingDestructor @ 0x82188D40 | size: 0x98 (was plrPlayerMgr_vfn_0) */
plrPlayerMgr* plrPlayerMgr::DeletingDestructor(uint32_t flags) {
    m_pVtable    = GuestPtr<void*>(0x82039A24);
    m_sinkVtable = 0x82039AB0;
    g_pPlayerMgr = nullptr;
    for (int player = SLOT_COUNT - 1; player >= 0; --player) {
        plrPlayerMgr_ReleaseResourcePairs(m_streams[player]);
    }
    m_sinkVtable = 0x82027B34;
    m_pVtable    = GuestPtr<void*>(0x8203338C);
    rage::ReleaseSingleton(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** plrPlayerMgr::IsType @ 0x82188B38 | size: 0x38 */
bool plrPlayerMgr::IsType(uint32_t typeId) const {
    constexpr uint32_t kTypeId = 0x825C83CC;
    constexpr uint32_t kSceneNodeTypeId = 0x825C93D0;
    return typeId == kTypeId || typeId == kSceneNodeTypeId;
}

/** plrPlayerMgr::RegisterFields @ 0x82189AD8 | size: 0x70 */
void plrPlayerMgr::RegisterFields() {
    RegisterSerializedField(this, "PlayerBufferSize", &m_bufferSizes[0], &g_floatFieldType, 0);
    RegisterSerializedField(this, "PlayerBufferSizeFE", &m_bufferSizes[1], &g_floatFieldType, 0);
}

/** plrPlayerMgr::GetTypeName @ 0x82188B70 | size: 0xC */
const char* plrPlayerMgr::GetTypeName() const {
    return "plrPlayerMgr";
}

/** plrPlayerMgr::Initialize @ 0x82188DD8 | size: 0x5FC (was plrPlayerMgr_vfn_23) */
void plrPlayerMgr::Initialize() {
    constexpr uint32_t kSinkGroups = 0x82;
    RegisterMessageSink(reinterpret_cast<pongMessageSink*>(&m_sinkVtable), kSinkGroups);

    fiAssetManager_PushFolder(&g_assetManager, "$/fx/tex");
    grcTexture* const texture = g_pGrcTextureFactory->Create("skin_specular_cube_map.dds");
    m_pSkinCubeMap = texture;
    g_textureRegistry.Insert("__charcubemap", texture);
    --g_assetManager.m_folderDepth;

    for (auto& streams : m_streams) {
        for (CharacterStream& stream : streams) {
            if (stream.m_pLoad == nullptr) {
                stream.m_pLoad = new pgFileLoad;
            }
            stream.m_character = -1;
            stream.m_variation = -1;
            stream.m_bReady    = 0;
            stream.m_bLoading  = 0;
        }
    }
    for (int lod = 0; lod < STREAMS_PER_PLAYER; ++lod) {
        for (auto& streams : m_streams) {
            const int32_t size = static_cast<int32_t>(m_bufferSizes[lod] * kMegabyte);
            if (streams[lod].m_pBuffer == nullptr) {
                streams[lod].m_pBuffer = rage_AllocateResourceMemory(static_cast<uint32_t>(size));
            }
        }
    }
    ClearRequests();
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        m_pPlayers[slot]    = nullptr;
        m_slotPlayers[slot] = slot;
        m_bLoading[slot]    = 0;
    }

    m_sequenceCount = 20;
    m_pSequences  = gdInputSeq_CreateArray(m_sequenceCount);
    m_ppSequences = new gdInputSeq*[m_sequenceCount];
    for (int i = 0; i < m_sequenceCount; ++i) {
        m_ppSequences[i] = &m_pSequences[i];
    }
    ControllerSequenceSet* const set = g_pZoneSequences;
    set->m_pName = "ITZ";
    for (int i = 0; i < m_sequenceCount; ++i) {
        set->m_pSequences[set->m_count++] = &m_pSequences[i];
    }

    constexpr int kControllerCount = 4;
    for (int i = 0; i < kControllerCount; ++i) {
        ControllerRecord* const record = PlayerRecord(i);
        record->ApplyLayout(0, 0);
        ControllerSequences* const sequences = new ControllerSequences;
        sequences->m_pObject   = this;
        sequences->m_pFunction = reinterpret_cast<void*>(&pongPlayer_AED0_p39);
        sequences->m_argument  = static_cast<uint32_t>(i);
        sequences->m_kind      = 3;
        record->m_pUnk324      = reinterpret_cast<ControllerUnk324*>(sequences);
        sequences->m_pOwner    = record;
        sequences->SetSequences(set);
        sequences->Restart();
    }
    StartLoader();
}

/** plrPlayerMgr::Terminate @ 0x821893D8 | size: 0xEC (was plrPlayerMgr_vfn_24) */
void plrPlayerMgr::Terminate() {
    UnregisterMessageSink(reinterpret_cast<pongMessageSink*>(&m_sinkVtable));
    m_pPlayers[0] = nullptr;
    m_pPlayers[1] = nullptr;
    if (grcTexture* const texture = m_pSkinCubeMap) {
        if (--texture->m_refCount == 0) {
            CallVirtual(texture, 0, 1);
        }
        m_pSkinCubeMap = nullptr;
    }

    sysIpcSetEvent(m_hQuitEvent);
    sysThread_WaitTimeout(m_hQuitDoneEvent, kForever);
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        sysIpcHandle_Close(m_hRequestEvents[slot]);
        sysIpcHandle_Close(m_hLoadingEvents[slot]);
        sysIpcHandle_Close(m_hStopLoadEvents[slot]);
        sysIpcHandle_Close(m_hLoadedEvents[slot]);
        sysIpcHandle_Close(m_hLoadLocks[slot]);
        sysIpcHandle_Close(m_hToLoadLocks[slot]);
        sysIpcHandle_Close(m_hLoadedLocks[slot]);
    }
    sysIpcHandle_Close(m_hQuitEvent);
    sysIpcHandle_Close(m_hQuitDoneEvent);
}

/** plrPlayerMgr::Reset @ 0x821894C8 | size: 0x80 (was plrPlayerMgr_vfn_25) */
void plrPlayerMgr::Reset() {
    for (PlayerView* player : m_pPlayers) {
        if (player != nullptr) {
            pongPlayer_Reset(PlayerOf(player), false);
        }
    }
    ClearRequests();
}

// ── Each frame ──────────────────────────────────────────────────────────────

/** plrPlayerMgr::Update @ 0x82189548 | size: 0xB8 (was plrPlayerMgr_vfn_27) */
void plrPlayerMgr::Update() {
    for (PlayerView* player : m_pPlayers) {
        if (player != nullptr) {
            CallVirtual(player, IsReplay() ? 7 : 2);
        }
    }
    const bool isEnabled[SLOT_COUNT] = { true, true };
    CallVirtual(this, 31, &isEnabled[0], static_cast<int>(SLOT_COUNT));
}

/** plrPlayerMgr::UpdatePlayers @ 0x82189600 | size: 0x138 (was plrPlayerMgr_vfn_31) */
void plrPlayerMgr::UpdatePlayers(const bool* isEnabled, int count) {
    for (int i = 0; i < count; ++i) {
        if (isEnabled[i] && m_pPlayers[i] != nullptr) {
            CallVirtual(m_pPlayers[i], IsReplay() ? 8 : 3);
        }
    }
    FieldAt<uint32_t>(g_pShell, 0x23C) = g_unk825CAEE0;
    for (int i = 0; i < count; ++i) {
        if (isEnabled[i] && m_pPlayers[i] != nullptr && !IsReplay()) {
            CallVirtual(m_pPlayers[i], 5);
        }
    }
}

/** plrPlayerMgr::PostUpdate @ 0x821899E8 | size: 0x88 (was plrPlayerMgr_vfn_28) */
void plrPlayerMgr::PostUpdate() {
    const uint32_t isReplay = IsReplay() ? 1 : 0;
    for (PlayerView* player : m_pPlayers) {
        if (player != nullptr) {
            CallVirtual(player, 6, isReplay, isReplay ^ 1);
        }
    }
}

/** plrPlayerMgr::Draw @ 0x82189A70 | size: 0x5C (was plrPlayerMgr_vfn_29) */
void plrPlayerMgr::Draw() {
    for (PlayerView* player : m_pPlayers) {
        if (player != nullptr) {
            pongPlayer_Draw(player, 0);
        }
    }
}

/** plrPlayerMgr::DrawDebug @ 0x82189AD0 | size: 0x4 (was plrPlayerMgr_vfn_30) */
void plrPlayerMgr::DrawDebug() {
    pcrPostPointBlender_4DA0_2hr();
}

void plrPlayerMgr::EndLoad(int slot) {
    const int player = m_slotPlayers[slot];
    {
        ScopedLock lock(m_hLoadLocks[player]);
        m_bLoading[player] = 0;
    }
    sysIpcResetEvent(m_hStopLoadEvents[m_slotPlayers[slot]]);
}

/**
 * plrPlayerMgr::UpdateLoading @ 0x82189738 | size: 0x2B0 (was plrPlayerMgr_vfn_32)
 *
 * Puts characters that the loader has finished into the game, and starts to
 * load the ones that were asked for.
 */
void plrPlayerMgr::UpdateLoading() {
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        if (sysThread_WaitTimeout(m_hLoadedEvents[m_slotPlayers[slot]], 0) == 0) {
            const int row = m_slotPlayers[slot];
            CharacterRequest loaded;
            {
                ScopedLock lock(m_hLoadedLocks[row]);
                loaded = m_loaded[row];
            }
            pongPlayer* const player = PlayerOf(Stream(slot, loaded.m_lod).m_pPlayer);
            nop_8240E6D0("[PLAYERMGR] character load complete, AddCreatureToLevel() player[%d] char[%d] var[%d] lod[%d]",
                         slot, loaded.m_character, loaded.m_variation, loaded.m_lod);
            pongPlayer_AddToLevel(player);
            nop_8240E6D0("[PLAYERMGR] InitCloth() player[%d] char[%d] var[%d] lod[%d]", slot, loaded.m_character,
                         loaded.m_variation, loaded.m_lod);
            pongPlayer_StartCloth(player);
            nop_8240E6D0("[PLAYERMGR] FinishLoad() player[%d] char[%d] var[%d] lod[%d]", slot, loaded.m_character,
                         loaded.m_variation, loaded.m_lod);
            FinishLoad(slot, loaded.m_lod);
            EndLoad(slot);
        }

        DeactivatePlayerIfRequested(this, slot);
        CharacterRequest& request = m_requests[slot];
        if (request.m_character < 0) {
            continue;
        }
        if (IsCharacterLoading(this, slot)) {
            nop_8240E6D0("[PLAYERMGR] need to wait for player[%d] load to end", slot);
            continue;
        }
        m_bDeactivateRequested[m_slotPlayers[slot]] = 1;
        DeactivatePlayerIfRequested(this, slot);
        nop_8240E6D0("[PLAYERMGR] calling RequestPlayerLoad() player[%d] char[%d] var[%d] lod[%d]", slot,
                     request.m_character, request.m_variation, request.m_lod);
        RequestPlayerLoad(slot, request.m_character, request.m_variation, request.m_lod, false);
        request = { -1, -1, 0 };
    }
}

/**
 * plrPlayerMgr::HandleMessage @ 0x82189B48 | size: 0x28C (was plrPlayerMgr_rtti_9AB0_1)
 *
 * `sink` is the part of the manager at +0x10.
 */
void plrPlayerMgr::HandleMessage(void* sink, const pongMessage* message) {
    plrPlayerMgr* const manager =
        reinterpret_cast<plrPlayerMgr*>(static_cast<uint8_t*>(sink) - offsetof(plrPlayerMgr, m_sinkVtable));
    switch (message->m_id) {
    case kMsgLoadPlayer: {
        int32_t character = 0;
        int32_t variation = 0;
        int32_t lod = 0;
        const int slot = SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1);
        Message_ReadArguments(message, "iii", &character, &variation, &lod);
        const int row = manager->m_slotPlayers[slot];
        StopCharacterLoad(manager, slot);
        manager->m_requests[row] = { character, variation, lod };
        nop_8240E6D0("[PLAYERMGR] load player[%d] char[%d] var[%d] lod[%d] REQUESTED", slot, character, variation, lod);
        break;
    }
    case kMsgResetServe:
        for (PlayerView* player : manager->m_pPlayers) {
            if (player != nullptr) {
                PlayerOf(player)->ResetServePosition();
            }
        }
        break;
    case kMsgSwapSides: {
        const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
        const bool isEvenGame = (score->m_games[0] + score->m_games[1]) % 2 == 0;
        pongPlayer* const first  = PlayerOf(manager->m_pPlayers[manager->m_slotPlayers[0]]);
        pongPlayer* const second = PlayerOf(manager->m_pPlayers[manager->m_slotPlayers[1]]);
        const bool side = MatchSlots()->m_unk14D != 0 ? isEvenGame : !isEvenGame;
        pongPlayer_3628_g(first, side ? 1 : 0);
        pongPlayer_3628_g(second, side ? 0 : 1);
        break;
    }
    case kMsgMakeRemote: {
        PlayerView* const views[] = { manager->m_pPlayers[manager->m_slotPlayers[0]],
                                      manager->m_pPlayers[manager->m_slotPlayers[1]] };
        for (PlayerView* view : views) {
            if (view != nullptr) {
                pongPlayer* const player = PlayerOf(view);
                player->m_unk1D4 = 1;
                static_cast<pongRemotePlayer*>(player->m_pMessageHandler)->SetActive(true);
            }
        }
        MatchSlots()->m_controlMode[0] = 2;
        MatchSlots()->m_controlMode[1] = 2;
        break;
    }
    default:
        break;
    }
}

// ── Setting up a match ──────────────────────────────────────────────────────

/** plrPlayerMgr::AvoidSameVariation @ 0x82189DD8 | size: 0xEC (was plrPlayerMgr_9DD8_p33). Only in a network match. */
void plrPlayerMgr::AvoidSameVariation(int slot) {
    if ((io_Input_poll_9D68(g_pGameData) & 0xFF) == 0) {
        return;
    }
    MatchCharacters* const characters = static_cast<MatchCharacters*>(g_pGameData);
    MatchCharacters::Entry& own = characters->m_entries[slot];
    const MatchCharacters::Entry& other = characters->m_entries[slot == 0 ? 1 : 0];
    if (own.m_variation != other.m_variation || own.m_character != other.m_character) {
        return;
    }
    // The player that gives way is on this machine or on the other one.
    const bool isSecond = MatchSlots()->m_unk14D == 0;
    if ((slot == 0 && isSecond) || (slot == 1 && !isSecond)) {
        nop_8240E6D0("Character and variation is the same for both players! Using alternate variation for the away player.");
        const int32_t character = own.m_character;
        const int32_t variation = own.m_variation == 0 ? 1 : 0;
        own.m_character = character;
        characters->m_copies[slot].m_character = character;
        own.m_variation = variation;
        characters->m_copies[slot].m_variation = variation;
    }
}

/** plrPlayerMgr::StartReplay @ 0x82189EC8 | size: 0x198 (was pongPlayer_9EC8_g) */
void plrPlayerMgr::StartReplay() {
    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (PlayerView* const player = m_pPlayers[i]) {
            const uint8_t isBallTrail = lbl_825C5EC8[0x28];
            if (player->m_pUnk1C4 != nullptr) {
                player->m_pUnk1C4->m_unkD5 = isBallTrail;
            }
            if (player->m_pUnk30 != nullptr) {
                player->m_pUnk30->m_unk121 = isBallTrail;
            }
        }
        if (MatchSlots()->m_controlMode[i] == 1) {
            const uint32_t options = FieldAt<uint32_t>(g_vibrationStateArray, 0x4C + 12 * PlayerRecordIndex(i));
            const uint8_t side = MatchSlots()->m_side[i];
            const uint8_t setting = static_cast<uint8_t>(pongPlayer_7CC0_g(g_pMatchConfig));
            const int32_t index = PlayerRecordIndex(i);
            if (index > -1 && index < 4) {
                PlayerRecord(index)->m_layout = options;
                PlayerRecord(index)->ApplyLayout(side, setting);
            }
        }
    }

    void* const replay = GuestPtr<void>(g_pReplayMgr);
    atSingleton_C100_g(replay);
    if (lbl_825C9A2C == 1) {
        FieldAt<uint32_t>(GuestPtr<void>(g_pReplayMgr), kReplayUnk68CF4) = 2;
        return;
    }
    const auto getAnims = [this](int slot) {
        const void* const creature = PlayerOf(m_pPlayers[m_slotPlayers[slot]])->m_pOpponent;
        return ReadGuestPtr<void>(ReadGuestPtr<void>(creature, 0xA0), 0x1C);
    };
    xe_BB68(GuestPtr<void>(g_pReplayMgr), getAnims(0), getAnims(1));
}

/** plrPlayerMgr::SetUpPlayers @ 0x8218AF40 | size: 0x394 (was pongPlayer_AF40) */
void plrPlayerMgr::SetUpPlayers() {
    pongMatchSlots* const match = MatchSlots();
    pongPlayer* const first  = PlayerOf(m_pPlayers[m_slotPlayers[0]]);
    pongPlayer* const second = PlayerOf(m_pPlayers[m_slotPlayers[1]]);
    const int humanCount = (match->m_controlMode[0] == 1 ? 1 : 0) + (match->m_controlMode[1] == 1 ? 1 : 0);
    const bool isNetworkMatch = (io_Input_poll_9D68(match) & 0xFF) != 0;

    if (humanCount == 0) {
        const bool isSpectator = match->m_unk154 == 3 || lbl_825C9A2C == 2;
        if (isNetworkMatch && !isSpectator) {
            return;
        }
        const int32_t side = match->m_unk14D;
        Place(first, side, isNetworkMatch);
        if (second != nullptr) {
            Place(second, side == 0 ? 1 : 0, isNetworkMatch);
        }
        return;
    }

    if (humanCount == 1 && isNetworkMatch) {
        const int32_t side = match->m_unk14D != 0 ? 1 : 0;
        Place(first, side, false);
        pongPlayer_SetNetDirtyTracking(first, true);
        if (second == nullptr) {
            PlaceMissing(side ^ 1);
            return;
        }
        Place(second, side ^ 1, true);
        if (side == 0) {
            pongPlayer_SetNetDirtyTracking(second, true);
        }
        if (g_dirtyPlayerOption.IsSet()) {
            pongPlayer_SetNetDirtyTracking(second, true);
        }
        return;
    }

    Place(first, 1, false);
    if (humanCount == 1) {
        pongPlayer_SetNetDirtyTracking(first, false);
    }
    if (second == nullptr) {
        PlaceMissing(0);
        return;
    }
    Place(second, 0, false);
}

// ── Loading ─────────────────────────────────────────────────────────────────

static void LoadAll(plrPlayerMgr* manager, int lod) {
    const int32_t characterCount = GetCharacterCount();
    for (int character = 0; character < characterCount; ++character) {
        const int32_t variationCount = FieldAt<int32_t>(GetCharacter(character)->m_pBody, 0x38);
        for (int variation = 0; variation < variationCount; ++variation) {
            manager->RequestPlayerLoad(0, character, variation, lod, true);
        }
    }
}

/** plrPlayerMgr::LoadAllCharacters @ 0x8218A060 | size: 0xA4 (was game_A060) */
void plrPlayerMgr::LoadAllCharacters() {
    nop_8240E6D0("\n----- Loading All Hi-Res Characters -----");
    LoadAll(this, 0);
    nop_8240E6D0("----- Hi-Res Character Load Complete -----\n");
}

/** plrPlayerMgr::LoadAllLowResCharacters @ 0x8218A108 | size: 0xA4 (was game_A108) */
void plrPlayerMgr::LoadAllLowResCharacters() {
    nop_8240E6D0("\n----- Loading All Low-Res Characters -----");
    LoadAll(this, 1);
    nop_8240E6D0("----- Low-Res Character Load Complete -----\n");
}

/** plrPlayerMgr::RequestPlayerLoad @ 0x8218A698 | size: 0x2B0 (was pongPlayer_A698) */
void plrPlayerMgr::RequestPlayerLoad(int slot, int character, int variation, int lod, bool isWaiting) {
    const int row = m_slotPlayers[slot];
    CharacterStream& stream = m_streams[row][lod];
    if (m_pPlayers[row] != nullptr && m_pPlayers[row] != stream.m_pPlayer) {
        nop_8240E6D0("are you requesting loading player of the correct LOD?");
        pongPlayer_Deactivate(PlayerOf(m_pPlayers[row]));
        m_pPlayers[row] = nullptr;
    }

    if (stream.m_character == character && stream.m_variation == variation && stream.m_pPlayer != nullptr
        && stream.m_bReady) {
        if (m_pPlayers[row] == stream.m_pPlayer) {
            return;
        }
        if (m_pPlayers[row] != nullptr) {
            nop_8240E6D0("Player[%d] still active but switching to LOD[%d]", slot, lod);
            pongPlayer_Deactivate(PlayerOf(m_pPlayers[row]));
        }
        m_pPlayers[row] = stream.m_pPlayer;
        pongPlayer_Activate(PlayerOf(stream.m_pPlayer));
        pongPlayer_Reset(PlayerOf(stream.m_pPlayer), false);
        if (HasPauseFlag()) {
            PostLoaded(slot, character);
        }
        PostGameMessagef(kMsgPlayerLoading, SlotMask(slot), "i", variation);
        return;
    }

    if (isWaiting) {
        if (stream.m_bLoading) {
            CancelLoad(slot, lod);
        }
        if (stream.m_pPlayer != nullptr) {
            pongPlayer_AE10_g(this, slot, lod);
        }
        plrPropMgr_LoadPaddle(g_pPlrPropMgr, slot, character);
        StartLoad(slot, character, variation, lod);
        if (m_pPlayers[row] == nullptr || !stream.m_bReady) {
            UpdateLoad(slot, lod, isWaiting);
        }
        return;
    }

    {
        const int current = m_slotPlayers[slot];
        ScopedLock lock(m_hToLoadLocks[current]);
        m_toLoad[current] = { character, variation, lod };
    }
    SetLoading(slot, true);
    nop_8240E6D0("[PLAYERMGR] SET LOAD CHAR EVENT player[%d] char[%d] var[%d] lod[%d]", slot, character, variation, lod);
    sysIpcSetEvent(m_hRequestEvents[row]);
}

/** plrPlayerMgr::SetLoading @ 0x8218A438 | size: 0x54 (was pg_A438_g) */
void plrPlayerMgr::SetLoading(int slot, bool isLoading) {
    const int player = m_slotPlayers[slot];
    ScopedLock lock(m_hLoadLocks[player]);
    m_bLoading[player] = isLoading;
}

/** plrPlayerMgr::StartLoad @ 0x8218A948 | size: 0x204 (was pg_A948) */
void plrPlayerMgr::StartLoad(int slot, int character, int variation, int lod) {
    constexpr int kVariationsPerLod = 5;
    CharacterData* const data = GetCharacter(character);
    const char* const* const names = &FieldAt<const char*>(data->m_pBody, 0x10);
    const char* const fileName = names[lod * kVariationsPerLod + variation];
    CharacterStream& stream = Stream(slot, lod);
    m_pPlayers[m_slotPlayers[slot]] = nullptr;
    stream.m_pPlayer = nullptr;
    stream.m_bReady  = 0;

    fiAssetManager_PushFolder(&g_assetManager, "$/characters");
    const uint32_t size = game_88C8(names[0], lod);
    if (stream.m_character == character && stream.m_variation == variation) {
        nop_8240E6D0("already loaded character for player %d: %s", slot, fileName);
        PostLoaded(slot, stream.m_character);
        --g_assetManager.m_folderDepth;
        return;
    }

    nop_8240E6D0("loading character for player %d: %s (%d)", slot, fileName, character);
    stream.m_character = character;
    stream.m_variation = variation;
    PostGameMessagef(kMsgPlayerLoading, SlotMask(slot), "i", variation);
    char path[256];
    std::snprintf(path, sizeof(path), "%s/%s", kCharacterFolders[lod], fileName);
    stream.m_pPlayer = nullptr;
    pgFileLoad_Start(path, stream.m_pLoad, stream.m_pBuffer);
    stream.m_bLoading = 1;
    nop_8240E6D0("started streaming player[%d] char[%d] var[%d] lod[%d]", slot, character, variation, lod);
    data->m_unk60[lod] = size;
    --g_assetManager.m_folderDepth;
}

/** plrPlayerMgr::UpdateLoad @ 0x8218AB50 | size: 0x190 (was ke_AB50) */
bool plrPlayerMgr::UpdateLoad(int slot, int lod, bool isWaiting) {
    const int row = m_slotPlayers[slot];
    CharacterStream& stream = m_streams[row][lod];
    if (m_pPlayers[row] == nullptr || stream.m_bReady) {
        pgFileLoad* const load = stream.m_pLoad;
        if (!pgFileLoad_Finish(load, isWaiting)) {
            return false;
        }
        uint8_t* const buffer = static_cast<uint8_t*>(load->m_buffer);
        const ResourceHeader* const header = reinterpret_cast<const ResourceHeader*>(buffer);
        stream.m_pPlayer = reinterpret_cast<PlayerView*>(buffer + kResourceHeaderSize);
        const rage::datResourceMap map(stream.m_pPlayer, header->m_fileBase + kResourceHeaderSize, header->m_size);
        if (stream.m_pPlayer != nullptr) {
            pongPlayer_PlaceResource(PlayerOf(stream.m_pPlayer), &map);
        }
    }

    stream.m_bLoading = 0;
    pongPlayer* const player = PlayerOf(stream.m_pPlayer);
    player->m_pLocoState2 = g_pPlrPropMgr->m_pPaddles[slot];
    pongPlayer_SetSlot(player, static_cast<uint32_t>(slot));
    if (isWaiting) {
        pongPlayer_AddToLevel(player);
        pongPlayer_StartCloth(player);
        FinishLoad(slot, lod);
    }
    nop_8240E6D0("finished streaming character for player[%d] lod[%d]", slot, lod);
    return true;
}

/** plrPlayerMgr::CancelLoad @ 0x8218A1B0 | size: 0xD4 (was pg_A1B0_g) */
void plrPlayerMgr::CancelLoad(int slot, int lod) {
    CharacterStream& stream = Stream(slot, lod);
    if (!stream.m_bLoading) {
        return;
    }
    nop_8240E6D0("canceling character load stream for Player[%d] LOD[%d]", slot, lod);
    pgFileLoad_Cancel(stream.m_pLoad);
    stream.m_bReady    = 0;
    stream.m_bLoading  = 0;
    stream.m_character = -1;
    stream.m_variation = -1;
    stream.m_pPlayer   = nullptr;
}

/** plrPlayerMgr::FinishLoad @ 0x8218ACE0 | size: 0x130 (was game_ACE0). The player takes part from now on. */
void plrPlayerMgr::FinishLoad(int slot, int lod) {
    const int row = m_slotPlayers[slot];
    CharacterStream& stream = m_streams[row][lod];
    m_pPlayers[row] = stream.m_pPlayer;
    stream.m_bReady = 1;
    if (HasPauseFlag()) {
        PostLoaded(slot, stream.m_character);
    }

    if (m_pPlayers[row] == nullptr) {
        return;
    }
    void* const creature = PlayerOf(m_pPlayers[row])->m_pOpponent;
    void* const model    = creature ? ReadGuestPtr<void>(creature, 0xA0) : nullptr;
    void* const drawable = model ? ReadGuestPtr<void>(model, 0x14) : nullptr;
    if (drawable == nullptr) {
        return;
    }
    void* const skeleton = ReadGuestPtr<void>(creature, 0xAC);
    const CharacterData* const character = GetCharacter(stream.m_character);
    if (skeleton != nullptr && character != nullptr && character->m_pBody != nullptr) {
        gdCrData_FindBlendTargets(character->m_pBody, drawable, skeleton, stream.m_variation);
    }
}

// ── The loader ──────────────────────────────────────────────────────────────

/** plrPlayerMgr::StartLoader @ 0x8218A490 | size: 0x150 (was xam_A490_g) */
void plrPlayerMgr::StartLoader() {
    for (int slot = 0; slot < SLOT_COUNT; ++slot) {
        m_hRequestEvents[slot]  = xam_CreateEvent(nullptr, 0, 0, nullptr);
        m_hLoadingEvents[slot]  = xam_CreateEvent(nullptr, 1, 0, nullptr);
        m_hStopLoadEvents[slot] = xam_CreateEvent(nullptr, 1, 0, nullptr);
        m_hLoadedEvents[slot]   = xam_CreateEvent(nullptr, 0, 0, nullptr);
        m_hLoadLocks[slot]   = xam_6D28_g(nullptr, 1, 1, nullptr);
        m_hToLoadLocks[slot] = xam_6D28_g(nullptr, 1, 1, nullptr);
        m_hLoadedLocks[slot] = xam_6D28_g(nullptr, 1, 1, nullptr);
    }
    m_hQuitEvent     = xam_CreateEvent(nullptr, 0, 0, nullptr);
    m_hQuitDoneEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    rage_RegisterThread(RunLoader, this, 0x50000, 8, "CharLoadThreadFunc", 1, 5);
}

bool plrPlayerMgr::HasStopped(int slot) {
    return sysThread_WaitTimeout(m_hStopLoadEvents[m_slotPlayers[slot]], 0) == 0;
}

/**
 * plrPlayerMgr::RunLoader @ 0x821883D8 | size: 0x760 (was pg_83D8_g)
 *
 * The thread. Between two steps it looks whether it should stop.
 */
void plrPlayerMgr::RunLoader(void* parameter) {
    plrPlayerMgr* const manager = static_cast<plrPlayerMgr*>(parameter);
    constexpr uint32_t kWaitForRequest = 15;    // in milliseconds
    CharacterRequest requests[SLOT_COUNT] = { { -1, -1, 0 }, { -1, -1, 0 } };

    do {
        for (int slot = 0; slot < SLOT_COUNT; ++slot) {
            if (sysThread_WaitTimeout(manager->m_hRequestEvents[manager->m_slotPlayers[slot]], kWaitForRequest) != 0) {
                continue;
            }
            CharacterRequest& request = requests[slot];
            const auto log = [slot, &request](const char* text) {
                nop_8240E6D0(text, slot, request.m_character, request.m_variation, request.m_lod);
            };
            const auto cancel = [manager, slot, &log](const char* text) {
                sysIpcResetEvent(manager->m_hLoadingEvents[manager->m_slotPlayers[slot]]);
                manager->EndLoad(slot);
                log(text);
            };

            sysIpcSetEvent(manager->m_hLoadingEvents[manager->m_slotPlayers[slot]]);
            if (manager->HasStopped(slot)) {
                cancel("[CHAR LOAD THREAD] CANCEL BEFORE GetAsyncLoadCharInfo() player[%d] char[%d] var[%d] lod[%d]");
                continue;
            }
            {
                const int row = manager->m_slotPlayers[slot];
                ScopedLock lock(manager->m_hToLoadLocks[row]);
                request = manager->m_toLoad[row];
            }
            if (manager->HasStopped(slot)) {
                cancel("[CHAR LOAD THREAD] CANCEL AFTER GetAsyncLoadCharInfo() player[%d] char[%d] var[%d] lod[%d]");
                continue;
            }

            log("[CHAR LOAD THREAD] AsyncUnloadCharacter() player[%d] char[%d] var[%d] lod[%d]");
            const int lod = request.m_lod;
            if (manager->Stream(slot, lod).m_pPlayer != nullptr) {
                pongPlayer_AE10_g(manager, slot, lod);
            }
            log("[CHAR LOAD THREAD] AsyncUnloadCharacter() DONE player[%d] char[%d] var[%d] lod[%d]");
            if (manager->HasStopped(slot)) {
                cancel("[CHAR LOAD THREAD] CANCEL AFTER AsyncUnloadCharacter() player[%d] char[%d] var[%d] lod[%d]");
                continue;
            }

            log("[CHAR LOAD THREAD] StartLoadPaddle() player[%d] char[%d] var[%d] lod[%d]");
            plrPropMgr_LoadPaddle(g_pPlrPropMgr, slot, request.m_character);
            if (manager->HasStopped(slot)) {
                cancel("[CHAR LOAD THREAD] CANCEL AFTER StartLoadPaddle() player[%d] char[%d] var[%d] lod[%d]");
                continue;
            }

            log("[CHAR LOAD THREAD] AsyncStartLoadCharacter() player[%d] char[%d] var[%d] lod[%d]");
            manager->StartLoad(slot, request.m_character, request.m_variation, lod);
            log("[CHAR LOAD THREAD] AsyncStartLoadCharacter() DONE player[%d] char[%d] var[%d] lod[%d]");
            if (manager->HasStopped(slot)) {
                manager->CancelLoad(slot, lod);
                cancel("[CHAR LOAD THREAD] CANCEL AFTER AsyncStartLoadCharacter() player[%d] char[%d] var[%d] lod[%d]");
                continue;
            }

            log("[CHAR LOAD THREAD] BEGIN UpdateAsyncLoad() player[%d] char[%d] var[%d] lod[%d]");
            bool isDone = false;
            bool isStopped = false;
            while (!isDone && !isStopped) {
                const CharacterStream& stream = manager->Stream(slot, lod);
                isDone = stream.m_character < 0 || stream.m_bReady || manager->UpdateLoad(slot, lod, false);
                if (!isDone && manager->HasStopped(slot)) {
                    isStopped = true;
                    manager->CancelLoad(slot, lod);
                    cancel("[CHAR LOAD THREAD] CANCEL AFTER UpdateAsyncLoad() player[%d] char[%d] var[%d] lod[%d]");
                }
            }
            if (isDone) {
                log("[CHAR LOAD THREAD] LOAD COMPLETE player[%d] char[%d] var[%d] lod[%d]");
                {
                    const int row = manager->m_slotPlayers[slot];
                    ScopedLock lock(manager->m_hLoadedLocks[row]);
                    manager->m_loaded[row] = request;
                }
                sysIpcSetEvent(manager->m_hLoadedEvents[manager->m_slotPlayers[slot]]);
            }
            sysIpcResetEvent(manager->m_hLoadingEvents[manager->m_slotPlayers[slot]]);
        }
    } while (sysThread_WaitTimeout(manager->m_hQuitEvent, 0) != 0);
    sysIpcSetEvent(manager->m_hQuitDoneEvent);
}
