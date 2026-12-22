/**
 * pong_player_setup.cpp — Giving a player a slot, activating and resetting it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"
#include "pong_blender.hpp"

#include "game/creature/pong_mover.hpp"
#include "game/match/pong_context.hpp"

using namespace pongGuest;

struct pongCreature;

extern void*    g_controllerArray;         // @ 0x8271A3A8
extern void*    g_pCameraMgr;              // @ 0x8260641C
extern void*    g_phSimulatorPtr;          // @ 0x825F5BD0
extern uint32_t g_playerManagerPtr;        // @ 0x826065E4  guest address of the physics level
extern uint8_t  g_unk82630710[];           // @ 0x82630710  argument for the objects at +0x1804
extern float    g_unk825C8104;             // @ 0x825C8104
extern uint32_t g_messageSinkCount;        // @ 0x825F3864
extern uint32_t g_messageSinks[];          // @ 0x825F3868
extern const char* g_optionNoPlayerDraw[]; // @ 0x825C9F28
extern const char* g_optionNoPonytail[];       // @ 0x825CAF68
extern void*    g_charViewData_ptr;        // @ 0x8271A2F0
extern const float g_kFloatMinusOne;       // @ 0x825C5938  -1.0

extern void  pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode);  // @ 0x820C6CF8
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName,
                                       unsigned int, unsigned int);          // @ 0x8214B8D8

// Not decompiled.
extern void game_A560(void* part, void* instance, void* skeleton, int32_t slot, int which);  // @ 0x820FA560
extern void game_AF28(void* part, int32_t slot, int which);     // @ 0x820FAF28  starts the thread of a simulated part
extern void pg_B320_g(void* part);                              // @ 0x820FB320  stops it
extern void game_56B0(void* creature);                          // @ 0x820C56B0
extern void game_3B78(void* accessory);                         // @ 0x82383B78  adds it to the physics level
extern void game_2AE8(void* object);                            // @ 0x82382AE8
extern void fxString_Init(void* string, void* skeleton);        // @ 0x82383070
extern void fxHair_Init(void* hair, void* creature);            // @ 0x820FF078
extern void game_F188(void* hair);                              // @ 0x820FF188
extern void LocomotionStateAnim_FDC0_g(void* hairList, const void* frame, void* skeleton);  // @ 0x820FFDC0
extern void pongPlayer_5F70_g(void* shotEntry);                 // @ 0x821D5F70
extern int  pongPlayer_0A10_g(void* aiPlayer);                  // @ 0x821A0A10
extern int32_t game_F550(void* controllers, const char* name);  // @ 0x8220F550  index of a rumble effect
extern bool game_CFE0(void* replayMgr, int32_t slot);           // @ 0x821CCFE0
extern void game_D460(void* replayMgr, int32_t slot, const void* matrix, const void* frame,
                      float time);                              // @ 0x821CD460
extern void phSimulator_AddInstance(void* simulator, void* instance);           // @ 0x822C4800
extern void phSimulator_RemoveInstance(void* simulator, uint32_t levelIndex);   // @ 0x822C48A8
extern void phSimulator_RemoveUpdateObject(void* simulator, void* object);      // @ 0x822C1C00

namespace {

constexpr float    kAccessoryFadeTime = 0.75f;    // @ 0x82079B8C
constexpr uint16_t kNoLevelIndex      = 0xFFFF;
constexpr int      kLimbBoneCount     = 8;

const char* const kLimbBoneNames[kLimbBoneCount] = {  // @ 0x825C8154
    "elbow_r", "wrist_r", "elbow_l", "wrist_l", "knee_r", "ankle_r", "knee_l", "ankle_l",
};

/** Objects the physics level updates: pointers at +0x28, count at +0x2C. */
struct UpdateList {
    uint8_t  _pad00[0x28];  // +0x00
    uint32_t m_pObjects;    // +0x28
    uint16_t m_count;       // +0x2C
};

/** One point of a string. */
struct StringPoint {
    uint8_t _pad00[0x10];   // +0x00
    vec3    m_unk10;        // +0x10
    vec3    m_unk20;        // +0x20
    uint8_t m_unk30;        // +0x30
    float   m_unk34;        // +0x34
};

struct StringPart {
    uint32_t m_pPoints;     // +0x00  guest array of guest pointers
    uint16_t m_pointCount;  // +0x04
    uint8_t  _pad06[2];     // +0x06
    uint8_t  m_unk08;       // +0x08
};

/** The object at pongPlayer +0x17F0. */
struct PlayerUnk17F0 {
    float   m_unk00;        // +0x00
    float   m_unk04;        // +0x04
    float   m_unk08;        // +0x08
    float   m_unk0C;        // +0x0C
    float   m_unk10;        // +0x10
    float   m_unk14;        // +0x14
    uint8_t _pad18[4];      // +0x18
    uint8_t m_unk1C;        // +0x1C
    uint8_t m_unk1D;        // +0x1D
    uint8_t m_unk1E;        // +0x1E
    uint8_t m_unk1F;        // +0x1F
    uint8_t m_unk20;        // +0x20
    uint8_t m_unk21;        // +0x21
    uint8_t m_unk22;        // +0x22
    int32_t m_unk24;        // +0x24
    float   m_unk28;        // +0x28
    uint8_t m_unk2C;        // +0x2C
    float   m_unk30;        // +0x30
    uint8_t m_unk34;        // +0x34
    float   m_unk38;        // +0x38
};

template <typename T>
T* ListEntry(uint32_t array, int32_t index) {
    return GuestPtr<T>(GuestPtr<uint32_t>(array)[index]);
}

TransitionBlend* Accessory(const pongPlayer* player, int32_t index) {
    return GuestPtr<TransitionBlend>(static_cast<const uint32_t*>(player->m_pAccessories)[index]);
}

/** One of the two simulated parts of the creature's model, null when absent. */
void* SimulatedPart(const pongPlayer* creature, int which) {
    const void* drawable = ReadGuestPtr<void>(ReadGuestPtr<void>(creature, 0xA0), 0x14);
    return ReadGuestPtr<void>(drawable, which == 0 ? 0xD8 : 0xDC);
}

/** Level index of a physics instance's archetype object, 0xFFFF without one. */
uint16_t LevelIndex(const void* part) {
    return part ? FieldAt<uint16_t>(part, 0x08) : kNoLevelIndex;
}

pongMessageSink* SinkOf(void* object, uint32_t offset) {
    return reinterpret_cast<pongMessageSink*>(static_cast<uint8_t*>(object) + offset);
}

void SetIdentity(float (*matrix)[4]) {
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            matrix[row][column] = row == column ? 1.0f : 0.0f;
    for (int column = 0; column < 4; ++column)
        matrix[3][column] = 0.0f;
}

}  // namespace

// ── Slot ────────────────────────────────────────────────────────────────────

/**
 * pongPlayer_SetSlot @ 0x8218B6F0 | size: 0x3DC (was pongPlayer_B6F0_g)
 *
 * Gives the player and everything that belongs to it the slot 0 or 1 (another
 * value keeps the old one), then resets and activates the player.
 */
void pongPlayer_SetSlot(pongPlayer* player, uint32_t slot) {
    if (slot <= 1)
        player->m_inputSlotIdx = static_cast<int32_t>(slot);

    pongPlayer* const creature = player->m_pOpponent;
    creature->m_swingInputSlot = player->m_inputSlotIdx;
    pongBlender_SetPlayerIndex(creature->m_pPlayerState, player->m_inputSlotIdx);
    const int32_t index = creature->m_swingInputSlot;
    FieldAt<uint32_t>(creature->m_pPhysicsBound, 0x70) =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(creature));
    FieldAt<int32_t>(creature->m_pPhysicsBound, 0x44) = index;
    FieldAt<int32_t>(ReadGuestPtr<void>(creature, 0xC0), 0x04) = index;
    if (void* driver = creature->m_pDebugDrawObject) {
        FieldAt<int32_t>(driver, 0x38) = index;
        FieldAt<int32_t>(ReadGuestPtr<void>(driver, 0x34), 0x08) = index;
        if (int32_t* unk30 = ReadGuestPtr<int32_t>(driver, 0x30))
            *unk30 = index;
    }
    FieldAt<int32_t>(player->m_unk1840, 0x24) = player->m_inputSlotIdx;
    FieldAt<int32_t>(ShotEntry(player->m_inputSlotIdx), -0x08) = player->m_inputSlotIdx;

    uint8_t* const ai = static_cast<uint8_t*>(player->m_pActionState);
    player->m_unk1C0 = FieldAt<uint32_t>(GuestPtr<void>(g_gameBallStatePtr), 0);
    FieldAt<uint32_t>(ai, 0x30)  = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(player));
    FieldAt<uint32_t>(ai, 0xAA8) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ai));
    for (uint32_t base : {0x7CCu, 0x95Cu}) {
        for (int i = 0; i < 5; ++i) {
            FieldAt<uint8_t>(ai, base + i * 0x50)     = 0;
            FieldAt<uint8_t>(ai, base + i * 0x50 + 1) = 1;
        }
    }
    FieldAt<uint32_t>(ai, 0x750) = 0;
    pongPlayer_0A10_g(ai);

    CallVirtual(player->m_pMessageHandler, 1, player);
    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    tracker->m_pOwner = player;

    // The creature's +0xAC is its skeleton here, not a swing result.
    void* const skeleton = creature ? ReadGuestPtr<void>(creature, 0xAC) : nullptr;
    if (skeleton) {
        if (const pongPartList* strings = static_cast<const pongPartList*>(player->m_pClothes)) {
            for (int32_t i = 0; i < strings->m_partCount; ++i)
                fxString_Init(ListEntry<void>(strings->m_pParts, i), skeleton);
        }
        if (const pongPartList* hair = static_cast<const pongPartList*>(player->m_pHair)) {
            for (int32_t i = 0; i < hair->m_partCount; ++i)
                fxHair_Init(ListEntry<void>(hair->m_pParts, i), creature);
        }
    }
    for (int i = 0; i < kLimbBoneCount; ++i) {
        if (!player->m_pOpponent)
            continue;
        const void* data = ReadGuestPtr<void>(player->m_pOpponent, 0xAC);
        if (!data)
            continue;
        if (const void* bone = AnimSkeletonData_FindBone(ReadGuestPtr<void>(data, 0x04), kLimbBoneNames[i], 0, 0))
            player->m_limbBones[i] = FieldAt<uint16_t>(bone, 0x14);
    }
    for (void* object : player->m_pCreatureSlots) {
        if (object)
            CallVirtual(object, 3, 1, 0, g_unk82630710);
    }

    pongPlayer_Reset(player, false);
    player->m_unk1854 = 1;
    player->RegisterDebugDrawEntries();
    player->m_unk18F0 = 0.0f;
    player->m_unk18F4 = 0.0f;
    player->m_unk1918.Reset();
    player->m_unk1984    = 0.0f;
    player->m_unk1950    = 1;
    player->m_unk1954    = 0.0f;
    player->m_bActivated = 1;
    player->m_unk1964    = 0.0f;
    player->m_unk196C    = 1;
    player->m_unk1960    = 0.0f;
    player->m_unk195C    = 0;
    player->m_unk1958    = 0.0f;
    player->m_unk195D    = 0;
    player->m_unk196D    = 0;
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), player->m_inputSlotIdx);

    const uint8_t side = MatchSlots()->m_side[player->m_inputSlotIdx];
    tracker->m_gridA.m_zone = 1;
    tracker->m_gridA.m_mode = side;
    tracker->m_gridA.Initialize(side, 0);
    tracker->m_gridB.m_mode = side;
    tracker->m_gridB.m_zone = 0;
    tracker->m_gridB.Initialize(side, 0);
    FieldAt<int32_t>(tracker, 0x1584) = game_F550(g_controllerArray, "FootStompVibe");

    player->m_deferredCall.Flush();
    player->m_unk19E4 = 1.0f;
    player->m_unk198C = 1;
    player->m_unk19E8 = 0.65f;  // @ 0x825C8110
}

/** pongPlayer_StartCloth @ 0x8218BAD0 | size: 0x64 (was game_BAD0) */
void pongPlayer_StartCloth(pongPlayer* player) {
    pongPlayer* const creature = player->m_pOpponent;
    const int32_t slot = player->m_inputSlotIdx;
    for (int which = 0; which < 2; ++which) {
        if (void* part = SimulatedPart(creature, which))
            game_A560(part, creature->m_pPhysicsBody, ReadGuestPtr<void>(creature, 0xAC), slot, which);
    }
}

/**
 * pongPlayer_ShowAccessories @ 0x8218BBE0 | size: 0xF8 (was pongPlayer_BBE0_g)
 *
 * Fades the accessories in (section non-zero) or out, at once in play mode 7.
 */
void pongPlayer_ShowAccessories(pongPlayer* player, uint8_t section) {
    const float duration = player->m_playMode == 7 ? 0.0f : kAccessoryFadeTime;
    for (int32_t i = 0; i < player->m_accessoryCount; ++i) {
        TransitionBlend* const accessory = Accessory(player, i);
        if (accessory->m_disabled)
            continue;
        const uint8_t reached = accessory->m_reached;
        accessory->m_duration = duration;
        accessory->m_section  = section;
        if (reached == 0 && section != 0 && accessory->m_value == 0.0f) {
            for (int32_t j = 0; j < accessory->m_objectCount; ++j)
                CallVirtual(ListEntry<void>(accessory->m_pObjects, j), 1);
        }
    }
}

// ── Activation ──────────────────────────────────────────────────────────────

/** pongPlayer_Activate @ 0x8218BCD8 | size: 0xE8 */
void pongPlayer_Activate(pongPlayer* player) {
    if (player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Activate() - creature already activated");
        return;
    }
    pongPlayer_AddToLevel(player);
    if (const pongPlayer* creature = player->m_pOpponent) {
        for (int which = 0; which < 2; ++which) {
            if (void* part = SimulatedPart(creature, which))
                game_AF28(part, creature->m_swingInputSlot, which);
        }
    }

    const uint32_t sink = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(player)) + 4;
    bool isRegistered = false;
    for (uint32_t i = 0; i < g_messageSinkCount && !isRegistered; ++i)
        isRegistered = g_messageSinks[i] == sink;
    if (!isRegistered)
        player->RegisterDebugDrawEntries();
    player->m_bActivated = 1;
}

/** pongPlayer_Deactivate @ 0x8218BDC0 | size: 0x11C */
void pongPlayer_Deactivate(pongPlayer* player) {
    nop_8240E6D0("ENTER pongPlayer::Deactivate()");
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Activate() - creature already deactivated");  // [sic]
        return;
    }
    player->m_bActivated = 0;
    nop_8240E6D0("pongPlayer::Deactivate() - SetLocalRemoteStatus()");
    player->m_unk1D4 = 0;

    nop_8240E6D0("pongPlayer::Deactivate() - UnRegisterMessages()");
    UnregisterMessageSink(SinkOf(player, 4));
    pongPlayer* const creature = player->m_pOpponent;
    pongPlayerState* const blender = creature->m_pPlayerState;
    if (blender->m_pSwingBlender) {
        UnregisterMessageSink(SinkOf(blender->m_pSwingBlender, 4));
        UnregisterMessageSink(SinkOf(blender, 4));
    }
    if (creature->m_pDebugDrawObject)
        UnregisterMessageSink(SinkOf(creature->m_pDebugDrawObject, 0));
    UnregisterMessageSink(player->m_unk1840 ? SinkOf(player->m_unk1840, 4) : nullptr);

    if (const pongPlayer* owner = player->m_pOpponent) {
        nop_8240E6D0("pongPlayer::Deactivate() - StopClothThreads()");
        for (int which = 0; which < 2; ++which) {
            if (void* part = SimulatedPart(owner, which))
                pg_B320_g(part);
        }
    }
    nop_8240E6D0("pongPlayer::Deactivate() - RemoveCreatureFromLevel()");
    pongPlayer_RemoveFromLevel(player);
    nop_8240E6D0("EXIT pongPlayer::Deactivate()");
}

/** pongPlayer_AddToLevel @ 0x8218E890 | size: 0x90 (was game_E890) */
void pongPlayer_AddToLevel(pongPlayer* player) {
    game_56B0(player->m_pOpponent);
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        game_3B78(Accessory(player, i));

    if (const void* object = player->m_unk181C) {
        UpdateList* const updates = static_cast<UpdateList*>(g_phSimulatorPtr);
        GuestPtr<uint32_t>(updates->m_pObjects)[updates->m_count] = FieldAt<uint32_t>(object, 0x30);
        ++updates->m_count;
        phSimulator_AddInstance(updates, ReadGuestPtr<void>(object, 0x38));
    }
}

/** pongPlayer_RemoveFromLevel @ 0x8218E920 | size: 0x188 (was game_E920) */
void pongPlayer_RemoveFromLevel(pongPlayer* player) {
    pongPlayer* const creature = player->m_pOpponent;
    if (FieldAt<uint32_t>(ReadGuestPtr<void>(creature, 0xA0), 0x18) != 0)
        CallVirtual(creature->m_pPhysicsBody, 42);
    FieldAt<uint32_t>(ReadGuestPtr<void>(creature, 0xAC), 0x08) = 0;

    for (int32_t i = 0; i < player->m_accessoryCount; ++i) {
        const TransitionBlend* const accessory = Accessory(player, i);
        for (int32_t j = 0; j < accessory->m_objectCount; ++j) {
            UpdateList* const updates = static_cast<UpdateList*>(g_phSimulatorPtr);
            const uint32_t object = GuestPtr<uint32_t>(accessory->m_pObjects)[j];
            uint32_t* const objects = GuestPtr<uint32_t>(updates->m_pObjects);
            for (int32_t k = 0; k < updates->m_count; ++k) {
                if (objects[k] == object) {
                    --updates->m_count;
                    objects[k] = objects[updates->m_count];
                    break;
                }
            }
            const void* instance = ReadGuestPtr<void>(ListEntry<void>(accessory->m_pObjects, j), 0x54);
            phSimulator_RemoveInstance(updates, LevelIndex(ReadGuestPtr<void>(instance, 0x10)));
        }
    }
    if (const void* object = player->m_unk181C) {
        phSimulator_RemoveUpdateObject(g_phSimulatorPtr, ReadGuestPtr<void>(object, 0x30));
        const void* instance = ReadGuestPtr<void>(object, 0x38);
        phSimulator_RemoveInstance(g_phSimulatorPtr, LevelIndex(ReadGuestPtr<void>(instance, 0x10)));
    }
}

// ── Reset ───────────────────────────────────────────────────────────────────

/** pongPlayer_Reset @ 0x8218BEE0 | size: 0x7AC (was pongPlayer_BEE0_g). Back to how a player is before a point. */
void pongPlayer_Reset(pongPlayer* player, bool isFullReset) {
    g_unk825C8104 = -3.40282347e+38f;
    if (isFullReset) {
        player->m_unk1D4 = -1;
        player->m_unk1D8 = -1;
    }
    CallVirtual(player->m_pMessageHandler, 3);
    // Slot 3 of the creature's phUpdateObject.
    CallVirtual(reinterpret_cast<uint8_t*>(player->m_pOpponent) + 0x10, 3,
                GuestPtr<void>(g_playerManagerPtr), g_phSimulatorPtr);
    player->UpdateServeSpeed();

    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    shot->Unlock();
    pongPlayer_5F70_g(shot);
    shot->Lock();

    PlayerUnk17F0* const unk17F0 = static_cast<PlayerUnk17F0*>(player->m_unk17F0);
    unk17F0->m_unk1C = 0;
    unk17F0->m_unk00 = 0.0f;
    unk17F0->m_unk1D = 1;
    unk17F0->m_unk08 = 0.0f;
    unk17F0->m_unk1E = 0;
    unk17F0->m_unk04 = 0.0f;
    unk17F0->m_unk1F = 0;
    unk17F0->m_unk0C = 0.0f;
    unk17F0->m_unk20 = 0;
    unk17F0->m_unk10 = 0.0f;
    unk17F0->m_unk21 = 0;
    unk17F0->m_unk14 = 0.0f;
    unk17F0->m_unk24 = 0;
    unk17F0->m_unk28 = 0.0f;
    unk17F0->m_unk2C = 0;
    unk17F0->m_unk30 = 0.0f;
    unk17F0->m_unk34 = 0;
    unk17F0->m_unk38 = 0.0f;
    unk17F0->m_unk22 = 0;

    FieldAt<uint8_t>(player->m_pOpponent, 0xD4) = g_optionNoPlayerDraw[1] == nullptr;
    FieldAt<uint8_t>(player->m_pLocoState2, 0x120) = 1;

    if (player->m_unk18B8 || player->m_pOpponent->m_bSwingActive) {
        player->m_unk18B8 = 0;
        player->m_pOpponent->SetSwingActiveState(false);
    }
    if (player->m_playMode != 7) {
        if (MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 0 || pongPlayer_5B60_gen(player)) {
            void* const ai = player->m_pActionState;
            FieldAt<float>(ai, 0x4E4)   = 0.0f;
            FieldAt<uint8_t>(ai, 0x4E3) = 0;
            FieldAt<float>(ai, 0x4E8)   = 0.0f;
            FieldAt<uint8_t>(ai, 0x3D)  = 0;
            FieldAt<uint8_t>(ai, 0x4E2) = 0;
        }
    }
    player->m_playMode = 7;
    pongCreature_SetPlayMode(reinterpret_cast<pongCreature*>(player->m_pOpponent), 7);
    ReadGuestPtr<int32_t>(g_pCameraMgr, 0x30)[0x81 + player->m_inputSlotIdx] = player->m_playMode;
    pongPlayer_ShowAccessories(player, 0);
    player->UpdateCreatureSlotAnims(1);
    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    tracker->m_gridA.Clear();
    tracker->m_gridB.Clear();

    player->m_unk19C4 = 0;
    player->m_unk19C5 = 0;
    if (const pongPartList* strings = static_cast<const pongPartList*>(player->m_pClothes)) {
        for (int32_t i = 0; i < strings->m_partCount; ++i) {
            StringPart* const string = ListEntry<StringPart>(strings->m_pParts, i);
            string->m_unk08 = 1;
            for (int32_t j = 0; j < string->m_pointCount; ++j) {
                StringPoint* const point = ListEntry<StringPoint>(string->m_pPoints, j);
                point->m_unk10 = {};
                point->m_unk20 = {};
                point->m_unk30 = 1;
                point->m_unk34 = 0.0f;
            }
        }
    }
    if (const pongPartList* hair = static_cast<const pongPartList*>(player->m_pHair)) {
        for (int32_t i = 0; i < hair->m_partCount; ++i)
            game_F188(ListEntry<void>(hair->m_pParts, i));
    }
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        pongPlayer_4510_wrh(Accessory(player, i));
    if (player->m_unk181C)
        game_2AE8(player->m_unk181C);
    for (void* object : player->m_pCreatureSlots) {
        if (object)
            CallVirtual(object, 2);
    }

    pongPlayer* const creature = player->m_pOpponent;
    player->m_unk1844        = 1.0f;
    player->m_unk18AC        = 0;
    player->m_unk1848        = 1.0f;
    player->m_unk18B9        = 0;
    player->m_swingStrengthX = 0.0f;
    player->m_unk18BA        = 0;
    player->m_swingStrengthY = 0.0f;
    player->m_unk18B8        = 0;
    if (creature->m_bSwingActive) {
        nop_8240E6D0("Player %d is dequeueing a swing", creature->m_swingInputSlot);
        creature->m_bSwingActive = 0;
    }
    player->m_unk18CB = 1;
    pongPlayer_0A10_g(player->m_pActionState);
    player->m_unk17E8 = 0.0f;
    player->m_unk17EC = 0;
    player->m_unk18D0 = 0.0f;
    player->m_unk18D4 = 0.0f;
    player->m_unk18C9 = 0;
    player->m_unk18D8 = 0.0f;
    player->m_unk18C8 = 0;
    player->m_unk18DC = 0.0f;
    player->m_unk18CA = 0;
    player->m_unk18E0 = 0.0f;
    player->m_unk1DF  = 0;
    player->m_unk18E8 = 0.0f;
    player->m_unk1E0  = 0;
    player->m_unk18F8 = g_kFloatMinusOne;
    player->m_unk18E4 = 0;
    player->m_unk1900 = 0.0f;
    player->m_unk18EC = 0;
    player->m_unk1984 = 0.0f;
    player->m_unk1970 = 0.0f;
    player->m_unk196D = 0;
    player->m_unk1974 = 0.0f;
    player->m_unk19E2 = 0;
    player->m_unk1908 = 0.0f;
    player->m_unk19ED = 0;
    player->m_unk190C = 0.0f;
    player->m_unk19C0 = 0;
    player->m_unk1910 = 0.0f;
    player->m_unk19C1 = 0;
    player->m_unk1914 = 0.0f;
    player->m_unk19C2 = 0;
    player->m_unk19C3 = 0;
    player->m_unk18FC = 0;
    if (!FieldAt<uint8_t>(g_pShell, 0x240))
        pongPlayer_3628_g(player, MatchSlots()->m_side[player->m_inputSlotIdx]);
    FieldAt<uint8_t>(player->m_unk1840, 0x18) = 1;
    player->m_deferredCall.Flush();

    const uint8_t side = MatchSlots()->m_side[player->m_inputSlotIdx];
    player->m_unk1DE = 0;
    pongSwingTracker* const grids = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    grids->m_gridA.Initialize(side, 1);
    grids->m_gridB.Initialize(side, 0);
    player->m_unk1970 = 0.0f;
    player->m_unk1974 = 0.0f;
    player->m_unk1988 = 0;
    player->m_unk19A4 = 0.0f;
    player->m_unk19C8 = 0.0f;
    player->m_unk1989 = 0;
    player->m_unk19D4 = 0;
    player->m_unk19CC = 0.0f;
    player->m_unk19D5 = 0;
    player->m_unk1984 = 0.0f;
    player->m_unk19E0 = 0;
    player->m_unk19D0 = 10.0f;  // @ 0x825C8A50
    player->m_unk19E1 = 0;
    player->m_unk19AC = 0.0f;
    player->m_unk19EC = 0;
    for (uint32_t offset = 0x40; offset < 0x1C0; offset += 0x40)
        SetIdentity(&FieldAt<float[4]>(player, offset));
    player->m_unk1918.Reset();
    player->m_unk19A8 = 0.0f;
    player->m_unk19D6 = 0;
    player->m_unk19FC = 0.0f;
    player->m_unk19D7 = 0;
    player->m_unk19D8 = 0;
    player->m_unk19F8 = -1;
    FieldAt<uint8_t>(player->m_pOpponent->m_pPhysicsBound, 0x40) |= 1;
    player->m_unk1E1 = 1;
    player->m_unk1E2 = 1;
}

/** pongPlayer_PostUpdate @ 0x8218CE00 | size: 0x104. Drives the hair and stores the pose for a replay. */
void pongPlayer_PostUpdate(pongPlayer* player, bool isReplay, bool updateHair) {
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::PostUpdate() - player is not active");
        return;
    }
    const pongPlayer* const creature = player->m_pOpponent;
    if (updateHair && player->m_pHair && g_optionNoPonytail[1] == nullptr) {
        LocomotionStateAnim_FDC0_g(player->m_pHair, &creature->m_pPlayerState->m_unk020,
                                   ReadGuestPtr<void>(creature, 0xAC));
    }
    if (isReplay)
        return;
    void* const replayMgr = GuestPtr<void>(g_pReplayMgr);
    const int32_t slot = creature->m_swingInputSlot;
    if (game_CFE0(replayMgr, slot)) {
        game_D460(replayMgr, slot, static_cast<const uint8_t*>(creature->m_pPhysicsBody) + 0x40,
                  &creature->m_pPlayerState->m_unk020,
                  static_cast<const float*>(g_charViewData_ptr)[slot * 4 + 3]);
    }
}
