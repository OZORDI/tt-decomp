/**
 * pong_audio_data.hpp — the parts of the game data that the audio code reads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Views of objects that belong to other parts of the game. Only the fields that the audio code uses are named.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../camera/pong_camera.hpp"
#include "../data/gd_char_data.hpp"
#include "../data/gd_cr_data.hpp"
#include "../data/gd_game_data.hpp"
#include "../data/gd_level_data.hpp"
#include "../match/match_score.hpp"
#include "../network/pong_net.hpp"
#include "../network/pong_net_round_robin.hpp"
#include "../player/plyr_intensity_mgr.hpp"
#include "../random_order.hpp"
#include "rage/audio/aud_control.hpp"
#include "game/data/player_slots.hpp"

/** Where the sounds of a player come from. */
struct pongAudioPlayerView {
    struct PaddleView {
        uint8_t         m_unk00[0x50];
        rage::audVector m_position;  // +0x50
    };

    uint8_t         m_unk00[0x30];
    PaddleView*          m_pPaddle;  // +0x30
    uint8_t         m_unk34[0x3C];
    rage::audVector m_mouth;       // +0x70  the source of speech
    uint8_t         m_unk80[0x30];
    rage::audVector m_upperBodyPosition;  // +0xB0
    uint8_t         m_unkC0[0x30];
    rage::audVector m_leftAnklePosition;  // +0xF0  of the matrix of the left ankle, see pongPlayer_UpdateAttachments
    uint8_t         m_unk100[0x30];
    rage::audVector m_rightAnklePosition;  // +0x130  of the matrix of the right ankle
};

/** Object at g_pOptionsData. */
struct pongAudioOptionsView {
    uint8_t m_unk00[0x1C];
    int32_t m_masteringOption;     // +0x1C
    int32_t m_aVolumes[5];         // +0x20  0 to 10, see pongVolumeOption
    uint8_t m_unk34[0x1C];
    struct Pad {
        uint8_t m_unk00;
        bool    m_bAutoFocus;      // +0x51  turns HUD:METER_FULL off, but not during some matches
        uint8_t m_unk02[0x0A];
    }       m_pads[4];             // +0x50
};

extern void* g_pMatchData;         // @ 0x825EAB2C  a MatchScore
extern void* g_pOptionsData;       // @ 0x8271A364
extern void* g_pAudioManager;      // @ 0x82606410  a pongAudioManager
extern void* g_pIntensityMgr;      // @ 0x8271A308
extern void* g_pActiveCamera;      // @ 0x8271A32C  the ActiveCamera
extern void* g_pPlayerMgr;         // @ 0x82606430

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00

inline const gdGameData* GetAudioMatch() {
    return g_pGameData;
}
/** Where a player stands. */
inline const rage::audVector& GetCreaturePosition(int player) {
    return *reinterpret_cast<const rage::audVector*>(GetAudioMatch()->GetPlayerMatrix(player) + 12);
}

inline const MatchScore* GetAudioScore() {
    return static_cast<const MatchScore*>(g_pMatchData);
}

inline const plyrIntensityMgr* GetIntensityMgr() {
    return static_cast<const plyrIntensityMgr*>(g_pIntensityMgr);
}

/** The level of the current match. */
inline const gdLevelData* GetAudioLevel() {
    return g_pLevelDataManager->GetLevel(GetAudioMatch()->m_level);
}

/** The character of a player. */
inline const gdCharData* GetAudioCharacter(int32_t player) {
    return static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, player));
}

/** How much the crowd of a level likes the character of a player, 0 without an opinion. */
inline int32_t GetRegionalBias(const gdLevelData& level, int32_t player) {
    return level.GetRegionalBias(GetAudioCharacter(player)->m_pCreature->m_modelNames[0][0]);
}

inline const pongAudioPlayerView* GetAudioPlayer(int32_t player) {
    return reinterpret_cast<const pongAudioPlayerView*>(plrPlayerMgr::GetPlayer(player));
}

/** The player that the camera is behind, if the camera has sides. */
inline int32_t GetPlayerAtCamera() {
    return GetAudioMatch()->m_bFarSide[0] ^ static_cast<int32_t>(static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ);
}

/** Whether the camera is behind the other player. Sounds of this player are quieter then. */
inline bool IsFarFromCamera(int32_t player) {
    return static_cast<const ActiveCamera*>(g_pActiveCamera)->m_cameraHasSides && GetPlayerAtCamera() != player;
}

/** 0 <= result < 1. Expanded inline in the original. */
inline float NextRandomFraction() {
    constexpr float kRandomScale = 1.1920929e-07f;  // 2^-23
    return static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
}

/** NaN and negative values become 0, and larger values become 1. */
inline float LimitToUnit(float value) {
    const float raised = value >= 0.0f ? value : 0.0f;
    return raised >= 1.0f ? 1.0f : raised;
}

/** The state of the tournament on the network. */
inline netRoundRobinData* GetAudioRoundRobin() {
    const pongnet::PongNetGameModeManager& modes = *pongnet::PongNet::Get()->m_pGameModes;
    return dynamic_cast<const pongnet::PongNetRoundRobinCoordinator*>(modes.m_pModes[pongnet::kRoundRobin])
        ->GetTournament();
}
