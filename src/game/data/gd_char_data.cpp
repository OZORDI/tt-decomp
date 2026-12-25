/**
 * gd_char_data.cpp — the characters and what the game knows about them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_char_data.hpp"

#include <cstring>

#include "gd_cr_data.hpp"
#include "gd_level_data.hpp"
#include "xml_node_types.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_hit_data.hpp"
#include "game/misc/asset_versions.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"

gdCharDataMgr* g_pCharDataMgr = nullptr;  // @ 0x8271A2E4

namespace {

enum : uint32_t {
    TYPE_POWER_ZONES = 0x825C5EA0,
    TYPE_CHAR_DATA = 0x825C76CC,
    TYPE_CR_DATA = 0x825C76D4,
    TYPE_PLAYER_ATTR = 0x825C5DF8,
    TYPE_PLAYER_LIMITS = 0x825C5DFC,
    TYPE_POWER_ZONE_DATA = 0x825C5EA4,
    TYPE_AUDIO_DATA = 0x825C5BE0,
    TYPE_CHAR_PLAYER_BIAS = 0x825C76BC,
    TYPE_CHAR_INTENSITY_FACTORS = 0x825C76C0,
    TYPE_CHAR_EMOTION_FACTORS = 0x825C76C4,
    TYPE_CHAR_SWEAT_FACTORS = 0x825C76C8,
};

const char kCharactersFile[] = "characters.xml";

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdPlyrAttr
// ─────────────────────────────────────────────────────────────────────────────

/** gdPlyrAttr::~gdPlyrAttr @ 0x8220DA58 */
gdPlyrAttr::~gdPlyrAttr() {}

/** gdPlyrAttr::IsType @ 0x8220DBE0 | size: 0x48 */
bool gdPlyrAttr::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_PLAYER_ATTR);
}

/** gdPlyrAttr::AddValues @ 0x8220DC28 | size: 0x428 */
void gdPlyrAttr::AddValues() {
    RegisterSerializedField(this, "TopSpin", &m_topSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BackSpin", &m_backSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Strength", &m_strength, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Sidespin", &m_sidespin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Accuracy", &m_accuracy, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinDefense", &m_spinDefense, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SideSpinDefense", &m_sideSpinDefense, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TopSpinITZ", &m_topSpinITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BackSpinITZ", &m_backSpinITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "StrengthITZ", &m_strengthITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SidespinITZ", &m_sidespinITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AccuracyITZ", &m_accuracyITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinDefenseITZ", &m_spinDefenseITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SideSpinDefenseITZ", &m_sideSpinDefenseITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TopSpinMaxITZ", &m_topSpinMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "BackSpinMaxITZ", &m_backSpinMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "StrengthMaxITZ", &m_strengthMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SidespinMaxITZ", &m_sidespinMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AccuracyMaxITZ", &m_accuracyMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinDefenseMaxITZ", &m_spinDefenseMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SideSpinDefenseMaxITZ", &m_sideSpinDefenseMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Speed", &m_speed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Serving", &m_serving, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Footwork", &m_footwork, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Momentum", &m_momentum, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallySpeed", &m_locoRallySpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallyAccel", &m_locoRallyAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallyCIDAccel", &m_locoRallyCIDAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoServeSpeed", &m_locoServeSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoServeAccel", &m_locoServeAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServeTopSpin", &m_serveTopSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServeBackSpin", &m_serveBackSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServeLeftSpin", &m_serveLeftSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServeRightSpin", &m_serveRightSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServeAccuracy", &m_serveAccuracy, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ApproachRate", &m_approachRate, &g_floatFieldType, 0);
}

/** gdPlyrAttr::GetTypeName @ 0x8220DAB8 | size: 0xC */
const char* gdPlyrAttr::GetTypeName() const {
    return "gdPlyrAttr";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdPlyrLimits
// ─────────────────────────────────────────────────────────────────────────────

/** gdPlyrLimits::~gdPlyrLimits @ 0x8220E150 */
gdPlyrLimits::~gdPlyrLimits() {}

/** gdPlyrLimits::IsType @ 0x8220E3A0 | size: 0x48 */
bool gdPlyrLimits::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_PLAYER_LIMITS);
}

/** gdPlyrLimits::AddValues @ 0x8220E3E8 | size: 0x3B8 */
void gdPlyrLimits::AddValues() {
    RegisterSerializedField(this, "MaxTopSpinRPS", &m_maxTopSpinRPS, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBackSpinRPS", &m_maxBackSpinRPS, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSideSpinRPS", &m_maxSideSpinRPS, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxTopSpinRPSITZ", &m_maxTopSpinRPSITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBackSpinRPSITZ", &m_maxBackSpinRPSITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSideSpinRPSITZ", &m_maxSideSpinRPSITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxTopSpinRPSMaxITZ", &m_maxTopSpinRPSMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBackSpinRPSMaxITZ", &m_maxBackSpinRPSMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSideSpinRPSMaxITZ", &m_maxSideSpinRPSMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxTopSpinRPSServe", &m_maxTopSpinRPSServe, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBackSpinRPSServe", &m_maxBackSpinRPSServe, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSideSpinRPSServe", &m_maxSideSpinRPSServe, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeTime", &m_maxSpinChargeTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeTimeITZ", &m_maxSpinChargeTimeITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeTimeMaxITZ", &m_maxSpinChargeTimeMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TgtApproachRate", &m_tgtApproachRate, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TgtApproachRateITZ", &m_tgtApproachRateITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TgtApproachRateMaxITZ", &m_tgtApproachRateMaxITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxMoveSpeed", &m_maxMoveSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxMoveAccel", &m_maxMoveAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSrvMoveSpeed", &m_maxSrvMoveSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallyMaxSpeed", &m_locoRallyMaxSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallyMaxAccel", &m_locoRallyMaxAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoRallyMaxCIDAccel", &m_locoRallyMaxCIDAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoServeMaxSpeed", &m_locoServeMaxSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LocoServeMaxAccel", &m_locoServeMaxAccel, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TgtErrorRangeX", &m_tgtErrorRangeX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TgtErrorRangeZ", &m_tgtErrorRangeZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MeterChargeDelta", &m_meterChargeDelta, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeRate", &m_maxSpinChargeRate, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeRateITZ", &m_maxSpinChargeRateITZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSpinChargeRateMaxITZ", &m_maxSpinChargeRateMaxITZ, &g_floatFieldType, 0);
}

/**
 * gdPlyrLimits::GetRevolutions @ 0x8220E1B0 | size: 0x174
 *
 * Swings with a partial and with a full meter share their values, and so do the two directions of
 * the spin along Y.
 */
float gdPlyrLimits::GetRevolutions(uint32_t direction, int32_t swingType, bool isServe) const {
    const bool isITZ = swingType == pongBallHitData::SWING_ITZ_PARTIAL || swingType == pongBallHitData::SWING_ITZ_FULL;
    const bool isMaxITZ = swingType == pongBallHitData::SWING_ITZ_MAX;
    switch (direction) {
    case pongBallHitData::SPIN_TOP:
        return isServe    ? m_maxTopSpinRPSServe
               : isMaxITZ ? m_maxTopSpinRPSMaxITZ
               : isITZ    ? m_maxTopSpinRPSITZ
                          : m_maxTopSpinRPS;
    case pongBallHitData::SPIN_BACK:
        return isServe    ? m_maxBackSpinRPSServe
               : isMaxITZ ? m_maxBackSpinRPSMaxITZ
               : isITZ    ? m_maxBackSpinRPSITZ
                          : m_maxBackSpinRPS;
    case pongBallHitData::SPIN_LEFT:
    case pongBallHitData::SPIN_RIGHT:
        return isServe    ? m_maxSideSpinRPSServe
               : isMaxITZ ? m_maxSideSpinRPSMaxITZ
               : isITZ    ? m_maxSideSpinRPSITZ
                          : m_maxSideSpinRPS;
    default:
        return m_maxTopSpinRPS;
    }
}

/** gdPlyrLimits::GetTypeName @ 0x8220E328 | size: 0xC */
const char* gdPlyrLimits::GetTypeName() const {
    return "gdPlyrLimits";
}

// ─────────────────────────────────────────────────────────────────────────────
// powerZoneData
// ─────────────────────────────────────────────────────────────────────────────

/** powerZoneData::~powerZoneData @ 0x8220D7F8 */
powerZoneData::~powerZoneData() {
    rage_free(m_pZone);
}

/** powerZoneData::IsType @ 0x8220D910 | size: 0x48 */
bool powerZoneData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_POWER_ZONE_DATA);
}

/** powerZoneData::AddValues @ 0x8220D958 | size: 0x100 */
void powerZoneData::AddValues() {
    RegisterSerializedField(this, "PZone", &m_pZone, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Strength", &m_strength, &g_floatFieldType, 0);
    RegisterSerializedField(this, "VertSpin", &m_vertSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SideSpin", &m_sideSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Accuracy", &m_accuracy, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinDef", &m_spinDef, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpeedDef", &m_speedDef, &g_floatFieldType, 0);
}

/** powerZoneData::GetTypeName @ 0x8220D860 | size: 0xC */
const char* powerZoneData::GetTypeName() const {
    return "powerZoneData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdAudData
// ─────────────────────────────────────────────────────────────────────────────

/** gdAudData::~gdAudData @ 0x82217580 */
gdAudData::~gdAudData() {
    rage_free(m_pIntroMusic);
    rage_free(m_pAudioSuffix);
    rage_free(m_pAudioName);
}

/** gdAudData::IsType @ 0x82217690 | size: 0x48 */
bool gdAudData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_AUDIO_DATA);
}

/** gdAudData::AddValues @ 0x822176D8 | size: 0x160 */
void gdAudData::AddValues() {
    RegisterSerializedField(this, "CharacterID", &m_characterId, &g_intFieldType, 0);
    RegisterSerializedField(this, "AudioName", &m_pAudioName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AudioSuffix", &m_pAudioSuffix, &g_stringFieldType, 0);
    RegisterSerializedField(this, "IntroMusic", &m_pIntroMusic, &g_stringFieldType, 0);
    RegisterSerializedField(this, "PaddleSound", &m_paddleSound, &g_intFieldType, 0);
    RegisterSerializedField(this, "UseNewVO", &m_bUseNewVO, &g_boolFieldType, 0);
    RegisterSerializedField(this, "DoUpperBodyFoley", &m_bDoUpperBodyFoley, &g_boolFieldType, 0);
    RegisterSerializedField(this, "DoLowerBodyFoley", &m_bDoLowerBodyFoley, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasFirstNameChant", &m_bHasFirstNameChant, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasCountryChant", &m_bHasCountryChant, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasNewFans", &m_bHasNewFans, &g_boolFieldType, 0);
}

/** gdAudData::GetTypeName @ 0x822175F8 | size: 0xC */
const char* gdAudData::GetTypeName() const {
    return "gdAudData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharEmoFactors
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharEmoFactors::IsType @ 0x821D2D08 | size: 0x48 */
bool gdCharEmoFactors::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CHAR_EMOTION_FACTORS);
}

/** gdCharEmoFactors::AddValues @ 0x821D2DF8 | size: 0xC0 */
void gdCharEmoFactors::AddValues() {
    RegisterSerializedField(this, "ScoreVal", &m_scoreVal, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RallyCount", &m_rallyCount, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ScoreDiff", &m_scoreDiff, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ConsScore", &m_consScore, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NumTies", &m_numTies, &g_floatFieldType, 0);
}

/** gdCharEmoFactors::GetTypeName @ 0x821D2D50 | size: 0xC */
const char* gdCharEmoFactors::GetTypeName() const {
    return "gdCharEmoFactors";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharSweatFactors
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharSweatFactors::IsType @ 0x821D2EB8 | size: 0x48 */
bool gdCharSweatFactors::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CHAR_SWEAT_FACTORS);
}

/** gdCharSweatFactors::AddValues @ 0x821D2FB0 | size: 0xF8 */
void gdCharSweatFactors::AddValues() {
    RegisterSerializedField(this, "SwingVal", &m_swingVal, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HiRallyMultiplier", &m_hiRallyMultiplier, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ITZVal", &m_itzVal, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LosingMultiplier", &m_losingMultiplier, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EndGameVal", &m_endGameVal, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FadeStartTime", &m_fadeStartTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FadePeriod", &m_fadePeriod, &g_floatFieldType, 0);
}

/** gdCharSweatFactors::GetTypeName @ 0x821D2F00 | size: 0xC */
const char* gdCharSweatFactors::GetTypeName() const {
    return "gdCharSweatFactors";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharIntensityFactors
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharIntensityFactors::~gdCharIntensityFactors @ 0x821D2500 */
gdCharIntensityFactors::~gdCharIntensityFactors() {}

/** gdCharIntensityFactors::IsType @ 0x821D2820 | size: 0x48 */
bool gdCharIntensityFactors::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CHAR_INTENSITY_FACTORS);
}

/** gdCharIntensityFactors::AddValues @ 0x821D28E0 | size: 0x428 */
void gdCharIntensityFactors::AddValues() {
    RegisterSerializedField(this, "AceServe", &m_aceServe, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PointWin", &m_pointWin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LungeRet", &m_lungeRet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LungeMiss", &m_lungeMiss, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RallyThresh", &m_rallyThresh, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RallyThreshCount", &m_rallyThreshCount, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RallyOffset", &m_rallyOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "RallyOffsetCount", &m_rallyOffsetCount, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FocusShotSucc", &m_focusShotSucc, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FocusShotFail", &m_focusShotFail, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FocusShotRetSuccess", &m_focusShotRetSuccess, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FocusShotRetFail", &m_focusShotRetFail, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EdgeOfTable", &m_edgeOfTable, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EdgeOfTableRet", &m_edgeOfTableRet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "EdgeOfTableDist", &m_edgeOfTableDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HitNetRet", &m_hitNetRet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HitNetNoRet", &m_hitNetNoRet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HitNetNoPlay", &m_hitNetNoPlay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ExtremeAngleShot", &m_extremeAngleShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ExtremeAngleRet", &m_extremeAngleRet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ExtremeAngleDegrees", &m_extremeAngleDegrees, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DoubleBounce", &m_doubleBounce, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FarShot", &m_farShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FarShotDist", &m_farShotDist, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ServiceNet", &m_serviceNet, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Deuce", &m_deuce, &g_floatFieldType, 0);
    RegisterSerializedField(this, "GamePoint", &m_gamePoint, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SlamShot", &m_slamShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PointIntDecTime", &m_pointIntDecTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PointIntDecAmount", &m_pointIntDecAmount, &g_floatFieldType, 0);
    RegisterSerializedField(this, "GameIntDecTime", &m_gameIntDecTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "GameIntDecAmount", &m_gameIntDecAmount, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NPIMinInc", &m_npiMinInc, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NPIMinIncVal", &m_npiMinIncVal, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NPIMaxDec", &m_npiMaxDec, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NPIMaxDecVal", &m_npiMaxDecVal, &g_floatFieldType, 0);
}

/** gdCharIntensityFactors::GetTypeName @ 0x821D2868 | size: 0xC */
const char* gdCharIntensityFactors::GetTypeName() const {
    return "gdCharIntensityFactors";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharPlayerBias
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharPlayerBias::~gdCharPlayerBias @ 0x821D2750 */
gdCharPlayerBias::~gdCharPlayerBias() {
    rage_free(m_pOpponentName);
}

/** gdCharPlayerBias::IsType @ 0x821D2670 | size: 0x48 */
bool gdCharPlayerBias::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CHAR_PLAYER_BIAS);
}

/** gdCharPlayerBias::AddValues @ 0x821D27B8 | size: 0x68 */
void gdCharPlayerBias::AddValues() {
    RegisterSerializedField(this, "OpponentName", &m_pOpponentName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "BiasRating", &m_biasRating, &g_intFieldType, 0);
}

/** gdCharPlayerBias::GetTypeName @ 0x821D26B8 | size: 0xC */
const char* gdCharPlayerBias::GetTypeName() const {
    return "gdCharPlayerBias";
}

// ─────────────────────────────────────────────────────────────────────────────
// powerZoneAttr
// ─────────────────────────────────────────────────────────────────────────────

/** powerZoneAttr::~powerZoneAttr @ 0x8220D640 */
powerZoneAttr::~powerZoneAttr() {}

/** powerZoneAttr::PostLoadChildren @ 0x8220D798 | size: 0x60. The number of zones is not checked. */
void powerZoneAttr::PostLoadChildren() {
    powerZoneData** zone = m_pZones;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_POWER_ZONE_DATA)) {
            *zone++ = static_cast<powerZoneData*>(child);
        }
    }
}

/** powerZoneAttr::IsType @ 0x8220D750 | size: 0x48 */
bool powerZoneAttr::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_POWER_ZONES);
}

/** powerZoneAttr::GetTypeName @ 0x8220D6A0 | size: 0xC */
const char* powerZoneAttr::GetTypeName() const {
    return "powerZoneAttr";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharData
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharData::~gdCharData @ 0x821D1988 */
gdCharData::~gdCharData() {
    rage_free(m_pHomeLevelName);
    rage_free(m_pArenaLevelName);
    rage_free(m_pTournamentLevelName);
}

/** gdCharData::IsType @ 0x821D1940 | size: 0x48 */
bool gdCharData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CHAR_DATA);
}

/** gdCharData::AddValues @ 0x821D19F8 | size: 0x120 */
void gdCharData::AddValues() {
    RegisterSerializedField(this, "TournamentLevel", &m_pTournamentLevelName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "ArenaLevel", &m_pArenaLevelName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "HomeLevel", &m_pHomeLevelName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "IsBoss", &m_bIsBoss, &g_boolFieldType, 0);
    RegisterSerializedField(this, "UISpin", &m_menuSkills[SKILL_SPIN], &g_intFieldType, 0);
    RegisterSerializedField(this, "UISpeed", &m_menuSkills[SKILL_SPEED], &g_intFieldType, 0);
    RegisterSerializedField(this, "UIPower", &m_menuSkills[SKILL_POWER], &g_intFieldType, 0);
    RegisterSerializedField(this, "UIAccuracy", &m_menuSkills[SKILL_ACCURACY], &g_intFieldType, 0);
}

/** gdCharData::GetTypeName @ 0x821D1858 | size: 0xC */
const char* gdCharData::GetTypeName() const {
    return "gdCharData";
}

/** gdCharData::PostLoadProperties @ 0x821D1B18 | size: 0x40 */
void gdCharData::PostLoadProperties() {
    for (int32_t& skill : m_menuSkills) {
        skill = skill < 0 ? 0 : skill > 100 ? 100 : skill;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** gdCharData::PostLoadChildren @ 0x821D1B58 | size: 0x270 */
void gdCharData::PostLoadChildren() {
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_PLAYER_ATTR)) {
            m_pAttributes = static_cast<gdPlyrAttr*>(child);
        } else if (child->IsType(TYPE_CR_DATA)) {
            m_pCreature = static_cast<gdCrData*>(child);
            for (int lod = 0; lod < 2; ++lod) {
                m_modelVersions[lod] = assetVersions_GetCharacterVersion(m_pCreature->m_modelNames[0][0], lod);
            }
        } else if (child->IsType(TYPE_POWER_ZONES)) {
            m_pPowerZones = static_cast<powerZoneAttr*>(child);
        } else if (child->IsType(TYPE_AUDIO_DATA)) {
            m_pAudio = static_cast<gdAudData*>(child);
        } else if (child->IsType(TYPE_CHAR_EMOTION_FACTORS)) {
            m_pEmotion = static_cast<gdCharEmoFactors*>(child);
        } else if (child->IsType(TYPE_CHAR_SWEAT_FACTORS)) {
            m_pSweat = static_cast<gdCharSweatFactors*>(child);
        } else if (child->IsType(TYPE_CHAR_INTENSITY_FACTORS)) {
            m_pIntensity = static_cast<gdCharIntensityFactors*>(child);
        } else if (child->IsType(TYPE_CHAR_PLAYER_BIAS)) {
            ++m_biasCount;
        }
    }

    m_ppBiases = new gdCharPlayerBias*[m_biasCount];
    int count = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_CHAR_PLAYER_BIAS)) {
            m_ppBiases[count++] = static_cast<gdCharPlayerBias*>(child);
        }
    }
}

/** gdCharData::FindLevels @ 0x821D1DC8 | size: 0x124 */
void gdCharData::FindLevels() {
    m_tournamentLevel = g_pLevelDataManager->FindLevel(m_pTournamentLevelName);
    m_arenaLevel = m_pArenaLevelName != nullptr ? g_pLevelDataManager->FindLevel(m_pArenaLevelName) : -1;
    m_homeLevel = m_pHomeLevelName != nullptr ? g_pLevelDataManager->FindLevel(m_pHomeLevelName) : -1;

    const char* const name = m_pCreature->m_modelNames[0][0];
    if (m_tournamentLevel == -1) {
        rage_DebugLog("tournament level not found for character %s: \"%s\"", name, m_pTournamentLevelName);
    }
    if (m_arenaLevel == -1 && m_pArenaLevelName != nullptr && m_pArenaLevelName[0] != '\0') {
        rage_DebugLog("arena level not found for character %s: \"%s\"", name, m_pArenaLevelName);
    }
    if (m_homeLevel == -1) {
        rage_DebugLog("Home level not found for character %s: \"%s\"", name, m_pHomeLevelName);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdCharDataMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdCharDataMgr::~gdCharDataMgr @ 0x821D1EF0 | size: 0x74 */
gdCharDataMgr::~gdCharDataMgr() {
    rage_free(m_ppCharacters);
}

/** gdCharDataMgr::AddNodeTypes @ 0x821D1F68 | size: 0x31C */
void gdCharDataMgr::AddNodeTypes() {
    m_tree.AddNodeType<gdCharData>("gdCharData");                               // creator @ 0x821D1868
    m_tree.AddNodeType<gdCrAttachmentData>("gdCrAttachmentData");               // creator @ 0x821D0648
    m_tree.AddNodeType<gdCrData>("gdCrData");                                   // creator @ 0x821D0AF0
    m_tree.AddNodeType<powerZoneAttr>("powerZoneAttr");                         // creator @ 0x8220D6B0
    m_tree.AddNodeType<powerZoneData>("powerZoneData");                         // creator @ 0x8220D870
    m_tree.AddNodeType<gdAudData>("gdAudData");                                 // creator @ 0x82217608
    m_tree.AddNodeType<gdPlyrAttr>("gdPlyrAttr");                               // creator @ 0x8220DAC8
    m_tree.AddNodeType<gdPlyrLimits>("gdPlyrLimits");                           // creator @ 0x8220E338, constructor @ 0x8220E050
    m_tree.AddNodeType<gdCharEmoFactors>("gdCharEmoFactors");                   // creator @ 0x821D2D60
    m_tree.AddNodeType<gdCharSweatFactors>("gdCharSweatFactors");               // creator @ 0x821D2F10
    m_tree.AddNodeType<gdCharIntensityFactors>("gdCharIntensityFactors");       // creator @ 0x821D2878, constructor @ 0x821D2560
    m_tree.AddNodeType<gdCharPlayerBias>("gdCharPlayerBias");                   // creator @ 0x821D26C8
}

/** gdCharDataMgr::Load @ 0x821D2288 | size: 0x1CC */
void gdCharDataMgr::Load() {
    gdCrData_InitFieldNames();
    fiAssetManager_PushFolder(&g_assetManager, "$/characters");
    m_tree.Load(kCharactersFile, 0, 1);
    --g_assetManager.m_folderDepth;

    xmlNode* const firstNode = m_tree.m_pRoot->m_pFirstChild;
    rage_free(m_ppCharacters);
    m_count = 0;
    m_pLimits = nullptr;
    for (xmlNode* node = firstNode; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_CHAR_DATA)) {
            ++m_count;
        }
    }

    m_ppCharacters = new gdCharData*[m_count];
    int count = 0;
    for (xmlNode* node = m_tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_CHAR_DATA)) {
            m_ppCharacters[count++] = static_cast<gdCharData*>(node);
        } else if (node->IsType(TYPE_PLAYER_LIMITS)) {
            m_pLimits = static_cast<gdPlyrLimits*>(node);
        }
    }

    for (int i = 0; i < m_count; ++i) {
        if (gdCrData* const creature = m_ppCharacters[i]->m_pCreature) {
            creature->LoadBlendTargets();
        }
    }
}

/** gdCharDataMgr::FindCharacter @ 0x821D2458 | size: 0xA8 */
int32_t gdCharDataMgr::FindCharacter(const char* name) const {
    for (int i = 0; i < m_count; ++i) {
        for (const auto& modelNames : m_ppCharacters[i]->m_pCreature->m_modelNames.m_names) {
            for (const char* modelName : modelNames) {
                if (strcmp(modelName, name) == 0) {
                    return i;
                }
            }
        }
    }
    return -1;
}
