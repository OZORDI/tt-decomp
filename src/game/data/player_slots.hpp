/**
 * player_slots.hpp — the two players of a match and the loading of their
 * characters, as kept by plrPlayerMgr
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The object at 0x82606430 calls itself "PLAYERMGR" in its messages.
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"
#include "scene/sg_node.hpp"

class grmShaderGroup;
struct pongPlayer;

/** The part of a pongPlayer the screens touch. */
struct PlayerView {
    struct Drawable {
        uint32_t m_unk00;
        grmShaderGroup* m_pShaderGroup;     // +0x04
    };
    void** m_pVtable;               // +0x000
    uint8_t m_pad004[0x2C];         // +0x004
    struct Creature {
        uint8_t m_pad000[0x10];
        Drawable* m_pDrawable;      // +0x010
        uint8_t m_pad014[0x10C];
        uint8_t m_isVisible;        // +0x120  set while the front end draws the player
        uint8_t m_isSilhouette;     // +0x121  see plrPlayerMgr::StartReplay
    }* m_pPaddle;                   // +0x030
    uint8_t m_pad034[0x190];        // +0x034
    struct CreatureView {
        struct Model {
            uint8_t m_pad00[0x14];
            Drawable* m_pDrawable;  // +0x14
        };

        uint8_t m_pad000[0xA0];
        Model* m_pModel;            // +0x0A0
        uint8_t m_pad0A4[0x30];
        uint8_t m_isVisible;        // +0x0D4  same
        uint8_t m_drawsSilhouette;  // +0x0D5
    }* m_creature;                  // +0x1C4
};

struct pgFileLoad;
class grcTexture;
class gdInputSeq;

/**
 * plrPlayerMgr — a node of the scene graph [vtables @ 0x82039A24, 0x82039AB0 (+0x10)], 0x12C bytes; player_mgr.cpp
 *
 * Both levels of detail of both players have their own memory. A thread loads
 * the characters.
 */
struct plrPlayerMgr : sgNode, pongMessageSink {
    /** A character being loaded for a player, or already used by one. 0x18 bytes. */
    struct CharacterStream {
        void* m_pBuffer;            // +0x00  resource memory
        int32_t m_character;        // +0x04  negative when unused
        int32_t m_variation;        // +0x08
        uint8_t m_bReady;           // +0x0C
        uint8_t m_bLoading;         // +0x0D  the file is being read
        pgFileLoad* m_pLoad;        // +0x10
        PlayerView* m_pPlayer;      // +0x14  inside the buffer

        CharacterStream();                                  // @ 0x821883B0
    };
    /** Which character a player gets. */
    struct CharacterRequest {
        int32_t m_character;        // +0x00  negative for none
        int32_t m_variation;        // +0x04
        int32_t m_lod;              // +0x08
    };
    enum { SLOT_COUNT = 2, STREAMS_PER_PLAYER = 2 };

    CharacterStream m_streams[SLOT_COUNT][STREAMS_PER_PLAYER];  // +0x14  by level of detail
    PlayerView* m_pPlayers[SLOT_COUNT] = {};    // +0x74
    float m_bufferSizes[STREAMS_PER_PLAYER] = {};   // +0x7C  "PlayerBufferSize", "PlayerBufferSizeFE", in MB
    int32_t m_slotPlayers[SLOT_COUNT] = {0, 1}; // +0x84  index into every array here but this one
    grcTexture* m_pSkinCubeMap = nullptr;       // +0x8C
    int32_t m_sequenceCount = 0;    // +0x90  of the stick movements for the zone
    gdInputSeq* m_pSequences = nullptr;         // +0x94
    gdInputSeq** m_ppSequences = nullptr;       // +0x98
    CharacterRequest m_requests[SLOT_COUNT];    // +0x9C  the player is only drawn while there is none
    uint8_t m_bDeactivateRequested[SLOT_COUNT]; // +0xB4
    void* m_hRequestEvents[SLOT_COUNT];         // +0xB8  start the loader
    void* m_hLoadingEvents[SLOT_COUNT];         // +0xC0  set while a character is loading
    void* m_hStopLoadEvents[SLOT_COUNT];        // +0xC8  asks the loader to stop
    void* m_hLoadedEvents[SLOT_COUNT];          // +0xD0  set by the loader when it is done
    void* m_hQuitEvent;             // +0xD8  ends the loader
    void* m_hQuitDoneEvent;         // +0xDC
    void* m_hLoadLocks[SLOT_COUNT]; // +0xE0  semaphores guarding m_bLoading
    uint8_t m_bLoading[SLOT_COUNT] = {};    // +0xE8
    void* m_hToLoadLocks[SLOT_COUNT];           // +0xEC  guard m_toLoad
    CharacterRequest m_toLoad[SLOT_COUNT];      // +0xF4  for the loader
    void* m_hLoadedLocks[SLOT_COUNT];           // +0x10C  guard m_loaded
    CharacterRequest m_loaded[SLOT_COUNT];      // +0x114  what it has loaded

    /** The player of a slot of g_pPlayerMgr. Expanded inline everywhere. */
    static inline PlayerView* GetPlayer(int slot);
    /** The same as the real class; GetPlayer goes when no file uses PlayerView any more. */
    static inline pongPlayer* GetSlotPlayer(int slot);

    /** Also becomes g_pPlayerMgr. @ 0x82188BE8 */
    plrPlayerMgr();
    ~plrPlayerMgr() override;                               // [0]  @ 0x82188D40, from the sink 0x8218B2D8
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x82188B38
    void RegisterFields() override;                         // [21] @ 0x82189AD8
    const char* GetTypeName() const override;               // [22] @ 0x82188B70
    void Initialize() override;                             // [23] @ 0x82188DD8
    void Terminate() override;                              // [24] @ 0x821893D8
    void Reset() override;                                  // [25] @ 0x821894C8
    void Update() override;                                 // [27] @ 0x82189548
    void PostUpdate() override;                             // [28] @ 0x821899E8
    void Draw() override;                                   // [29] @ 0x82189A70
    void DrawDebug() override;                              // [30] @ 0x82189AD0
    virtual void UpdatePlayers(const bool* isEnabled, int count);   // [31] @ 0x82189600
    virtual void UpdateLoading();                           // [32] @ 0x82189738

    void Process(const pongMessage* message) override;    // [1] of the second vtable  @ 0x82189B48

    /** Gives a player a variation the other one does not have, if both have the same. @ 0x82189DD8 */
    void AvoidSameVariation(int slot);
    void StartReplay();                                     // @ 0x82189EC8
    /** Gives the players their sides and tells whether they are here or on another machine. @ 0x8218AF40 */
    void SetUpPlayers();

    void LoadAllCharacters();                               // @ 0x8218A060
    void LoadAllLowResCharacters();                         // @ 0x8218A108
    /** @ 0x8218A698 */
    void RequestPlayerLoad(int slot, int character, int variation, int lod, bool isWaiting);
    void SetLoading(int slot, bool isLoading);              // @ 0x8218A438
    void StartLoad(int slot, int character, int variation, int lod);    // @ 0x8218A948
    bool UpdateLoad(int slot, int lod, bool isWaiting);     // @ 0x8218AB50  true when it is done
    void UnloadCharacter(int slot, int lod);                // @ 0x8218AE10
    void CancelLoad(int slot, int lod);                     // @ 0x8218A1B0
    void FinishLoad(int slot, int lod);                     // @ 0x8218ACE0
    void StartLoader();                                     // @ 0x8218A490
    /** Called when a controller has begun one of the stick movements. @ 0x8218AED0 */
    static void OnSequenceEntered(const plrPlayerMgr* manager, int controller, const gdInputSeq* sequence);
    static void RunLoader(void* manager);                   // @ 0x821883D8  a thread

private:
    void EndLoad(int slot);
    bool HasStopped(int slot);
    CharacterStream& Stream(int slot, int lod) { return m_streams[m_slotPlayers[slot]][lod]; }
    void ClearRequests();
};
static_assert(sizeof(void*) != 4 || sizeof(plrPlayerMgr) == 0x12C, "plrPlayerMgr size");

using PlayerManagerView = plrPlayerMgr;

extern void* g_pPlayerMgr;                  // @ 0x82606430

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

inline PlayerManagerView* GetPlayerManager() {
    return static_cast<PlayerManagerView*>(g_pPlayerMgr);
}

inline PlayerView* plrPlayerMgr::GetPlayer(int slot) {
    const plrPlayerMgr* const manager = GetPlayerManager();
    return manager->m_pPlayers[manager->m_slotPlayers[slot]];
}

inline pongPlayer* plrPlayerMgr::GetSlotPlayer(int slot) {
    return reinterpret_cast<pongPlayer*>(GetPlayer(slot));
}

// Whether the player of a slot uses the given stream and its character is loaded.
bool IsPlayerStreamReady(const PlayerManagerView* manager, int slot, int stream);   // @ 0x82188280

// Whether a character is loaded into a stream of a slot, in the given outfit.
bool IsCharacterLoaded(const PlayerManagerView* manager, int slot, int character, int costume, int stream);  // @ 0x821882F0

// Character of the player in a slot; a fixed default when it has none yet.
int GetSlotCharacter(int slot);                                                     // @ 0x821C9B70

// Marks the player of a slot for removal once its character has stopped
// loading.
inline void RequestPlayerDeactivation(PlayerManagerView* manager, int slot) {
    manager->m_bDeactivateRequested[manager->m_slotPlayers[slot]] = 1;
    rage_DebugLog("[PLAYERMGR] deactivate player[%d] REQUESTED", slot);
}

// Removes the player of a slot when that was requested and nothing is loading.
void DeactivatePlayerIfRequested(PlayerManagerView* manager, int slot);             // @ 0x8218A5E0

bool IsCharacterLoading(PlayerManagerView* manager, int slot);  // expanded inline
void StopCharacterLoad(PlayerManagerView* manager, int slot);                       // @ 0x8218A340
void StopAllCharacterLoad(PlayerManagerView* manager);                              // @ 0x8218A2E8

void plrPlayerMgr_DrawPlayerConditional(plrPlayerMgr* manager, uint32_t slot);      // @ 0x8218A288
