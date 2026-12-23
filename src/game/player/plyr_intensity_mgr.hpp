/**
 * plyr_intensity_mgr.hpp — How exciting the match is for each player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

struct pongMessage;

/**
 * How much each event adds to the intensity of a player. This is the class
 * gdCharIntensityFactors of the character data; the names are those of its XML
 * fields.
 */
struct plyrIntensityFactors {
    uint8_t _pad00[0x10];
    float m_aceServe;              // +0x10
    float m_pointWin;              // +0x14
    float m_lungeRet;              // +0x18
    float m_lungeMiss;             // +0x1C
    float m_rallyThresh;           // +0x20
    float m_rallyThreshCount;      // +0x24
    float m_rallyOffset;           // +0x28
    float m_rallyOffsetCount;      // +0x2C
    float m_focusShotSucc;         // +0x30
    float m_focusShotFail;         // +0x34
    float m_focusShotRetSuccess;   // +0x38
    float m_focusShotRetFail;      // +0x3C
    float m_edgeOfTable;           // +0x40
    float m_edgeOfTableRet;        // +0x44
    float m_edgeOfTableDist;       // +0x48  metres
    float m_hitNetRet;             // +0x4C
    float m_hitNetNoRet;           // +0x50
    float m_hitNetNoPlay;          // +0x54
    float m_extremeAngleShot;      // +0x58
    float m_extremeAngleRet;       // +0x5C
    float m_extremeAngleDegrees;   // +0x60
    float m_doubleBounce;          // +0x64
    float m_farShot;               // +0x68
    float m_farShotDist;           // +0x6C  metres from the middle of the table
    float m_serviceNet;            // +0x70
    float m_deuce;                 // +0x74
    float m_gamePoint;             // +0x78
    float m_slamShot;              // +0x7C
    float m_pointIntDecTime;       // +0x80  seconds between two steps down
    float m_pointIntDecAmount;     // +0x84
    float m_gameIntDecTime;        // +0x88
    float m_gameIntDecAmount;      // +0x8C
    float m_npiMinInc;             // +0x90
    float m_npiMinIncVal;          // +0x94
    float m_npiMaxDec;             // +0x98
    float m_npiMaxDecVal;          // +0x9C
};
static_assert(sizeof(plyrIntensityFactors) == 0xA0, "gdCharIntensityFactors is 0xA0 bytes");

/** Names of the match events from the table at 0x825C4B78. */
enum pongMatchEvent : int {
    EVENT_SERVICE_ACE                  = 0x4001,
    EVENT_RETURN_NET                   = 0x4002,
    EVENT_RETURN_OUT                   = 0x4003,
    EVENT_HIT_NET_RET                  = 0x4004,
    EVENT_HIT_NET_NO_RET               = 0x4005,
    EVENT_POINT_SCORED                 = 0x4006,
    EVENT_GAME_POINT                   = 0x4007,
    EVENT_DEUCE                        = 0x4008,
    EVENT_SERVE_LET                    = 0x4009,
    EVENT_SERVE_FAULT                  = 0x400A,
    EVENT_FAR_SHOT                     = 0x400B,
    EVENT_EXTREME_ANGLE                = 0x400C,
    EVENT_EXTREME_ANGLE_MISS           = 0x400D,
    EVENT_EXTREME_ANGLE_RET            = 0x400E,
    EVENT_END_OF_TABLE                 = 0x400F,
    EVENT_SIDE_OF_TABLE                = 0x4010,
    EVENT_END_OF_TABLE_GRAZE           = 0x4011,
    EVENT_SIDE_OF_TABLE_GRAZE          = 0x4012,
    EVENT_EDGE_OF_TABLE_MISS           = 0x4013,
    EVENT_EDGE_OF_TABLE_RET            = 0x4014,
    EVENT_RALLY_THRESHOLD              = 0x4015,
    EVENT_RALLY_OFFSET                 = 0x4016,
    EVENT_DOUBLE_BOUNCE                = 0x4017,
    EVENT_FOCUS_SHOT                   = 0x4018,
    EVENT_FOCUS_SHOT_LANDED            = 0x4019,
    EVENT_FOCUS_SHOT_MISSED            = 0x401A,
    EVENT_LUNGE_SHOT_MISS              = 0x401B,
    EVENT_LUNGE_SHOT_HIT               = 0x401C,
    EVENT_FAR_LUNGE_SHOT_MISS          = 0x401D,
    EVENT_FAR_LUNGE_SHOT_HIT           = 0x401E,
    EVENT_WHIFFER                      = 0x401F,
    EVENT_LOB_APEX                     = 0x4020,
    EVENT_BALL_HIT_PLAYER              = 0x4021,
    EVENT_SLAM_SHOT                    = 0x4022,
    EVENT_SLAM_SHOT_LANDED             = 0x4023,
    EVENT_SLAM_SHOT_MISSED             = 0x4024,
    EVENT_SOFT_SHOT                    = 0x4025,
    EVENT_SOFT_SHOT_LANDED             = 0x4026,
    EVENT_SOFT_SHOT_MISSED             = 0x4027,
    EVENT_SHOW_REPLAY                  = 0x4028,
    EVENT_SHOW_CUTSCENE                = 0x4029,
    EVENT_SHOW_MINI_EMOTE              = 0x402A,
    EVENT_DEEP_RALLY_THRESHOLD_REACHED = 0x402B,
    EVENT_DEEP_RALLY_BEGIN_DESCENT     = 0x402C,
    EVENT_DEEP_RALLY_END_DESCENT       = 0x402D,
    EVENT_DEEP_RALLY_END               = 0x402E,
    EVENT_RALLY_MUSIC_THRESHOLD_REACHED = 0x402F,
};

/**
 * plyrIntensityMgr  [vtable @ 0x820592D4, object at *0x8271A308]
 *
 * Turns what happens on the table into named match events, and the events into
 * three intensities per player: for the point, the game and the match. The
 * emotions of the players, the crowd, replays and cut scenes follow them.
 *
 * The class has two virtual functions: the destructor @ 0x822808A0, which it
 * shares with other singletons, and HandleMessage.
 */
struct plyrIntensityMgr {
    uint32_t m_vtable;             // +0x00  guest address
    uint32_t m_pFactors[2];        // +0x04  guest addresses of plyrIntensityFactors
    float    m_pointIntensity[2];  // +0x0C
    float    m_lastPointIntensity[2];  // +0x14  at the end of the point before
    float    m_previousPointIntensity[2];  // +0x1C  before the last event
    float    m_gameIntensity[2];   // +0x24
    float    m_matchIntensity;     // +0x2C
    float    m_pointDecayTime[2];  // +0x30  seconds until the next step down
    float    m_gameDecayTime[2];   // +0x38
    float    m_emotion[2];         // +0x40  -1 to 1, the players have opposite signs
    float    m_rallyEmotion[2];    // +0x48  the same with the "Rally" factors
    int32_t  m_lastBounceSide;     // +0x50  -1 for none
    int32_t  m_lastSwingPlayer;    // +0x54  from message 0x1008
    int32_t  m_lastHitPlayer;      // +0x58
    uint8_t  m_canDoubleBounce;    // +0x5C
    uint8_t  m_hasHitEdge;         // +0x5D
    uint8_t  m_hasExtremeAngle;    // +0x5E
    uint8_t  m_hasFocusShot;       // +0x5F
    uint8_t  m_hasSoftShot;        // +0x60
    uint8_t  m_hasSlamShot;        // +0x61  never set in the functions known so far
    uint8_t  m_hasHitNet;          // +0x62
    uint8_t  m_isDecaying;         // +0x63  the intensities sink with time
    uint8_t  m_wasReplayShown;     // +0x64
    uint8_t  m_wasCutsceneShown;   // +0x65
    uint8_t  m_wasMiniEmoteShown;  // +0x66
    uint8_t  m_unk67;              // +0x67  set by a serve let
    uint8_t  m_isShowForced;       // +0x68  replay, cut scene and emote are due whatever the intensity
    uint8_t  m_isReplayDue;        // +0x69
    uint8_t  m_isCutsceneDue;      // +0x6A
    uint8_t  m_isMiniEmoteDue;     // +0x6B
    int32_t  m_rallyCount;         // +0x6C
    int32_t  m_longestRally;       // +0x70
    int32_t  m_totalRallyCount;    // +0x74  of all points
    int32_t  m_pointCount;         // +0x78
    int32_t  m_deepRallyCount;     // +0x7C  rally that counts as deep, raised each time
    float    m_deepRallyTime;      // +0x80
    uint8_t  m_isDeepRallyFalling; // +0x84
    uint8_t  m_hasDeepRallyFallen; // +0x85
    uint8_t  _pad86[2];
    float    m_deepRally;          // +0x88  0 to 1
    float    m_lastDeepRally;      // +0x8C
    float    m_deepFocus;          // +0x90  0 to 1
    float    m_rallyIntensityThreshold;  // +0x94
    int32_t  m_gameNumber;         // +0x98  1 for the first game, 0 before a match
    uint8_t  m_isGameOver;         // +0x9C
    uint8_t  m_isPointRunning;     // +0x9D
    uint8_t  _pad9E[2];
    float    m_emotePointFactor;   // +0xA0
    float    m_emoteGameFactor;    // +0xA4
    float    m_emoteMatchFactor;   // +0xA8
    float    m_rallyPointFactor;   // +0xAC
    float    m_rallyGameFactor;    // +0xB0
    float    m_rallyMatchFactor;   // +0xB4

    /** Makes g_pIntensityMgr. @ 0x822BF8E8 */
    static void Create();
    void Reset();                                   // @ 0x82199F28 (was util_9F28)
    void Update();                                  // @ 0x8219A070 (was pg_A070_h)
    int32_t GetPointLevel() const;                  // @ 0x8219A328
    int32_t GetGameLevel() const;                   // @ 0x8219A3B0
    float GetMatchProgress() const;                 // @ 0x8219A448
    void DetectEvents(const pongMessage* message);  // @ 0x8219A508 (was SinglesNetworkClient_A508_h)
    void ApplyEvent(const pongMessage* event);      // @ 0x8219B848 (was atSingleton_B848)
    void HandleMessage(const pongMessage* message); // [1] @ 0x8219C528 (was atSingleton_rtti_92D4_1)
    void UpdateEmotion(int32_t winner);             // @ 0x8219C5B0
    void UpdateRallyEmotion(int32_t winner);        // @ 0x8219C6F8
    void LoadTuning();                              // @ 0x8219C810

private:
    void HandlePointStart();
    void HandleGameStart();
    void HandleRallyCount(int32_t count);
    void HandleBounce(int32_t side);
    void HandleHit(int32_t player);
    void HandleMissedSwing(int32_t player);
    void HandlePointScored(int32_t winner);
    void Raise(int32_t player, float plyrIntensityFactors::*factor);
    void RaiseBoth(float plyrIntensityFactors::*factor);
    void UpdateGameIntensities();
    float GetTotalPointIntensity() const;
};
static_assert(offsetof(plyrIntensityMgr, m_rallyCount) == 0x6C, "plyrIntensityMgr layout");
static_assert(offsetof(plyrIntensityMgr, m_rallyMatchFactor) == 0xB4, "plyrIntensityMgr layout");

extern float g_maxPointIntensity;  // @ 0x825C8098
