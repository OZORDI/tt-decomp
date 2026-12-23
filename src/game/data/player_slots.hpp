/**
 * player_slots.hpp — the two players of a match and the loading of their
 * characters, as kept by plrPlayerMgr
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The object at 0x82606430 calls itself "PLAYERMGR" in its messages.
 */
#pragma once

#include <cstdint>

class grmShaderGroup;

/** The part of a pongPlayer the screens touch. */
struct PlayerView {
    struct Drawable {
        uint32_t m_unk00;
        grmShaderGroup* m_pShaderGroup;     // +0x04
    };
    void** m_pVtable;               // +0x000
    uint8_t m_unk004[0x2C];         // +0x004
    struct Creature {
        uint8_t m_unk000[0x10];
        Drawable* m_pDrawable;      // +0x010
        uint8_t m_unk014[0x10C];
        uint8_t m_unk120;           // +0x120  set while the front end draws the player
    }* m_pUnk30;                    // +0x030
    uint8_t m_unk034[0x190];        // +0x034
    struct Unk1C4 {
        struct Model {
            uint8_t m_unk00[0x14];
            Drawable* m_pDrawable;  // +0x14
        };

        uint8_t m_unk000[0xA0];
        Model* m_pModel;            // +0x0A0
        uint8_t m_unk0A4[0x30];
        uint8_t m_unkD4;            // +0x0D4  same
    }* m_pUnk1C4;                   // +0x1C4
};

/** The part of plrPlayerMgr that concerns the two players. Offsets are the original's. */
struct PlayerManagerView {
    /** A character being loaded for a player, or already used by one. 0x18 bytes. */
    struct CharacterStream {
        uint32_t m_unk00;
        int32_t m_character;        // +0x04  negative when unused
        uint32_t m_unk08;
        uint8_t m_bReady;           // +0x0C
        uint32_t m_unk10;
        PlayerView* m_pPlayer;      // +0x14
    };
    enum { SLOT_COUNT = 2, STREAMS_PER_PLAYER = 2 };

    void** m_pVtable;               // +0x00
    uint8_t m_unk04[0x10];          // +0x04
    CharacterStream m_streams[SLOT_COUNT][STREAMS_PER_PLAYER];  // +0x14
    PlayerView* m_pPlayers[SLOT_COUNT];         // +0x74
    uint8_t m_unk7C[8];             // +0x7C
    int32_t m_slotPlayers[SLOT_COUNT];          // +0x84  index into every array here but this one
    uint8_t m_unk8C[0x10];          // +0x8C
    struct {
        int32_t m_unk00;            // the player is only drawn while this is negative
        uint8_t m_unk04[8];
    } m_unk9C[SLOT_COUNT];          // +0x9C
    uint8_t m_bDeactivateRequested[SLOT_COUNT]; // +0xB4
    uint8_t m_unkB6[0x0A];          // +0xB6
    void* m_hLoadingEvents[SLOT_COUNT];         // +0xC0  set while a character is loading
    void* m_hStopLoadEvents[SLOT_COUNT];        // +0xC8  asks the loader to stop
    uint8_t m_unkD0[0x10];          // +0xD0
    void* m_hLoadLocks[SLOT_COUNT]; // +0xE0  semaphores guarding m_bLoading
    uint8_t m_bLoading[SLOT_COUNT]; // +0xE8
};

struct plrPlayerMgr;

PlayerManagerView* GetPlayerManager();

// Whether the player of a slot uses the given stream and its character is loaded.
bool IsPlayerStreamReady(const PlayerManagerView* manager, int slot, int stream);   // @ 0x82188280

// Character of the player in a slot; a fixed default when it has none yet.
int GetSlotCharacter(int slot);                                                     // @ 0x821C9B70

// Marks the player of a slot for removal once its character has stopped
// loading. Expanded inline by the states.
void RequestPlayerDeactivation(PlayerManagerView* manager, int slot);

// Removes the player of a slot when that was requested and nothing is loading.
void DeactivatePlayerIfRequested(PlayerManagerView* manager, int slot);             // @ 0x8218A5E0

bool IsCharacterLoading(PlayerManagerView* manager, int slot);  // expanded inline
void StopCharacterLoad(PlayerManagerView* manager, int slot);                       // @ 0x8218A340
void StopAllCharacterLoad(PlayerManagerView* manager);                              // @ 0x8218A2E8

void plrPlayerMgr_DrawPlayerConditional(plrPlayerMgr* manager, uint32_t slot);      // @ 0x8218A288
