/**
 * pong_audio_data.hpp — the parts of the game data that the audio code reads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Views of objects that belong to other parts of the game. Only the fields that the audio code uses are named.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../data/gd_char_data.hpp"
#include "../data/gd_cr_data.hpp"
#include "../data/gd_game_data.hpp"
#include "../data/gd_level_data.hpp"
#include "../match/match_score.hpp"
#include "../player/plyr_intensity_mgr.hpp"
#include "../random_order.hpp"
#include "rage/audio/aud_control.hpp"

struct netRoundRobinData;

/** Object at g_pMatchConfig, the active camera. */
struct pongAudioCameraView {
    uint8_t m_unk00[5];
    uint8_t m_unk05;               // +0x05  0 or 1, see IsFarFromCamera
    bool    m_isBehindPlayer;      // +0x06  the listener is near this player
};

/** Where the sounds of a player come from. */
struct pongAudioPlayerView {
    struct Unk30 {
        uint8_t         m_unk00[0x50];
        rage::audVector m_unk50;   // +0x50
    };

    uint8_t         m_unk00[0x30];
    Unk30*          m_pUnk30;      // +0x30
    uint8_t         m_unk34[0x3C];
    rage::audVector m_mouth;       // +0x70  the source of speech
    uint8_t         m_unk80[0x30];
    rage::audVector m_unkB0;       // +0xB0
    uint8_t         m_unkC0[0x30];
    rage::audVector m_unkF0;       // +0xF0  position of the matrix at +0xC0
    uint8_t         m_unk100[0x30];
    rage::audVector m_unk130;      // +0x130  position of the matrix at +0x100
};

/** Object at g_pPlayerMgr. */
struct pongAudioPlayerListView {
    uint8_t              m_unk00[0x74];
    pongAudioPlayerView* m_apPlayers[4];     // +0x74
    int32_t              m_aPlayerIndex[2];  // +0x84  in the previous array
};

/** Object at g_pOptionsData. */
struct pongAudioOptionsView {
    uint8_t m_unk00[0x1C];
    int32_t m_unk1C;               // +0x1C
    int32_t m_aVolumes[5];         // +0x20  0 to 10, see pongVolumeOption
    uint8_t m_unk34[0x1C];
    struct Pad {
        uint8_t m_unk00;
        bool    m_unk01;           // +0x51  turns HUD:METER_FULL off, but not during some matches
        uint8_t m_unk02[0x0A];
    }       m_pads[4];             // +0x50
};

/** Object at g_pPongNet. */
struct pongAudioNetView {
    struct Session {
        uint8_t m_unk00[0x2C];
        void*   m_pCoordinator;    // +0x2C  a PongNetGameModeCoordinator
    };

    uint8_t  m_unk00[8];
    Session* m_pSession;           // +0x08
};

extern void* g_pPongNet;           // @ 0x8271A328
extern void* g_pMatchData;         // @ 0x825EAB2C  a MatchScore
extern void* g_pOptionsData;       // @ 0x8271A364
extern void* g_pAudioManager;      // @ 0x82606410  a pongAudioManager
extern void* g_pIntensityMgr;      // @ 0x8271A308
extern void* g_pMatchConfig;       // @ 0x8271A32C
extern void* g_pPlayerMgr;         // @ 0x82606430

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00

extern "C" uint8_t lbl_825E0AFC[];  // type descriptor of PongNetGameModeCoordinator
extern "C" uint8_t lbl_825E0B54[];  // type descriptor of PongNetRoundRobinCoordinator

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);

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
    const auto* const pPlayers = static_cast<const pongAudioPlayerListView*>(g_pPlayerMgr);
    return pPlayers->m_apPlayers[pPlayers->m_aPlayerIndex[player]];
}

/** Whether the camera is behind the other player. Sounds of this player are quieter then. */
inline bool IsFarFromCamera(int32_t player) {
    const auto* const pCamera = static_cast<const pongAudioCameraView*>(g_pMatchConfig);
    return pCamera->m_isBehindPlayer && (GetAudioMatch()->m_unk40[0] ^ pCamera->m_unk05) != player;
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
    struct CoordinatorView {
        uint8_t            m_unk00[0x54];
        netRoundRobinData* m_pTournament;  // +0x54
    };
    void* const pCoordinator = static_cast<const pongAudioNetView*>(g_pPongNet)->m_pSession->m_pCoordinator;
    return static_cast<const CoordinatorView*>(rage_DynamicCast(pCoordinator, 0, lbl_825E0AFC, lbl_825E0B54, 0))
        ->m_pTournament;
}
