/**
 * pong_audio_data.hpp — the parts of the game data that the audio code reads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Views of objects that belong to other parts of the game. Only the fields that the audio code uses are named.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../data/gd_level_data.hpp"
#include "../match/match_score.hpp"
#include "../player/plyr_intensity_mgr.hpp"
#include "../random_order.hpp"
#include "rage/audio/aud_control.hpp"

struct netRoundRobinData;

/** Object at g_pGameData: the settings of the match. */
struct pongAudioMatchView {
    uint8_t m_unk00[8];
    int32_t m_mode;               // +0x08  3: tournament, 5: tournament on the network
    bool    m_isTimed;            // +0x0C
    uint8_t m_unk0D[3];
    float   m_timeLimit;          // +0x10  seconds
    int32_t m_unk14;              // +0x14
    uint8_t m_unk18[0x10];
    int32_t m_level;              // +0x28
    uint8_t m_unk2C[0x0C];
    int32_t m_unk38[2];           // +0x38  one per player
    uint8_t m_unk40;              // +0x40  0 or 1, see IsFarFromCamera
    struct Creature {
        uint8_t         m_unk00[0x30];
        rage::audVector m_position;  // +0x30
    }*      m_apCreatures[2];     // +0x44
    int32_t m_character0;         // +0x4C  character of player 0
    uint8_t m_unk50[8];
    int32_t m_character1;         // +0x58  character of player 1
    uint8_t m_unk5C[0x68];
    struct Player {
        bool    m_unk00;
        uint8_t m_unk01[0x23];
    }       m_players[2];         // +0xC4
    uint8_t m_unk10C[0x1C];
    int32_t m_unk128;             // +0x128  copied from pongAudioTuning
    int32_t m_pointsSetting;      // +0x12C  0: 5, 1: 7, 2: 11, other: 21 points
    int32_t m_gamesSetting;       // +0x130  0: single game, 1: best of 3, other: best of 5
    int32_t m_unk134;             // +0x134
    int32_t m_pointsPerGame;      // +0x138
    int32_t m_unk13C;             // +0x13C
    int32_t m_servesPerTurn;      // +0x140
    uint8_t m_unk144[9];
    bool    m_unk14D;             // +0x14D
};
static_assert(offsetof(pongAudioMatchView, m_pointsSetting) == 0x12C || sizeof(void*) != 4, "layout");

/** A character. */
struct pongAudioCharacterView {
    struct AudioData {
        uint8_t     m_unk00[0x10];
        const char* m_pShortName;    // +0x10  one of two names of the banks and cues of the character
        const char* m_pName;         // +0x14  the other
        uint8_t     m_unk18[0x0C];
        bool        m_hasShortVoiceBank;  // +0x24  the voice bank is named after m_pShortName
        bool        m_hasUpperFoley;      // +0x25
        bool        m_hasLowerFoley;      // +0x26
        bool        m_hasChant1;          // +0x27  the first of the two variations of the chants
        bool        m_hasChant2;          // +0x28
        bool        m_hasShortFansBank;   // +0x29  the bank of the fans is named after m_pShortName
    };

    struct Unk2C {
        uint8_t     m_unk00[0x10];
        const char* m_pName;         // +0x10
    };

    uint8_t    m_unk00[0x10];
    int32_t    m_homeLevel;          // +0x10
    uint8_t    m_unk14[0x18];
    Unk2C*     m_pUnk2C;             // +0x2C
    uint8_t    m_unk30[4];
    AudioData* m_pAudio;             // +0x34
};

/** Object at g_pCharDataMgr. */
struct pongAudioCharacterListView {
    uint8_t                  m_unk00[0x18];
    pongAudioCharacterView** m_ppCharacters;  // +0x18
};

/** gdLevelData. The names of the fields are those of its file. */
struct pongAudioLevelView {
    uint8_t     m_unk00[0x14];
    const char* m_pLevelName;      // +0x14
    uint8_t     m_unk18[8];
    bool        m_isUnlockable;    // +0x20
    bool        m_isSelectable;    // +0x21
    bool        m_isInterior;      // +0x22
    bool        m_hasCrowd;        // +0x23
    bool        m_hasAmbientTuning;  // +0x24
    const char* m_pBallBankName;   // +0x28
    const char* m_pCrowdBankName;  // +0x2C
    const char* m_pIntroMusic;     // +0x30
    int32_t     m_unk34;
    uint32_t    m_reverbParameters[12];  // +0x38  for the driver
    uint8_t     m_unk68[4];
    float       m_speechMinimumDistance;  // +0x6C  for the sounds of a swing
    float       m_speechMaximumDistance;  // +0x70
    int32_t     m_numSpecialNoises;       // +0x74
    int32_t     m_numSuperSpecialNoises;  // +0x78
};

/** Object at g_pIntensityMgr. */
struct pongAudioIntensityView {
    uint8_t m_unk00[0x8C];
    float   m_unk8C;               // +0x8C
    float   m_focus;               // +0x90  0 to 1
    uint8_t m_unk94[4];
    int32_t m_gameNumber;          // +0x98  from 1
    bool    m_unk9C;               // +0x9C
    bool    m_unk9D;               // +0x9D
};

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
extern class gdGameData* g_pGameData;       // @ 0x825EAB28
extern void* g_pMatchData;         // @ 0x825EAB2C  a MatchScore
extern void* g_pCharDataMgr;       // @ 0x8271A2E4
extern void* g_pOptionsData;       // @ 0x8271A364
extern void* g_pAudioManager;      // @ 0x82606410  a pongAudioManager
extern void* g_pIntensityMgr;      // @ 0x8271A308
extern void* g_pMatchConfig;       // @ 0x8271A32C
extern void* g_pPlayerMgr;         // @ 0x82606430

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00
extern "C" void* xmlNodeStruct_GetChild(void* levels, uint32_t index);     // @ 0x821DC2A0

extern "C" uint8_t lbl_825E0AFC[];  // type descriptor of PongNetGameModeCoordinator
extern "C" uint8_t lbl_825E0B54[];  // type descriptor of PongNetRoundRobinCoordinator

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);

inline const pongAudioMatchView* GetAudioMatch() {
    return reinterpret_cast<const pongAudioMatchView*>(g_pGameData);
}

inline const MatchScore* GetAudioScore() {
    return static_cast<const MatchScore*>(g_pMatchData);
}

inline const plyrIntensityMgr* GetIntensityMgr() {
    return static_cast<const plyrIntensityMgr*>(g_pIntensityMgr);
}

/** The level of the current match. */
inline const pongAudioLevelView* GetAudioLevel() {
    return static_cast<const pongAudioLevelView*>(
        xmlNodeStruct_GetChild(g_pLevelDataManager, GetAudioMatch()->m_level));
}

/** The character of a player. */
inline const pongAudioCharacterView* GetAudioCharacter(int32_t player) {
    return static_cast<const pongAudioCharacterView*>(plrPlayerMgr_GetCharData(g_pGameData, player));
}

inline const pongAudioPlayerView* GetAudioPlayer(int32_t player) {
    const auto* const pPlayers = static_cast<const pongAudioPlayerListView*>(g_pPlayerMgr);
    return pPlayers->m_apPlayers[pPlayers->m_aPlayerIndex[player]];
}

/** Whether the camera is behind the other player. Sounds of this player are quieter then. */
inline bool IsFarFromCamera(int32_t player) {
    const auto* const pCamera = static_cast<const pongAudioCameraView*>(g_pMatchConfig);
    return pCamera->m_isBehindPlayer && (GetAudioMatch()->m_unk40 ^ pCamera->m_unk05) != player;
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
