/**
 * ai_player.hpp — The computer that controls a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every player has an aiPlayer; it also takes over from a person who does not
 * serve. How well it plays comes from the settings in gdaiDataMgr.
 */
#pragma once

#include "pong_player_internal.hpp"

#include "game/data/gd_ai_data_mgr.hpp"

struct aiPlayer;

/** Where the computer walks to before its serve, and when it presses which button. The type is not in the RTTI. */
struct aiServePlan {
    uint8_t  _pad00[4];         // +0x00
    float    m_timeLeft;        // +0x04  until the serve is started
    float    m_timeBase;        // +0x08
    uint8_t  _pad0C[4];         // +0x0C
    float    m_timeRange;       // +0x10
    float    m_walkTime;        // +0x14
    float    m_walkTimeLeft;    // +0x18
    uint8_t  _pad1C[8];         // +0x1C
    float    m_rangeX;          // +0x24
    float    m_rangeZ;          // +0x28
    float    m_offsetZ;         // +0x2C
    float    m_targetX;         // +0x30
    float    m_targetZ;         // +0x34
    uint8_t  m_hasTarget;       // +0x38
    uint8_t  m_isWalking;       // +0x39
    uint8_t  _pad3A[2];         // +0x3A
    float    m_secondBase;      // +0x3C
    float    m_secondRange;     // +0x40
    float    m_secondValue;     // +0x44
    float    m_unk48;           // +0x48  time since m_unk4C was set
    uint8_t  m_unk4C;           // +0x4C
    uint8_t  m_unk4D;           // +0x4D

    void Restart();                                         // @ 0x821A6A98
    bool Update(pongPlayer* player, aiPlayer* ai);          // @ 0x821A68C0
    bool UpdateWalk(pongPlayer* player, aiPlayer* ai);      // @ 0x821A6930
    void ChooseTarget(const float* playerPosition, float* outXZ) const;     // @ 0x821A6B80
};
static_assert(sizeof(aiServePlan) == 0x50, "aiServePlan layout");

/** A chance and the largest value that it may get. */
struct aiChance {
    float m_value;              // +0x00
    float m_maximum;            // +0x04
};

/**
 * aiSpin  [vtable @ 0x8203A904] — the spin for the next shot
 *
 * The directions are those of the four buttons, see pongBallHitData::SetSpin.
 */
struct aiSpin {
    uint32_t m_pVtable;         // +0x00
    float    m_presses[4];      // +0x04  +Y, -Y, -X, +X; input of pongBallHitData::SetSpin
    uint8_t  _pad14[8];         // +0x14
    float    m_chancePositiveY; // +0x1C
    float    m_chanceNegativeY; // +0x20
    uint8_t  _pad24[8];         // +0x24
    float    m_chanceNegativeX; // +0x2C
    float    m_chancePositiveX; // +0x30
    aiChance m_unk34[4];        // +0x34
    uint8_t  m_useNegativeY;    // +0x54
    uint8_t  m_usePositiveY;    // +0x55
    uint8_t  m_usePositiveX;    // +0x56
    uint8_t  m_useNegativeX;    // +0x57
    uint8_t  m_isChosen;        // +0x58  m_presses has been filled

    void Clear() {
        m_useNegativeY = 0;
        m_usePositiveY = 0;
        m_usePositiveX = 0;
        m_useNegativeX = 0;
        m_isChosen = 0;
    }
    void Choose();              // @ 0x821A66A8
};

/** The last shots of both players, which the computer learns from. The type is not in the RTTI. */
struct aiShotMemory {
    static constexpr int kEntryCount = 5;

    enum Kind { KIND_POSITION = 0, KIND_SHOT = 2 };

    struct alignas(16) Entry {
        int32_t m_kind;             // +0x00
        int32_t m_unk04;            // +0x04
        uint8_t _pad08[8];          // +0x08
        vec3    m_position;         // +0x10  KIND_POSITION
        int32_t m_playerIndex;      // +0x20  KIND_POSITION
        uint8_t _pad24[32];         // +0x24
        int32_t m_spinDirection;    // +0x44  KIND_SHOT
        int32_t m_swingType;        // +0x48  KIND_SHOT
        uint8_t m_unk4C;            // +0x4C
        uint8_t m_unk4D;            // +0x4D  not looked at when set
        uint8_t _pad4E[2];          // +0x4E
    };

    Entry   m_shots[kEntryCount];       // +0x000
    Entry   m_positions[kEntryCount];   // +0x190
    int32_t m_shotCount;                // +0x320
    int32_t m_positionCount;            // +0x324
    aiPlayer* m_ai;                     // +0x328

    void Reset();                                           // @ 0x821A6080
    void LearnFromPosition(const Entry* entry);             // @ 0x821A6110
    void LearnFromShot(const Entry* entry);                 // @ 0x821A6290
    Entry* AddPosition(int32_t playerIndex);                // @ 0x821A65D8
    Entry* AddShot(int32_t spinDirection, int32_t swingType);   // written out in 0x821A5328
};
static_assert(offsetof(aiShotMemory, m_positions) == 0x190, "aiShotMemory layout");

/** aiPlayer  [vtable @ 0x8203A83C], at +0x1F0 of a player */
struct aiPlayer {
    static constexpr int kPositionCount = 30;

    uint32_t     m_pVtable;             // +0x000
    float        m_wanderTimeLeft;      // +0x004
    float        m_wanderInterval;      // +0x008
    uint8_t      _pad00C[4];            // +0x00C
    float        m_wanderDistance;      // +0x010
    uint8_t      _pad014[12];           // +0x014
    vec3         m_wanderOffset;        // +0x020
    pongPlayer*  m_pPlayer;             // +0x030
    aiServePlan* m_pServePlan;          // +0x034
    aiSpin*      m_pSpin;               // +0x038
    uint8_t      m_mustChooseCatchPosition;     // +0x03C  set by Reset
    uint8_t      m_hasReadyPosition;    // +0x03D  see UpdateReadyPosition
    uint8_t      _pad03E[18];           // +0x03E
    vec3         m_leftPositions[kPositionCount];   // +0x050  beside the path of the ball
    vec3         m_rightPositions[kPositionCount];  // +0x230
    int32_t      m_leftPositionCount;   // +0x410
    int32_t      m_rightPositionCount;  // +0x414
    float        m_positionRange;       // +0x418  depth covered by those positions
    uint8_t      _pad41C[36];           // +0x41C
    vec3         m_catchPosition;       // +0x440  where the ball will be hit
    vec3         m_readyPosition;       // +0x450  where the next shot is waited for
    uint8_t      m_hasStartedSwing;     // +0x460
    uint8_t      _pad461[3];            // +0x461
    float        m_unk464;              // +0x464
    uint8_t      _pad468[4];            // +0x468
    uint8_t      m_isWalkingToCatch;    // +0x46C
    uint8_t      _pad46D[7];            // +0x46D
    float        m_unk474;              // +0x474
    float        m_unk478;              // +0x478
    uint8_t      _pad47C[4];            // +0x47C
    vec3         m_walkTarget;          // +0x480  +4 is 1 when it is set
    uint8_t      m_mustRepeatWalk;      // +0x490  could not walk because of a swing
    uint8_t      _pad491[3];            // +0x491
    float        m_walkUnk18;           // +0x494  second argument of WalkTo
    uint8_t      _pad498[28];           // +0x498
    float        m_unk4B4;              // +0x4B4  0 to 1, rises with 0.1
    float        m_unk4B8;              // +0x4B8  0 to 1, rises with 0.1
    float        m_strengthX;           // +0x4BC
    float        m_strengthY;           // +0x4C0
    uint8_t      _pad4C4[12];           // +0x4C4
    float        m_incomingSpin[3];     // +0x4D0  X and Y of the spin of the opponent's shot, 0
    uint8_t      _pad4DC[4];            // +0x4DC
    uint8_t      m_unk4E0;              // +0x4E0  set when the opponent hits the ball in a rally
    uint8_t      m_isSwingPressed;      // +0x4E1
    uint8_t      m_unk4E2;              // +0x4E2  set once m_catchPosition has been chosen
    uint8_t      m_unk4E3;              // +0x4E3
    float        m_reactionStart;       // +0x4E4  match time, 0 when there is nothing to react to
    float        m_reactionTime;        // +0x4E8
    float        m_unk4EC;              // +0x4EC
    uint8_t      m_unk4F0;              // +0x4F0
    uint8_t      _pad4F1[3];            // +0x4F1
    float        m_unk4F4;              // +0x4F4
    uint8_t      m_hasSeenShot;         // +0x4F8  the shot of the opponent is in m_memory
    uint8_t      m_unk4F9;              // +0x4F9
    uint8_t      _pad4FA[2];            // +0x4FA
    float        m_extraDepth;          // +0x4FC  0 to 1.25, how much further back than usual to wait
    float        m_sideOffset;          // +0x500  added to the X of m_readyPosition
    int32_t      m_aimDirection;        // +0x504  see SetAim
    float        m_unk508;              // +0x508
    float        m_readyTimeLeft;       // +0x50C
    float        m_aimHoldTime;         // +0x510
    float        m_aimHoldLimit;        // +0x514
    uint8_t      m_unk518;              // +0x518
    uint8_t      _pad519[3];            // +0x519
    int32_t      m_catchPositionCount;  // +0x51C
    uint8_t      m_isAimFinal;          // +0x520
    uint8_t      m_unk521;              // +0x521
    uint8_t      m_isAimHeld;           // +0x522
    uint8_t      m_unk523;              // +0x523
    uint8_t      _pad524[12];           // +0x524
    vec3         m_catchPositions[kPositionCount];  // +0x530  on the side of m_catchPosition
    uint8_t      m_unk710;              // +0x710  the meter has been full
    uint8_t      _pad711[3];            // +0x711
    float        m_unk714;              // +0x714
    float        m_unk718;              // +0x718  0.1 unless the lead is above 2

    // Factors of the chances of gdaiDataMgr, by the function that they are for.
    float        m_targetCounterFactor; // +0x71C
    float        m_openSideFactor;      // +0x720
    float        m_mixUpFactor;         // +0x724
    float        m_weakSideFactor;      // +0x728
    float        m_unk72C;              // +0x72C  chance to aim closer to the net
    float        m_unk730;              // +0x730  chance to aim closer to the edge
    float        m_wideFactor;          // +0x734
    float        m_spinCounterFactor;   // +0x738
    float        m_unk73C;              // +0x73C
    float        m_shortFactor;         // +0x740  also used as a chance itself
    float        m_longFactor;          // +0x744
    uint8_t      _pad748[4];            // +0x748
    float        m_combineSpinFactor;   // +0x74C
    int32_t      m_unk750;              // +0x750
    float        m_unk754;              // +0x754
    uint8_t      m_unk758;              // +0x758
    uint8_t      _pad759[3];            // +0x759
    float        m_aimX;                // +0x75C
    float        m_aimY;                // +0x760
    uint8_t      m_isShotPlanned;       // +0x764
    uint8_t      m_unk765;              // +0x765
    uint8_t      m_unk766;              // +0x766
    uint8_t      m_unk767;              // +0x767
    uint8_t      m_unk768;              // +0x768
    uint8_t      _pad769[3];            // +0x769
    float        m_serveMeterTarget;    // +0x76C  0 to 100
    float        m_serveChargeTarget;   // +0x770  pongBallHitData +0x13C at which the serve is started
    uint8_t      _pad774[12];           // +0x774
    aiShotMemory m_memory;              // +0x780

    // ai_player.cpp
    aiPlayer* PlaceResource(const uint32_t* relocation);    // @ 0x821A5FC8
    void Destroy(uint32_t flags);       // vtable slot 0 @ 0x821A02F0
    bool Reset();                       // @ 0x821A0A10
    void Update();                      // @ 0x821A0388
    void UpdateRally();                 // @ 0x821A5328
    bool HasReacted();                  // @ 0x821A49E8
    bool IsAtCatchPosition() const;     // @ 0x821A4AE0
    bool IsTimeToSwing();               // @ 0x821A4C68
    bool MustSwingNow();                // @ 0x821A4D90
    int32_t GetLead() const;            // points ahead of the opponent
    bool IsBehindOrLevel() const;       // written out in the functions that use it

    // ai_player_move.cpp
    bool WalkTo(vec3* target, float unk18, float radius);   // @ 0x821A5DF8
    void UpdateWander();                // @ 0x821A3E20
    void UpdateReadyPosition();         // @ 0x821A41A0
    void ReconsiderReadyPosition();     // @ 0x821A06F0
    void AddPositionError(vec3* position) const;            // @ 0x821A4580
    void UpdateCatchPosition();         // @ 0x821A4700
    void FindPositionsBesideBall();     // @ 0x821A5758
    const vec3* ChooseNearestPosition();        // @ 0x821A59B8
    const vec3* ChooseOnFurtherSide();          // @ 0x821A5BD0

    // ai_player_aim.cpp
    void SetMeterUse(bool isWanted);    // @ 0x821A0CA8
    void GetSideAwayFromOpponent(float* outX, float deadZone) const;    // @ 0x821A0F10
    void SetSideSpin(float aimX);       // @ 0x821A0FC8
    void PlanSpinShot(float* aimX);     // @ 0x821A10C0
    void PlanShortShot(float* aimY);    // @ 0x821A1208
    void PlanShot();                    // @ 0x821A1328
    void PlanKillShot(float* aimX);     // @ 0x821A2858
    void SetAim(float x, float y);      // @ 0x821A3BC0
    void GetRandomAim(float* outX, float* outY) const;      // @ 0x821A3CD0
    void MixUpAim();                    // @ 0x821A4870
    void CorrectAim();                  // @ 0x821A5078


    // ai_player_choice.cpp
    static bool HasOpponentSpinPositiveX();     // @ 0x821A0C58
    void ChooseShot(float* aimX, float* aimY);  // @ 0x821A2968
    void PrepareShot();                         // @ 0x821A1460
};
static_assert(sizeof(void*) != 4 || sizeof(aiPlayer) == 0xAB0, "aiPlayer layout");
static_assert(sizeof(void*) != 4 || offsetof(aiPlayer, m_catchPositions) == 0x530, "aiPlayer layout");
static_assert(sizeof(void*) != 4 || offsetof(aiPlayer, m_strengthX) == 0x4BC, "aiPlayer layout");

extern void* g_pMatchData;              // @ 0x825EAB2C  points of the players at +4 and +8
extern void* g_pAIDataMgr;              // @ 0x8271A330
extern void* g_pPlayerMgr;              // @ 0x82606430  players at +0x74, the player of each slot at +0x84
extern uint32_t g_prngState[2];         // @ 0x825CA2C8  value, carry

constexpr float kTargetFrameTime = 1.0f / 60.0f;    // @ 0x825CAF0C, writable in the original

inline const gdaiDataMgr* AiData() {
    return static_cast<const gdaiDataMgr*>(g_pAIDataMgr);
}

/** The first entry of the skill statistics, null without any. */
inline const gdaiSkillStats* AiSkillStats(const gdaiDataMgr* data) {
    return data->m_skillStats.m_ppNodes[0];
}

/** From 0 up to 1. */
inline float NextRandomFraction() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(g_prngState[0] & 0x7FFFFF) * 1.1920929e-07f;  // @ 0x82079E68
}

inline bool Happens(float chance) {
    return NextRandomFraction() <= chance;
}

/** base + fraction, in one rounding step as in the original. */
inline float NextRandomFrom(float base) {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return __builtin_fmaf(static_cast<float>(g_prngState[0] & 0x7FFFFF), 1.1920929e-07f, base);
}

/** Position of a player, from its matrix. */
inline const vec3& PlayerPosition(int32_t slot) {
    return pongGuest::FieldAt<vec3>(MatchSlots()->m_pTransform[slot], 0x30);
}

/** The player on the other side, null when there is none. */
inline pongPlayer* GetOpponent(const pongPlayer* player) {
    const uint32_t* const players = &pongGuest::FieldAt<uint32_t>(g_pPlayerMgr, 0x74);
    const int32_t* const slotPlayers = &pongGuest::FieldAt<int32_t>(g_pPlayerMgr, 0x84);
    return pongGuest::GuestPtr<pongPlayer>(players[slotPlayers[player->m_inputSlotIdx == 0 ? 1 : 0]]);
}

inline int32_t aiPlayer::GetLead() const {
    const int32_t first = pongGuest::FieldAt<int32_t>(g_pMatchData, 4);
    const int32_t second = pongGuest::FieldAt<int32_t>(g_pMatchData, 8);
    return m_pPlayer->m_inputSlotIdx == 1 ? second - first : first - second;
}

inline bool aiPlayer::IsBehindOrLevel() const {
    return !(GetLead() > 0);
}
