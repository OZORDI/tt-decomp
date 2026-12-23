/**
 * pong_player_messages.cpp — How a player reacts to the messages of the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_hit_timing.hpp"
#include "pong_player_internal.hpp"

#include "game/creature/pong_mover.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_context.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern int32_t g_currentInputSlot;            // @ 0x82606578  slot of the player who hit the ball last
extern uint8_t g_useDebugRestMatrix;          // @ 0x82606327
extern uint8_t g_unk825C5F20;                 // @ 0x825C5F20
extern void*   g_pCameraMgr;                  // @ 0x8260641C
extern void*   g_charViewData_ptr;            // @ 0x8271A2F0
extern float   g_gameTime;                    // @ 0x825CAECC  seconds
extern const char* g_optionNoPlayerDraw[];    // @ 0x825C9F28
const char* g_optionServeMeter[4] = {"servemeter"};  // @ 0x825CAF54

extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);  // @ 0x8225E408
extern "C" void pongPlayer_62C0_g(pongPlayer* self, uint8_t enable);         // @ 0x821962C0
extern bool  pcrFaceAnimBlender_StartPostPoint(void* playerState);           // @ 0x820CC490
extern void  pongPlayer_EnterServeMode(pongPlayer* player);                  // @ 0x82192668
extern void  game_CDB8(void* remotePlayer, int isActive);                    // @ 0x8239CDB8
extern void  game_D3B8(void* remotePlayer);                                  // @ 0x8239D3B8
extern void  pongCreature_7CE8_g(pongCreature* creature, const char* caller, const float* matrix, bool resetSimulated,
                                 bool immediate, bool skipInstance);         // @ 0x820C7CE8
extern void  pongCreature_ReplayStarting_5780(void* creature, int isReady);  // @ 0x820C5780
extern void  pongCreature_StartEmote(void* creature, int isWinner);          // @ 0x820C7530
extern float pongLerpQueue_DCE8_g(void* replay);                             // @ 0x821CDCE8
extern void  ref_fi_2770(uint32_t object, uint32_t clipName);                // @ 0x820C2770
extern void* game_BAA0(void* clipStack);                                     // @ 0x820DBAA0  AnimClip with the most weight

namespace {

constexpr float kPriceOf824       = 180.0f;  // @ 0x825C8130
constexpr float kPriceOfLostPoint = 170.0f;  // @ 0x825C8134

/** Whether the player belongs to another machine. */
bool IsRemote(const pongPlayer* player) {
    return FieldAt<int32_t>(player->m_pMessageHandler, 0x60) == 1;
}

bool IsServe(int32_t slot) {
    return (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) != 0;
}

bool IsAbout(const pongMessage* message, const pongPlayer* player) {
    return SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1) == player->m_inputSlotIdx;
}

int32_t IntArgument(const pongMessage* message) {
    int32_t value = 0;
    Message_ReadArguments(message, "i", &value);
    return value;
}

/** Shows or hides the body and its shadow. */
void SetVisible(pongPlayer* player, bool isVisible) {
    void* const creature = player->m_pOpponent;
    FieldAt<uint8_t>(creature, 0xD4) = isVisible;
    if (g_optionNoPlayerDraw[1])
        FieldAt<uint8_t>(creature, 0xD4) = 0;
    FieldAt<uint8_t>(player->m_pLocoState2, 0x120) = isVisible;
}

/** Puts the body to where its physics instance is. */
void PlaceAtInstance(pongPlayer* player) {
    pongCreature* const creature = reinterpret_cast<pongCreature*>(player->m_pOpponent);
    pongCreature_7CE8_g(creature, "pongPlayer::Process", &FieldAt<float>(player->m_pOpponent->m_pPhysicsBody, 0x10), true,
                        true, false);
}

// ── Start of a match, a game or a point ─────────────────────────────────────

/** `server` is the slot of the player who serves. */
void HandleNewPoint(pongPlayer* player, int32_t server) {
    pongPlayer_Reset(player, false);
    if (player->m_inputSlotIdx == server)
        pongPlayer_EnterServeMode(player);
    else
        player->InitMovementAndContact();
    if (IsRemote(player)) {
        FieldAt<uint8_t>(player->m_pMessageHandler, 0x16B) = 1;
        game_D3B8(player->m_pMessageHandler);
    }
    PlaceAtInstance(player);
}

/** The meter and the intensities start again. */
void HandleMeterReset(pongPlayer* player) {
    const uint8_t wasTracking = player->m_bNetDirtyEnabled;
    player->m_bNetDirtyEnabled = 0;
    SwingLogic(player)->Reset();
    player->m_bNetDirtyEnabled = wasTracking;

    player->m_unk1954 = 0.0f;
    player->m_unk1964 = 0.0f;
    player->m_unk195C = 0;
    player->m_unk195D = 0;
    player->m_unk1958 = 0.33f;  // @ 0x825C76F4
    player->m_unk1960 = 0.33f;
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), player->m_inputSlotIdx);
    g_useDebugRestMatrix = 0;
}

void HandleMatchStart(pongPlayer* player) {
    pongPlayer_Reset(player, false);
    if (IsRemote(player))
        FieldAt<uint8_t>(player->m_pMessageHandler, 0x16B) = 0;

    pongMatchSlots* const slots = MatchSlots();
    if (!static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) && slots->m_unk014 <= 0
        && FieldAt<int32_t>(slots, 0x08) == 1 && g_unk825C5F20) {
        if (slots->m_controlMode[player->m_inputSlotIdx] == 1)
            slots->m_unk159 = 1;
    } else {
        slots->m_unk159 = 0;
    }
}

void HandleTimingReset(pongPlayer* player) {
    pongPlayer_Reset(player, false);
    if (!static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)))
        return;
    pongHitTiming* const timing = HitTiming(player);
    if (IsRemote(player)) {
        timing->ResetReceived();
    } else if (timing->m_estimates.m_average.GetCount() != 0) {
        timing->m_estimates.Reset();
        timing->m_correctedEstimates.Reset();
    }
}

/** Only the first player is shown at first. */
void HandleEntrance(pongPlayer* player) {
    player->m_unk196C = 0;
    if (player->m_inputSlotIdx == 0) {
        pongPlayer_Reset(player, false);
        player->InitMovementAndContact();
        SetVisible(player, true);
        PlaceAtInstance(player);
        if (!MatchSlots()->m_side[player->m_inputSlotIdx])
            player->ResetServePosition();
    } else {
        SetVisible(player, false);
        if (MatchSlots()->m_side[player->m_inputSlotIdx])
            player->ResetServePosition();
    }
    player->m_unk1DE = 1;
}

/** The replay goes to the time of its last entry. */
void HandleReplayStart(pongPlayer* player) {
    void* const replay = GuestPtr<void>(g_pReplayMgr);
    if (FieldAt<int32_t>(replay, 0x68CF0) != 1)
        return;
    const void* const list = ReadGuestPtr<void>(replay, 0x68D10);
    const uint32_t entryCount = !FieldAt<uint8_t>(replay, 0x68CFE) && list ? FieldAt<uint16_t>(list, 0x04) : 0;
    if (FieldAt<int32_t>(replay, 0xE8E8) >= 2) {
        const float last = FieldAt<float>(ReadGuestPtr<uint8_t>(list, 0x00) + (entryCount << 4) - 0x10, 0x00);
        const float first = pongLerpQueue_DCE8_g(replay);
        const float time = last - first >= 0.0f ? last : first;
        FieldAt<float>(replay, 0x68CE4) = time;
        FieldAt<float>(replay, 0x68CE8) = time;
    }
    pongCreature_ReplayStarting_5780(player->m_pOpponent, 1);
}

// ── A rally ─────────────────────────────────────────────────────────────────

void HandleOwnHit(pongPlayer* player) {
    pongPlayer_HitBall(player);
    pongPlayer_SetPlayMode(player, 5);
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->StopVibration();
    player->m_unk196C = 0;
    player->m_unk19D8 = 0;
    player->m_unk19D7 = 0;
    nop_8240E6D0("Unlocked swing Input for player %d because he hit the ball", player->m_inputSlotIdx);
    player->m_unk19E0 = 1;

    const int32_t slot = g_currentInputSlot;
    if (!IsServe(slot))
        return;
    if (ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14)->FindFirstUnk09(0) >= 0)
        ShotEntry(slot)->m_unk160 = 1;
    player->m_unk1988 = 0;
}

float Above(float value) { return value > 0.0f ? value : 0.0f; }
float Below(float value) { return value < 0.0f ? -value : 0.0f; }

/** The ball comes: the computer looks at its spin, and the next swing may be made. */
void HandleOpponentHit(pongPlayer* player) {
    if (IsComputerControlled(player)) {
        aiPlayer* const ai = static_cast<aiPlayer*>(player->m_pActionState);
        if (!IsServe(player->m_inputSlotIdx))
            ai->m_unk4E0 = 1;
        const int32_t index = FieldAt<int32_t>(g_pPlayerMgr, player->m_inputSlotIdx == 0 ? 0x88 : 0x84);
        const pongPlayer* const opponent = ReadGuestPtr<pongPlayer>(g_pPlayerMgr, 0x74 + 4 * index);
        const vec3& spin = ShotEntry(opponent->m_inputSlotIdx)->m_spinAxis;
        const float right = Above(spin.x), left = Below(spin.x);
        const float up = Above(spin.y), down = Below(spin.y);
        ai->m_incomingSpin[0] = std::fabs(left) > std::fabs(right) ? left * -1.0f : right;
        ai->m_incomingSpin[1] = std::fabs(up) > std::fabs(down) ? up : down * -1.0f;
        ai->m_incomingSpin[2] = 0.0f;
    }
    pongPlayer_SetPlayMode(player, 1);
    if (MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 1)
        pongPlayer_62C0_g(player, 0);
    player->m_unk196C = 0;
}

/** Bright trails behind the racket for the strong swings. */
void HandleSwingStart(pongPlayer* player) {
    const int32_t type = ShotEntry(player->m_inputSlotIdx)->m_swingType;
    player->m_unk18AC = static_cast<uint32_t>(type);
    float unkB468 = 1.0f;
    float unkB46C = 1.0f;
    if (type == 8) {
        unkB468 = 0.8f;
        unkB46C = 0.4f;  // @ 0x825C9A40
    } else if (type != 9 && type != 10) {
        return;
    }
    for (void* trail : player->m_pCreatureSlots) {
        if (!trail)
            continue;
        CallVirtual<void>(trail, 2);
        FieldAt<float>(trail, 0xB468) = unkB468;
        FieldAt<float>(trail, 0xB46C) = unkB46C;
    }
}

/** The clip of the serve started: tells when it meets the ball. */
void HandleServeClip(pongPlayer* player) {
    const pongPlayerState* const blender = player->m_pOpponent->m_pPlayerState;
    const pongRecoveryState* const serve = blender->m_pRecoveryState;
    const void* const action = serve->m_pFollowAction;
    const float contactTime = static_cast<float>(static_cast<double>(FieldAt<int32_t>(action, 0x1C))) * 0.033333335f;
    ShotEntry(player->m_inputSlotIdx)->m_hitElapsedTime = serve->m_startTime + contactTime;

    if (blender->m_unk084) {
        const uint32_t* const stacks = ReadGuestPtr<uint32_t>(action, 0x2C);
        const void* const clip = game_BAA0(GuestPtr<void>(stacks[FieldAt<int32_t>(serve, 0x28)]));
        ref_fi_2770(blender->m_unk084, FieldAt<uint32_t>(clip, 0x20));
    }
}

void HandleSwingAnimDone(pongPlayer* player) {
    ShotEntry(player->m_inputSlotIdx)->m_unk0D0 = 0;
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->StopVibration();
    player->UpdateCreatureSlotAnims(1);
    if (!player->m_unk19E0) {
        player->m_unk19D8 = 0;
        player->m_unk19D7 = 0;
        nop_8240E6D0("Unlocked swing Input for player %d because of message kSwingAnimDone", player->m_inputSlotIdx);
    }
    player->m_unk19E0 = 0;
}

// ── End of a point ──────────────────────────────────────────────────────────

/** `isLost`: this player lost the point. */
void HandlePointEnd(pongPlayer* player, bool isMessage823, bool isLost) {
    if (isMessage823)
        g_useDebugRestMatrix = 1;
    if (IsComputerControlled(player)) {
        aiPlayer* const ai = static_cast<aiPlayer*>(player->m_pActionState);
        ai->m_unk750 = isMessage823 ? ai->m_unk750 + 1 : 0;
    }

    pcrFaceAnimBlender_StartPostPoint(player->m_pOpponent->m_pPlayerState);
    player->m_pOpponent->m_bSwingCommit2 = 1;
    player->UpdateCreatureSlotAnims(1);
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->StopVibration();
    pongPlayer_SetPlayMode(player, 0);
    pongPlayer_ShowAccessories(player, 0);

    plrSwingLogic* const logic = SwingLogic(player);
    if (isLost) {
        if (IsComputerControlled(player) && static_cast<const MatchScore*>(g_pMatchData)->m_unk18 > 1) {
            aiShotMemory& memory = static_cast<aiPlayer*>(player->m_pActionState)->m_memory;
            const aiShotMemory::Entry* const entry = memory.AddPosition(player->m_inputSlotIdx);
            if (!entry->m_unk4D) {
                if (entry->m_kind == aiShotMemory::KIND_POSITION)
                    memory.LearnFromPosition(entry);
                else if (entry->m_kind == aiShotMemory::KIND_SHOT)
                    memory.LearnFromShot(entry);
            }
        }
        const pongSyncByte* const columns = MatchSlots()->TrackedColumns(player->m_inputSlotIdx);
        if (columns[0].m_value || columns[1].m_value || columns[2].m_value) {
            logic->LowerValueA(kPriceOfLostPoint);
            logic->RequestCommit(true);
        }
        player->m_unk1960 = player->m_unk1964;
    }
    logic->RequestCommit(true);
    if (player->m_unk1D4 == 0)
        logic->StepCommit();
    player->m_unk196C = 1;
}

// ── Others ──────────────────────────────────────────────────────────────────

/** Puts the player somewhere on the floor, turned as at the start of a point. */
void HandlePlace(pongPlayer* player, const pongMessage* message) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Message_ReadArguments(message, "fff", &x, &y, &z);
    alignas(16) float matrix[16];
    const float* const start = static_cast<const float*>(MatchSlots()->m_pTransform[player->m_inputSlotIdx]);
    for (int i = 0; i < 16; ++i)
        matrix[i] = start[i];
    matrix[12] = x;
    matrix[14] = z;
    pongCreature_7CE8_g(reinterpret_cast<pongCreature*>(player->m_pOpponent), "pongPlayer::Process", matrix, true, true,
                        false);
}

void HandleServeMeterSide(pongPlayer* player, const pongMessage* message) {
    const int32_t slot = player->m_inputSlotIdx;
    ShotEntry(slot)->m_isServeMeterLeft = IntArgument(message) == 1;
    player->m_unk18FC = 1;
    if ((MatchSlots()->m_controlMode[slot] == 1 || g_optionServeMeter[1]) && IsAbout(message, player)
        && !IsRemote(player))
        PostGameMessage(0x862, 0x40, 0, nullptr);
}

/** The player of another machine has left: a person here takes over. */
void HandlePlayerLeft(pongPlayer* player, const pongMessage* message) {
    if (IsAbout(message, player)) {
        MatchSlots()->m_controlMode[player->m_inputSlotIdx] = 1;
        player->m_unk1D4 = 0;
        game_CDB8(player->m_pMessageHandler, 0);
    }
    SetVisible(player, false);
}

}  // namespace

/**
 * pongPlayer_Process @ 0x82196348 | size: 0x1E84
 *
 * OnMessage of the message sink at +4 of a player. The names of the messages
 * are not known, except for kSwingAnimDone (0x100B); the comments tell what a
 * message is where another function shows it.
 */
void pongPlayer_Process(void* sink, const pongMessage* message) {
    pongPlayer* const player = reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(sink) - 4);
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Process() - player is not active");
        return;
    }
    const int32_t slot = player->m_inputSlotIdx;
    void* const creature = player->m_pOpponent;
    const bool isHere = player->m_unk1D4 == 0;

    switch (message->m_id) {
    // Points and games.
    case 0x81E: HandleNewPoint(player, 0); break;
    case 0x81F: HandleNewPoint(player, 1); break;
    case 0x841: HandleMeterReset(player); break;
    case 0x840:
    case 0x80C:
        SwingLogic(player)->Reset();
        player->m_unk19F2 = 0;
        break;
    case 0x83F: HandleMatchStart(player); break;
    case 0x844: HandleTimingReset(player); break;
    case 0x845: player->m_unk18F8 = g_gameTime; break;
    case 0x837:
        pongPlayer_Reset(player, false);
        SetVisible(player, false);
        FieldAt<uint8_t>(player, 0x18) = 1;
        break;
    case 0x839:
    case 0x818:
        pongPlayer_Reset(player, false);
        break;
    case 0x83B: HandleEntrance(player); break;
    case 0x83C: player->m_unk1DE = 0; break;
    case 0x83D:
        if (slot == 0)
            pongPlayer_SetPlayMode(player, 1);
        break;
    case 0x83E:
        if (slot == 0)
            player->InitMovementAndContact();
        break;
    case 0x83A:
        pongPlayer_Reset(player, false);
        game_CDB8(player->m_pMessageHandler, 1);
        break;

    // Replays.
    case 0x849: pongCreature_ReplayStarting_5780(creature, 0); break;
    case 0x84A: HandleReplayStart(player); break;
    case 0x84B: {
        float* const values = &FieldAt<float>(g_charViewData_ptr, 0x0C + 16 * slot);
        values[0] = values[1];
        break;
    }

    // Rallies. 3 and 4: player 0 or 1 hits the ball.
    case 3:
    case 4:
        if (slot == message->m_id - 3)
            HandleOwnHit(player);
        else if (slot == 4 - message->m_id)
            HandleOpponentHit(player);
        break;
    case 0x81C:
    case 0x81D:
        player->UpdateServeSpeed();
        break;
    case 0x824:
        if (IntArgument(message) == 1 && g_currentInputSlot == slot) {
            SwingLogic(player)->LowerValueA(kPriceOf824);
            SwingLogic(player)->RequestCommit(true);
        }
        if (isHere)
            SwingLogic(player)->StepCommit();
        break;
    case 0x823: HandlePointEnd(player, true, false); break;
    case 0x82D: HandlePointEnd(player, false, slot == 1); break;
    case 0x82E: HandlePointEnd(player, false, slot == 0); break;
    case 1:
    case 2:
        if (g_currentInputSlot == 2 - message->m_id && slot == g_currentInputSlot && isHere)
            SwingLogic(player)->StepCommit();
        break;

    // Swings and serves.
    case 0x1008:
        if (IsAbout(message, player))
            HandleSwingStart(player);
        break;
    case 0x1009:
    case 0x100C:
        if (IsAbout(message, player) && !IsRemote(player) && !player->m_unk196C) {
            pongPlayer_FinalizeSwing(player);
            if (message->m_id == 0x100C)
                pongPlayer_ShowAccessories(player, 0);
        }
        break;
    case 0x1004:
        if (IsAbout(message, player))
            HandleServeClip(player);
        break;
    case 0x820: {
        const uint8_t isServer = IsAbout(message, player);
        player->m_unk18CA = isServer;
        FieldAt<uint8_t>(ReadGuestPtr<void>(g_pCameraMgr, 0x30), 0x200 + slot) = isServer;
        break;
    }
    case 0x821:  // the ball of a serve was hit
        player->m_unk18CA = 0;
        MatchSlots()->m_bColumnNotified[slot] = 0;
        break;
    case 0x100B:
        if (IsAbout(message, player))
            HandleSwingAnimDone(player);
        break;
    case 0x1014:
        static_cast<pongMover*>(player->m_pOpponent->m_pPhysicsBound)->m_flags |= 1;
        break;
    case 0x100A:
        if (IsAbout(message, player))
            player->UpdateCreatureSlotAnims(0);
        break;
    case 0x3844:  // see pongPlayer_StartSwing
        ShotEntry(slot)->m_unk0D0 = IsAbout(message, player) ? 1 : 0;
        break;
    case 0x101B: HandleServeMeterSide(player, message); break;
    case 0x101F:
        if (player->m_playMode == 3 && !player->m_unk196D) {
            player->m_unk196D = 1;
            if (isHere || !static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)))
                ShotEntry(slot)->m_flags |= 0x2000;
        }
        break;

    // Emotions between the points: play mode 7.
    case 0x2801: pongPlayer_SetPlayMode(player, 7); break;
    case 0x2805:
        if (player->m_playMode == 7 && IsAbout(message, player))
            pongCreature_StartEmote(creature, IntArgument(message) != 0);
        break;
    case 0x2806:
        if (player->m_playMode == 7 && IsAbout(message, player))
            SetVisible(player, IntArgument(message) != 0);
        break;
    case 0x1017:
        if (IsAbout(message, player))
            HandlePlace(player, message);
        break;
    case 0x101D:
    case 0x101E:
        if (IsAbout(message, player) && player->m_unk1840)
            FieldAt<uint8_t>(player->m_unk1840, 0x18) = message->m_id == 0x101D;
        break;

    // Network.
    case 0x382F: HandlePlayerLeft(player, message); break;
    case 0x5003:
        SwingLogic(player)->Reset();
        player->m_unk1954 = 0.0f;
        player->m_unk1958 = 0.0f;
        player->m_unk195C = 0;
        player->m_unk195D = 0;
        player->m_unk1960 = 0.0f;
        player->m_unk1964 = 0.0f;
        break;
    case 0x84E:
        if (IsRemote(player))
            FieldAt<uint8_t>(player->m_pMessageHandler, 0x16B) = 0;
        break;
    case 0x383E:
    case 0x383F:
        if (isHere && static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)))
            player->m_unk19F2 = message->m_id == 0x383E;
        break;

    default:
        break;
    }
}
