/**
 * pong_creature_play_mode.cpp - what a creature does when the play mode changes,
 * and how fast its mover may go
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim/pcr_anim_events.hpp"
#include "game/data/player_slots.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/player/pong_blender.hpp"
#include "game/player/pong_player_internal.hpp"
#include "pong_creature.hpp"
#include "pong_mover.hpp"

#include <cmath>

using namespace pongGuest;

extern void* g_pCharDataMgr;                     // @ 0x8271A2E4
extern uint8_t g_useDebugRestMatrix;             // @ 0x82606327
extern float g_debugRestMatrix[16];              // @ 0x82606910
extern const char* g_optionNoPlayerDraw[];       // @ 0x825C9F28

extern bool pongPlayer_IsServing(const pongPlayer* player);  // @ 0x8218C690

namespace {

enum PlayMode {
    PLAY_MODE_RALLY    = 1,
    PLAY_MODE_SERVE    = 2,
    PLAY_MODE_RESTING  = 3,
    PLAY_MODE_WAITING  = 4,
    PLAY_MODE_EMOTE    = 7,
};

/** The limits shared by all characters. */
const void* MoverSettings() {
    return ReadGuestPtr<void>(g_pCharDataMgr, 0x14);
}

/** The attributes of the character of a player. */
const void* CharacterStats(uint32_t playerIndex) {
    return ReadGuestPtr<void>(plrPlayerMgr_GetCharData(g_pGameData, playerIndex), 0x28);
}

/** The character's attributes do not count for this player. */
bool IgnoresStats(uint32_t playerIndex) {
    return FieldAt<uint8_t>(g_pGameData, 0xC4 + playerIndex * 0x24) != 0;
}

float Clamp(float value, float lower, float upper) {
    const float raised = value - lower >= 0.0f ? value : lower;
    return raised - upper >= 0.0f ? upper : raised;
}

float SignOf(float value) {
    if (value > 0.0f)
        return 1.0f;
    return value < 0.0f ? -1.0f : 0.0f;
}

}  // namespace

/** pongMover_GetMaxSpeed @ 0x820CB4D0 | size: 0xC8 (was pg_B4D0_g) */
float pongMover_GetMaxSpeed(const pongMover* mover) {
    if (mover->m_flags & 4)
        return FieldAt<float>(MoverSettings(), 0x64);
    if (IgnoresStats(mover->m_playerIndex))
        return FieldAt<float>(MoverSettings(), 0x58);
    const void* stats = CharacterStats(mover->m_playerIndex);
    return FieldAt<float>(stats, 0x64) * FieldAt<float>(MoverSettings(), 0x58);
}

/**
 * pongMover_GetMaxAcceleration @ 0x820CB368 | size: 0x164 (was game_B368)
 *
 * While m_unk84 is set the original blends by m_unk78, but both ends are the
 * same setting.
 */
float pongMover_GetMaxAcceleration(const pongMover* mover) {
    const uint32_t player = mover->m_playerIndex;
    const uint32_t setting = mover->m_unk84 ? 0x5C : 0x60;
    if (IgnoresStats(player))
        return FieldAt<float>(MoverSettings(), setting);
    const float limit = FieldAt<float>(MoverSettings(), setting);
    return FieldAt<float>(CharacterStats(player), 0x6C) * limit;
}

/**
 * pongMover_GetSpeedChangeDistance @ 0x820CAF18 | size: 0x170 (was game_AF18)
 *
 * The way along each axis on which the speed goes from one value to another:
 * the difference of the squares over twice the acceleration. `out` is the
 * hidden result pointer.
 */
vec3* pongMover_GetSpeedChangeDistance(vec3* out, const pongMover* mover, const vec3* fromVelocity,
                                       const vec3* toVelocity) {
    const float signX = SignOf(fromVelocity->x + toVelocity->x);
    const float signZ = SignOf(fromVelocity->z + toVelocity->z);
    vec3 change;
    change.x = std::fabs(toVelocity->x * toVelocity->x - fromVelocity->x * fromVelocity->x) * signX;
    change.y = std::fabs(toVelocity->y * toVelocity->y - fromVelocity->y * fromVelocity->y) * 0.0f;
    change.z = std::fabs(toVelocity->z * toVelocity->z - fromVelocity->z * fromVelocity->z) * signZ;
    *out = change;
    const float acceleration = pongMover_GetMaxAcceleration(mover);
    out->x = change.x / acceleration * 0.5f;
    out->y = change.y / acceleration * 0.5f;
    out->z = change.z / acceleration * 0.5f;
    return out;
}

/** pongCreature_SetPlayMode @ 0x820C6CF8 | size: 0x340 (was pg_6CF8). See pongPlayer_SetPlayMode. */
void pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode) {
    pongPlayerState* const blender = static_cast<pongPlayerState*>(creature->m_animBlock);
    int32_t& currentMode = FieldAt<int32_t>(creature, 0xC8);
    uint8_t& isEmoteStarted = FieldAt<uint8_t>(blender, 0x14);
    pongMover* const mover = creature->m_mover;

    if (currentMode == playMode) {
        if (!isEmoteStarted && playMode == PLAY_MODE_EMOTE) {
            isEmoteStarted = 1;
            CallVirtual<void>(blender->m_pCreatureState, 3);
        }
        return;
    }

    if (currentMode == PLAY_MODE_RESTING && playMode == PLAY_MODE_WAITING) {
        FieldAt<uint8_t>(blender, 0x13) = 0;
        CallVirtual<void>(blender->m_pSwingData, 3, 1, 0, 0);
        mover->m_flags &= ~4;
    } else if (currentMode == PLAY_MODE_EMOTE) {
        FieldAt<uint8_t>(creature, 0xD4) = g_optionNoPlayerDraw[1] == nullptr;
        isEmoteStarted = 0;
        CallVirtual<void>(blender->m_pCreatureState, 3);
        const PlayerManagerView* players = GetPlayerManager();
        mover->Reset(pongPlayer_IsServing(
            reinterpret_cast<const pongPlayer*>(players->m_pPlayers[players->m_slotPlayers[creature->m_playerIndex]])));
    }

    if (currentMode == PLAY_MODE_RALLY)
        creature->m_unkC4 = 0;
    if (currentMode != PLAY_MODE_RESTING && playMode == PLAY_MODE_SERVE) {
        pongBlender_PrepareServe(blender);
        mover->m_flags |= 4;
        const float maxSpeed = pongMover_GetMaxSpeed(mover);
        g_useDebugRestMatrix = 0;
        mover->m_inputX = Clamp(mover->m_inputX, -maxSpeed, maxSpeed);
        mover->m_inputZ = Clamp(mover->m_inputZ, -maxSpeed, maxSpeed);
    } else if (playMode == PLAY_MODE_EMOTE) {
        pongBlender_Reset(blender);
        isEmoteStarted = 1;
        CallVirtual<void>(blender->m_pCreatureState, 3);
    } else if (playMode == PLAY_MODE_RESTING) {
        const float* place = static_cast<const float*>(MatchSlots()->m_pTransform[mover->m_playerIndex]);
        for (int i = 0; i < 16; ++i)
            g_debugRestMatrix[i] = place[i];
        const int32_t player = creature->m_playerIndex;
        if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) != 0
            && MatchSlots()->m_controlMode[player] == 1) {
            PostGameMessage(0x3809, (player != 0 ? 2 : 1) | 0x40, 0, nullptr);
        }
    } else if (playMode == PLAY_MODE_RALLY) {
        creature->m_unkC4 = 1;
    }

    if (currentMode == PLAY_MODE_RESTING)
        PostGameMessagef(0x101C, SlotMask(static_cast<uint32_t>(creature->m_playerIndex)) | 0x80, "i",
                         playMode == PLAY_MODE_SERVE ? 1 : 0);
    if (playMode != PLAY_MODE_EMOTE && playMode != 0) {
        creature->m_unkE6 = 0;
        creature->m_unkE7 = 0;
    }
    reinterpret_cast<pongPlayer*>(creature)->SetSwingActiveState(false);
    currentMode = playMode;
}
