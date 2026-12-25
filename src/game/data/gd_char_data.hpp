/**
 * gd_char_data.hpp — the characters and what the game knows about them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Read from characters.xml. Every character has one element with its names,
 * and below it one element for each kind of data. The model is in
 * gd_cr_data.hpp.
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"
#include "xml_node_types.hpp"

struct gdCrData;

/** Skills of a character, for the normal state and the two levels of "in the zone" (ITZ).  [vtable @ 0x82049F1C, 0xA0 bytes] */
struct gdPlyrAttr : public rage::xmlNodeStruct {
    float m_topSpin = 1.0f;                 // +0x10  "TopSpin"
    float m_backSpin = 1.0f;                // +0x14  "BackSpin"
    float m_strength = 1.0f;                // +0x18  "Strength"
    float m_sidespin = 1.0f;                // +0x1C  "Sidespin"
    float m_accuracy = 1.0f;                // +0x20  "Accuracy"
    float m_spinDefense = 1.0f;             // +0x24  "SpinDefense"
    float m_sideSpinDefense = 1.0f;         // +0x28  "SideSpinDefense"
    float m_topSpinITZ = 1.0f;              // +0x2C  "TopSpinITZ"
    float m_backSpinITZ = 1.0f;             // +0x30  "BackSpinITZ"
    float m_strengthITZ = 1.0f;             // +0x34  "StrengthITZ"
    float m_sidespinITZ = 1.0f;             // +0x38  "SidespinITZ"
    float m_accuracyITZ = 1.0f;             // +0x3C  "AccuracyITZ"
    float m_spinDefenseITZ = 1.0f;          // +0x40  "SpinDefenseITZ"
    float m_sideSpinDefenseITZ = 1.0f;      // +0x44  "SideSpinDefenseITZ"
    float m_topSpinMaxITZ = 1.0f;           // +0x48  "TopSpinMaxITZ"
    float m_backSpinMaxITZ = 1.0f;          // +0x4C  "BackSpinMaxITZ"
    float m_strengthMaxITZ = 1.0f;          // +0x50  "StrengthMaxITZ"
    float m_sidespinMaxITZ = 1.0f;          // +0x54  "SidespinMaxITZ"
    float m_accuracyMaxITZ = 1.0f;          // +0x58  "AccuracyMaxITZ"
    float m_spinDefenseMaxITZ = 1.0f;       // +0x5C  "SpinDefenseMaxITZ"
    float m_sideSpinDefenseMaxITZ = 1.0f;   // +0x60  "SideSpinDefenseMaxITZ"
    float m_speed = 1.0f;                   // +0x64  "Speed"
    float m_serving = 1.0f;                 // +0x68  "Serving"
    float m_footwork = 1.0f;                // +0x6C  "Footwork"
    float m_momentum = 1.0f;                // +0x70  "Momentum"
    float m_locoRallySpeed = 1.0f;          // +0x74  "LocoRallySpeed"
    float m_locoRallyAccel = 1.0f;          // +0x78  "LocoRallyAccel"
    float m_locoRallyCIDAccel = 1.0f;       // +0x7C  "LocoRallyCIDAccel"
    float m_locoServeSpeed = 1.0f;          // +0x80  "LocoServeSpeed"
    float m_locoServeAccel = 1.0f;          // +0x84  "LocoServeAccel"
    float m_serveTopSpin = 1.0f;            // +0x88  "ServeTopSpin"
    float m_serveBackSpin = 1.0f;           // +0x8C  "ServeBackSpin"
    float m_serveLeftSpin = 1.0f;           // +0x90  "ServeLeftSpin"
    float m_serveRightSpin = 1.0f;          // +0x94  "ServeRightSpin"
    float m_serveAccuracy = 1.0f;           // +0x98  "ServeAccuracy"
    float m_approachRate = 1.0f;            // +0x9C  "ApproachRate"

    ~gdPlyrAttr() override;                         // [0]  @ 0x8220DA58
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220DBE0
    void AddValues() override;                 // [21] @ 0x8220DC28
    const char* GetTypeName() const override;       // [22] @ 0x8220DAB8
};

/** What a skill of 1 stands for; the same for all characters.  [vtable @ 0x82049F84, 0x94 bytes] */
struct gdPlyrLimits : public rage::xmlNodeStruct {
    float m_maxTopSpinRPS = 0.0f;           // +0x10  "MaxTopSpinRPS"
    float m_maxBackSpinRPS = 0.0f;          // +0x14  "MaxBackSpinRPS"
    float m_maxSideSpinRPS = 0.0f;          // +0x18  "MaxSideSpinRPS"
    float m_maxTopSpinRPSITZ = 0.0f;        // +0x1C  "MaxTopSpinRPSITZ"
    float m_maxBackSpinRPSITZ = 0.0f;       // +0x20  "MaxBackSpinRPSITZ"
    float m_maxSideSpinRPSITZ = 0.0f;       // +0x24  "MaxSideSpinRPSITZ"
    float m_maxTopSpinRPSMaxITZ = 0.0f;     // +0x28  "MaxTopSpinRPSMaxITZ"
    float m_maxBackSpinRPSMaxITZ = 0.0f;    // +0x2C  "MaxBackSpinRPSMaxITZ"
    float m_maxSideSpinRPSMaxITZ = 0.0f;    // +0x30  "MaxSideSpinRPSMaxITZ"
    float m_maxTopSpinRPSServe = 0.0f;      // +0x34  "MaxTopSpinRPSServe"
    float m_maxBackSpinRPSServe = 0.0f;     // +0x38  "MaxBackSpinRPSServe"
    float m_maxSideSpinRPSServe = 0.0f;     // +0x3C  "MaxSideSpinRPSServe"
    float m_maxSpinChargeTime = 2.0f;       // +0x40  "MaxSpinChargeTime"
    float m_maxSpinChargeTimeITZ = 1.0f;    // +0x44  "MaxSpinChargeTimeITZ"
    float m_maxSpinChargeTimeMaxITZ = 0.75f;  // +0x48  "MaxSpinChargeTimeMaxITZ"
    float m_tgtApproachRate = 2.0f;         // +0x4C  "TgtApproachRate"
    float m_tgtApproachRateITZ = 10.0f;     // +0x50  "TgtApproachRateITZ"
    float m_tgtApproachRateMaxITZ = 20.0f;  // +0x54  "TgtApproachRateMaxITZ"
    float m_maxMoveSpeed = 0.0f;            // +0x58  "MaxMoveSpeed"
    float m_maxMoveAccel = 20.0f;           // +0x5C  "MaxMoveAccel"
    float m_maxMoveAccelNoSpeedUp = 200.0f;  // +0x60
    float m_maxSrvMoveSpeed = 1.0f;         // +0x64  "MaxSrvMoveSpeed"
    float m_locoRallyMaxSpeed = 2.8f;       // +0x68  "LocoRallyMaxSpeed"
    float m_locoRallyMaxAccel = 10.0f;      // +0x6C  "LocoRallyMaxAccel"
    float m_locoRallyMaxCIDAccel = 10.0f;   // +0x70  "LocoRallyMaxCIDAccel"
    float m_locoServeMaxSpeed = 1.4f;       // +0x74  "LocoServeMaxSpeed"
    float m_locoServeMaxAccel = 1.5f;       // +0x78  "LocoServeMaxAccel"
    float m_tgtErrorRangeX = 0.1f;          // +0x7C  "TgtErrorRangeX"
    float m_tgtErrorRangeZ = 0.05f;         // +0x80  "TgtErrorRangeZ"
    float m_meterChargeDelta = 5.0f;        // +0x84  "MeterChargeDelta"
    float m_maxSpinChargeRate = 10.0f;      // +0x88  "MaxSpinChargeRate"
    float m_maxSpinChargeRateITZ = 50.0f;   // +0x8C  "MaxSpinChargeRateITZ"
    float m_maxSpinChargeRateMaxITZ = 100.0f;  // +0x90  "MaxSpinChargeRateMaxITZ"

    /** Revolutions per second of a spin at full strength; `direction` is a pongBallHitData::SPIN_*. @ 0x8220E1B0 */
    float GetRevolutions(uint32_t direction, int32_t swingType, bool isServe) const;

    ~gdPlyrLimits() override;                       // [0]  @ 0x8220E150
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220E3A0
    void AddValues() override;                 // [21] @ 0x8220E3E8
    const char* GetTypeName() const override;       // [22] @ 0x8220E328
};

/** How a skill changes in one zone of the paddle.  [vtable @ 0x820499DC, 0x2C bytes] */
struct powerZoneData : public rage::xmlNodeStruct {
    char* m_pZone = nullptr;                // +0x10  "PZone"
    float m_strength = 1.0f;                // +0x14  "Strength"
    float m_vertSpin = 1.0f;                // +0x18  "VertSpin"
    float m_sideSpin = 1.0f;                // +0x1C  "SideSpin"
    float m_accuracy = 1.0f;                // +0x20  "Accuracy"
    float m_spinDef = 1.0f;                 // +0x24  "SpinDef"
    float m_speedDef = 1.0f;                // +0x28  "SpeedDef"

    ~powerZoneData() override;                      // [0]  @ 0x8220D7F8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220D910
    void AddValues() override;                 // [21] @ 0x8220D958
    const char* GetTypeName() const override;       // [22] @ 0x8220D860
};

/** The zones of the paddle of a character.  [vtable @ 0x82049A44, 0x5C bytes] */
struct powerZoneAttr : public rage::xmlNodeStruct {
    static constexpr int kMaxZones = 19;

    powerZoneData* m_pZones[kMaxZones] = {};    // +0x10

    ~powerZoneAttr() override;                      // [0]  @ 0x8220D640
    void PostLoadChildren() override;               // [3]  @ 0x8220D798
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8220D750
    void AddValues() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x8220D6A0
};

/** Sounds of a character.  [vtable @ 0x8204BC2C, 0x2C bytes] */
struct gdAudData : public rage::xmlNodeStruct {
    char* m_pAudioName = nullptr;            // +0x10  "AudioName"
    char* m_pAudioSuffix = nullptr;          // +0x14  "AudioSuffix"
    char* m_pIntroMusic = nullptr;           // +0x18  "IntroMusic"
    int32_t m_paddleSound;                  // +0x1C  "PaddleSound", not initialised in the original
    int32_t m_characterId;                  // +0x20  "CharacterID", not initialised in the original
    bool m_bUseNewVO;                        // +0x24  "UseNewVO", not initialised in the original
    bool m_bDoUpperBodyFoley;                // +0x25  "DoUpperBodyFoley", not initialised in the original
    bool m_bDoLowerBodyFoley;                // +0x26  "DoLowerBodyFoley", not initialised in the original
    bool m_bHasFirstNameChant;               // +0x27  "HasFirstNameChant", not initialised in the original
    bool m_bHasCountryChant;                 // +0x28  "HasCountryChant", not initialised in the original
    bool m_bHasNewFans;                      // +0x29  "HasNewFans", not initialised in the original

    ~gdAudData() override;                          // [0]  @ 0x82217580
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82217690
    void AddValues() override;                 // [21] @ 0x822176D8
    const char* GetTypeName() const override;       // [22] @ 0x822175F8
};

/** Weights of the mood of a character.  [vtable @ 0x8203DE64, 0x24 bytes] */
struct gdCharEmoFactors : public rage::xmlNodeStruct {
    float m_scoreVal = 0.0f;                // +0x10  "ScoreVal"
    float m_rallyCount = 0.0f;              // +0x14  "RallyCount"
    float m_scoreDiff = 0.0f;               // +0x18  "ScoreDiff"
    float m_consScore = 0.0f;               // +0x1C  "ConsScore"
    float m_numTies = 0.0f;                 // +0x20  "NumTies"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D2D08
    void AddValues() override;                 // [21] @ 0x821D2DF8
    const char* GetTypeName() const override;       // [22] @ 0x821D2D50
};

/** How a character starts to sweat.  [vtable @ 0x8203DECC, 0x2C bytes] */
struct gdCharSweatFactors : public rage::xmlNodeStruct {
    float m_swingVal = 0.0f;                // +0x10  "SwingVal"
    float m_hiRallyMultiplier = 0.0f;       // +0x14  "HiRallyMultiplier"
    float m_itzVal = 0.0f;                  // +0x18  "ITZVal"
    float m_losingMultiplier = 0.0f;        // +0x1C  "LosingMultiplier"
    float m_endGameVal = 0.0f;              // +0x20  "EndGameVal"
    float m_fadeStartTime = 0.0f;           // +0x24  "FadeStartTime"
    float m_fadePeriod = 0.0f;              // +0x28  "FadePeriod"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D2EB8
    void AddValues() override;                 // [21] @ 0x821D2FB0
    const char* GetTypeName() const override;       // [22] @ 0x821D2F00
};

/** How much each event of a match adds to the intensity a character plays with.  [vtable @ 0x8203DDFC, 0xA0 bytes] */
struct gdCharIntensityFactors : public rage::xmlNodeStruct {
    float m_aceServe = 2.0f;                // +0x10  "AceServe"
    float m_pointWin = 3.0f;                // +0x14  "PointWin"
    float m_lungeRet = 1.0f;                // +0x18  "LungeRet"
    float m_lungeMiss = 1.0f;               // +0x1C  "LungeMiss"
    float m_rallyThresh = 1.0f;             // +0x20  "RallyThresh"
    float m_rallyThreshCount = 5.0f;        // +0x24  "RallyThreshCount"
    float m_rallyOffset = 1.0f;             // +0x28  "RallyOffset"
    float m_rallyOffsetCount = 3.0f;        // +0x2C  "RallyOffsetCount"
    float m_focusShotSucc = 1.0f;           // +0x30  "FocusShotSucc"
    float m_focusShotFail = -1.0f;          // +0x34  "FocusShotFail"
    float m_focusShotRetSuccess = 1.0f;     // +0x38  "FocusShotRetSuccess"
    float m_focusShotRetFail = 1.0f;        // +0x3C  "FocusShotRetFail"
    float m_edgeOfTable = 1.0f;             // +0x40  "EdgeOfTable"
    float m_edgeOfTableRet = 2.0f;          // +0x44  "EdgeOfTableRet"
    float m_edgeOfTableDist = 0.05f;        // +0x48  "EdgeOfTableDist"
    float m_hitNetRet = 2.0f;               // +0x4C  "HitNetRet"
    float m_hitNetNoRet = -2.0f;            // +0x50  "HitNetNoRet"
    float m_hitNetNoPlay = -1.0f;           // +0x54  "HitNetNoPlay"
    float m_extremeAngleShot = 1.0f;        // +0x58  "ExtremeAngleShot"
    float m_extremeAngleRet = 1.0f;         // +0x5C  "ExtremeAngleRet"
    float m_extremeAngleDegrees = 45.0f;    // +0x60  "ExtremeAngleDegrees"
    float m_doubleBounce = 1.0f;            // +0x64  "DoubleBounce"
    float m_farShot = 1.0f;                 // +0x68  "FarShot"
    float m_farShotDist = 8.5f;             // +0x6C  "FarShotDist"
    float m_serviceNet = 1.0f;              // +0x70  "ServiceNet"
    float m_deuce = 1.0f;                   // +0x74  "Deuce"
    float m_gamePoint = 1.0f;               // +0x78  "GamePoint"
    float m_slamShot = 2.0f;                // +0x7C  "SlamShot"
    float m_pointIntDecTime = 15.0f;        // +0x80  "PointIntDecTime"
    float m_pointIntDecAmount = 1.0f;       // +0x84  "PointIntDecAmount"
    float m_gameIntDecTime = 60.0f;         // +0x88  "GameIntDecTime"
    float m_gameIntDecAmount = 0.25f;       // +0x8C  "GameIntDecAmount"
    float m_npiMinInc = 0.6f;               // +0x90  "NPIMinInc"
    float m_npiMinIncVal = 1.0f;            // +0x94  "NPIMinIncVal"
    float m_npiMaxDec = 0.4f;               // +0x98  "NPIMaxDec"
    float m_npiMaxDecVal = -1.0f;           // +0x9C  "NPIMaxDecVal"

    ~gdCharIntensityFactors() override;             // [0]  @ 0x821D2500
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D2820
    void AddValues() override;                 // [21] @ 0x821D28E0
    const char* GetTypeName() const override;       // [22] @ 0x821D2868
};

/** How a character feels about an opponent.  [vtable @ 0x8203DD94, 0x18 bytes] */
struct gdCharPlayerBias : public rage::xmlNodeStruct {
    char* m_pOpponentName = nullptr;         // +0x10  "OpponentName"
    int32_t m_biasRating = 0;               // +0x14  "BiasRating"

    ~gdCharPlayerBias() override;                   // [0]  @ 0x821D2750
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D2670
    void AddValues() override;                 // [21] @ 0x821D27B8
    const char* GetTypeName() const override;       // [22] @ 0x821D26B8
};

/** A character.  [vtable @ 0x8203DA54, 0x68 bytes] */
struct gdCharData : public rage::xmlNodeStruct {
    /** Order of the bars in the menus. */
    enum MenuSkill { SKILL_SPIN, SKILL_SPEED, SKILL_POWER, SKILL_ACCURACY, SKILL_COUNT };

    int32_t m_tournamentLevel = -1;             // +0x10  positions in gdLevelDataManager
    char* m_pTournamentLevelName = nullptr;     // +0x14  "TournamentLevel"
    int32_t m_arenaLevel = -1;                  // +0x18  negative when the character has none
    char* m_pArenaLevelName = nullptr;          // +0x1C  "ArenaLevel"
    int32_t m_homeLevel = -1;                   // +0x20
    char* m_pHomeLevelName = nullptr;           // +0x24  "HomeLevel"
    gdPlyrAttr* m_pAttributes = nullptr;        // +0x28
    gdCrData* m_pCreature = nullptr;            // +0x2C
    powerZoneAttr* m_pPowerZones = nullptr;     // +0x30
    gdAudData* m_pAudio = nullptr;              // +0x34
    gdCharEmoFactors* m_pEmotion = nullptr;     // +0x38
    gdCharSweatFactors* m_pSweat = nullptr;     // +0x3C
    gdCharIntensityFactors* m_pIntensity = nullptr;     // +0x40
    uint32_t m_biasCount = 0;                   // +0x44
    gdCharPlayerBias** m_ppBiases = nullptr;    // +0x48  not freed
    int32_t m_menuSkills[SKILL_COUNT] = {};     // +0x4C  "UISpin", "UISpeed", "UIPower", "UIAccuracy", 0..100
    bool m_bIsBoss = false;                     // +0x5C  "IsBoss"
    int32_t m_modelVersions[2] = {};            // +0x60  for each level of detail, see asset_versions.hpp

    ~gdCharData() override;                         // [0]  @ 0x821D1988
    void PostLoadProperties() override;             // [2]  @ 0x821D1B18
    void PostLoadChildren() override;               // [3]  @ 0x821D1B58
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821D1940
    void AddValues() override;                 // [21] @ 0x821D19F8
    const char* GetTypeName() const override;       // [22] @ 0x821D1858

    /** Looks the levels up, which are read later. @ 0x821D1DC8 */
    void FindLevels();
};

/** All characters, object at *0x8271A2E4.  [vtable @ 0x8203DAB8] */
class gdCharDataMgr : public rage::datBase {
public:
    ~gdCharDataMgr() override;                      // [0]  @ 0x821D1EF0

    void AddNodeTypes();                            // @ 0x821D1F68
    void Load();                                    // @ 0x821D2288
    /** Position of a character, -1 for an unknown name. Every model name is accepted. @ 0x821D2458 */
    int32_t FindCharacter(const char* name) const;

    XmlTree m_tree;             // +0x04
    gdPlyrLimits* m_pLimits = nullptr;          // +0x14
    gdCharData** m_ppCharacters = nullptr;      // +0x18
    int32_t m_count = 0;                        // +0x1C
};

extern gdCharDataMgr* g_pCharDataMgr;           // @ 0x8271A2E4
