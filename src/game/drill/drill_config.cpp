/**
 * drill_config.cpp — settings of the training drills, read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The checks in the OnFieldsLoaded functions only report: they change nothing,
 * and the report function does nothing in the shipped game.
 */
#include "game/drill/drill_config.hpp"

#include "rage/debug_log.h"
#include "rage/rage_allocator.h"

#include <cstdio>

extern int32_t g_tableTargetSetCount;   // @ 0x826063AC

namespace {

const float kMaxBallSpeed = 20.0f;      // @ 0x8202D128

bool IsDrillType(uint32_t typeId, uint32_t ownTypeId) {
    return typeId == TYPE_TRAINING_DRILL_DATA || IsTypeOrBase(typeId, ownTypeId);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdTrainingDrillData
// ─────────────────────────────────────────────────────────────────────────────

/** gdTrainingDrills::IsType @ 0x821DE200 | size: 0x48 */
bool gdTrainingDrills::IsType(uint32_t typeId) const {
    return typeId == TYPE_TRAINING_DRILLS || xmlDataNode::IsType(typeId);
}

/** gdTrainingDrills::GetTypeName @ 0x821DE248 | size: 0xC */
const char* gdTrainingDrills::GetTypeName() const {
    return "gdTrainingDrills";
}

/** gdTrainingDrillData::~gdTrainingDrillData @ 0x821DFD90 | size: 0x5C */
gdTrainingDrillData::~gdTrainingDrillData() {
    rage_free(m_pUnlockDrillName);
}

/** gdTrainingDrillData::PostLoadProperties @ 0x821DE5C8 | size: 0x2D0 */
void gdTrainingDrillData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();

    if (m_totalNumTries <= 0) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'TotalNumTries' must be positive");
    }
    if (m_minNumSuccesses < 0) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinNumSuccesses' cannot be negative");
    } else if (m_minNumSuccesses > m_totalNumTries) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinNumSuccesses' cannot be greater than 'TotalNumTries'");
    }

    if (m_minBallSpeed < 0.0f || m_minBallSpeed > kMaxBallSpeed) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinBallSpeed' must be in [0, %f]", kMaxBallSpeed);
    } else if (m_minBallSpeed > m_maxBallSpeed) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinBallSpeed' cannot be greater than 'MaxBallSpeed'");
    }
    if (m_maxBallSpeed < 0.0f || m_maxBallSpeed > kMaxBallSpeed) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MaxBallSpeed' must be in [0, %f]", kMaxBallSpeed);
    }

    if (m_minBallSpin < 0.0f || m_minBallSpin > 1.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinBallSpin' must be in [0, 1]");
    } else if (m_minBallSpin > m_maxBallSpin) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MinBallSpin' cannot be greater than 'MaxBallSpin'");
    }
    if (m_maxBallSpin < 0.0f || m_maxBallSpin > 1.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'MaxBallSpin' must be in [0, 1]");
    }

    if (m_kickPitchOffset < 0) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'KickPitchOffset' cannot be negative");
    } else if (m_kickPitchOffset > 31) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'KickPitchOffset' cannot be greater than %d", 31);
    }
    if (m_tableTargetSetId >= g_tableTargetSetCount) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'TableTargetSetID' is %d, "
                      "but it should not be greater than %d", m_tableTargetSetId, g_tableTargetSetCount - 1);
    }
    if (m_aimDelay < 0.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'AimDelay' cannot be negative");
    }
    if (m_postPointDelay < 0.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'PostPointDelay' cannot be negative");
    }
    if (m_numEasyShots < 0) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'NumEasyShots' cannot be negative");
    } else if (m_numEasyShots > m_totalNumTries) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'NumEasyShots' cannot be greater than 'TotalNumTries'");
    }
    if (m_probSameShot < 0.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'ProbSameShot' cannot be negative");
    } else if (m_probSameShot > 1.0f) {
        rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - 'ProbSameShot' cannot be greater than 1.0");
    }

    for (int i = 0; i < kRobotTargetCount; i++) {
        const drillTarget& target = m_robotTargets[i];
        char name[32];
        std::snprintf(name, sizeof(name), "RobotTarget%d", i);
        if (target.x < -1.0f || target.x > 1.0f || target.y < -1.0f || target.y > 1.0f) {
            rage_DebugLog("gdTrainingDrillData::PostLoadProperties() - '%s', (%f, %f), "
                          "is outside the allowed [-1.0f, 1.0f] range", name, target.x, target.y);
        }
    }
}

/** gdTrainingDrillData::IsType @ 0x821DE2D8 | size: 0x48 */
bool gdTrainingDrillData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_TRAINING_DRILL_DATA);
}

/** gdTrainingDrillData::GetTypeName @ 0x821DE320 | size: 0xC */
const char* gdTrainingDrillData::GetTypeName() const {
    return "gdTrainingDrillData";
}

/** gdTrainingDrillData::RegisterFields @ 0x821DE3C0 | size: 0x208 */
void gdTrainingDrillData::RegisterFields() {
    RegisterSerializedField(this, "TotalNumTries", &m_totalNumTries, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MinNumSuccesses", &m_minNumSuccesses, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MinBallSpeed", &m_minBallSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBallSpeed", &m_maxBallSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MinBallSpin", &m_minBallSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxBallSpin", &m_maxBallSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "KickPitchOffset", &m_kickPitchOffset, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "TableTargetSetID", &m_tableTargetSetId, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "EnableReticle", &m_enableReticle, &g_boolFieldType, 0);
    RegisterSerializedField(this, "AimDelay", &m_aimDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "PostPointDelay", &m_postPointDelay, &g_floatFieldType, 0);
    RegisterSerializedField(this, "NumEasyShots", &m_numEasyShots, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ProbSameShot", &m_probSameShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UnlockDrillName", &m_pUnlockDrillName, &g_stringFieldType, 0);
    for (int i = 0; i < kRobotTargetCount; i++) {
        char name[32];
        std::snprintf(name, sizeof(name), "RobotTarget%d", i);
        RegisterSerializedField(this, name, &m_robotTargets[i], &g_vec2FieldType, 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillMovementData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillMovementData::PostLoadProperties @ 0x821DEAC8 | size: 0x134 */
void gdDrillMovementData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();

    if (m_targetRadius <= 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'TargetRadius' must be positive");
    } else if (m_targetRadius > 0.8f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'TargetRadius' cannot be greater than 0.8");
    }
    if (m_detectRadius <= 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'DetectRadius' must be positive");
    } else if (m_detectRadius > m_targetRadius) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'DetectRadius' cannot be greater than 'TargetRadius'");
    }
    if (m_drillTime < 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'DrillTime' cannot be negative");
    }
    if (m_highestRankTime < 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'HighestRankTime' cannot be negative");
    } else if (m_highestRankTime > m_drillTime) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'HighestRankTime' cannot be greater than 'DrillTime'");
    }
    if (m_urgentTime < 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'UrgentTime' cannot be negative");
    } else if (m_urgentTime > m_drillTime) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'UrgentTime' cannot be greater than 'DrillTime'");
    }
    if (m_targetHitTime < 0.0f) {
        rage_DebugLog("gdDrillMovementData::PostLoadProperties() - 'TargetHitTime' cannot be negative");
    }
}

/** gdDrillMovementData::IsType @ 0x821DE898 | size: 0x58 */
bool gdDrillMovementData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_MOVEMENT_DATA);
}

/** gdDrillMovementData::GetTypeName @ 0x821DE8F0 | size: 0xC */
const char* gdDrillMovementData::GetTypeName() const {
    return "gdDrillMovementData";
}

/** gdDrillMovementData::RegisterFields @ 0x821DE9C8 | size: 0x100 */
void gdDrillMovementData::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "TargetRadius", &m_targetRadius, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DetectRadius", &m_detectRadius, &g_floatFieldType, 0);
    RegisterSerializedField(this, "VerticalOffset", &m_verticalOffset, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DrillTime", &m_drillTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "HighestRankTime", &m_highestRankTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UrgentTime", &m_urgentTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TargetHitTime", &m_targetHitTime, &g_floatFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillServeMeterData, gdDrillServingData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillServeDataBase::PostLoadProperties @ 0x821DEE20 | size: 0x50 */
void gdDrillServeDataBase::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();
    if (m_tryTime <= 0.0f) {
        rage_DebugLog("gdDrillServingData::PostLoadProperties() - 'TryTime' must be positive");
    }
}

/** gdDrillServeDataBase::RegisterFields @ 0x821DECE8 | size: 0x4C */
void gdDrillServeDataBase::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "TryTime", &m_tryTime, &g_floatFieldType, 0);
}

/** gdDrillServeMeterData::IsType @ 0x821DEC00 | size: 0x58 */
bool gdDrillServeMeterData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_SERVE_METER_DATA);
}

/** gdDrillServeMeterData::GetTypeName @ 0x821DEC58 | size: 0xC */
const char* gdDrillServeMeterData::GetTypeName() const {
    return "gdDrillServeMeterData";
}

/** gdDrillServingData::IsType @ 0x821DED38 | size: 0x58 */
bool gdDrillServingData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_SERVING_DATA);
}

/** gdDrillServingData::GetTypeName @ 0x821DED90 | size: 0xC */
const char* gdDrillServingData::GetTypeName() const {
    return "gdDrillServingData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillReturnData, gdDrillPlacementData, gdDrillSmashData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillReturnData::IsType @ 0x821DEE70 | size: 0x58 */
bool gdDrillReturnData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_RETURN_DATA);
}

/** gdDrillReturnData::GetTypeName @ 0x821DEEC8 | size: 0xC */
const char* gdDrillReturnData::GetTypeName() const {
    return "gdDrillReturnData";
}

/** gdDrillPlacementData::IsType @ 0x821DEF48 | size: 0x58 */
bool gdDrillPlacementData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_PLACEMENT_DATA);
}

/** gdDrillPlacementData::GetTypeName @ 0x821DEFA0 | size: 0xC */
const char* gdDrillPlacementData::GetTypeName() const {
    return "gdDrillPlacementData";
}

/** gdDrillSmashData::IsType @ 0x821DFCB8 | size: 0x58 */
bool gdDrillSmashData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_SMASH_DATA);
}

/** gdDrillSmashData::GetTypeName @ 0x821DFD10 | size: 0xC */
const char* gdDrillSmashData::GetTypeName() const {
    return "gdDrillSmashData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillSoftShotData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillSoftShotData::PostLoadProperties @ 0x821DF200 | size: 0x130 */
void gdDrillSoftShotData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();

    if (m_numSpinShots < 0) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'NumSpinShots' cannot be negative");
    } else if (m_numSpinShots > m_totalNumTries) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'NumSpinShots' cannot be greater than 'TotalNumTries'");
    }
    if (m_maxSameShotInARoll < 0) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSameShotInARoll' cannot be negative");
    } else if (m_maxSameShotInARoll > m_totalNumTries) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSameShotInARoll' cannot be greater than 'TotalNumTries'");
    }
    if (m_minPrimarySpin < 0.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MinPrimarySpin' cannot be negative");
    } else if (m_minPrimarySpin > 1.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MinPrimarySpin' cannot be greater than 1.0");
    }
    if (m_maxSecondaryTopBackSpin < 0.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSecondaryTopBackSpin' cannot be negative");
    } else if (m_maxSecondaryTopBackSpin > 1.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSecondaryTopBackSpin' cannot be greater than 1.0");
    }
    if (m_maxSecondaryLeftRightSpin < 0.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSecondaryLeftRightSpin' cannot be negative");
    } else if (m_maxSecondaryLeftRightSpin > 1.0f) {
        rage_DebugLog("gdDrillSoftShotData::PostLoadProperties() - 'MaxSecondaryLeftRightSpin' cannot be greater than 1.0");
    }
}

/** gdDrillSoftShotData::IsType @ 0x821DF020 | size: 0x58 */
bool gdDrillSoftShotData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_SOFT_SHOT_DATA);
}

/** gdDrillSoftShotData::GetTypeName @ 0x821DF078 | size: 0xC */
const char* gdDrillSoftShotData::GetTypeName() const {
    return "gdDrillSoftShotData";
}

/** gdDrillSoftShotData::RegisterFields @ 0x821DF130 | size: 0xD0 */
void gdDrillSoftShotData::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "NumSpinShots", &m_numSpinShots, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MaxSameShotInARoll", &m_maxSameShotInARoll, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "MinPrimarySpin", &m_minPrimarySpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSecondaryTopBackSpin", &m_maxSecondaryTopBackSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSecondaryLeftRightSpin", &m_maxSecondaryLeftRightSpin, &g_floatFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillChargingData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillChargingData::PostLoadProperties @ 0x821DF520 | size: 0xF0 */
void gdDrillChargingData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();

    if (m_drillTime < 0.0f) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'DrillTime' cannot be negative");
    }
    if (m_chargePerFrame <= 0.0f) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'ChargePerFrame' must be positive");
    }
    if (m_minNumFullCharges < 0) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'MinNumFullCharges' cannot be negative");
    }
    if (m_hiRankNumFullCharges < 0) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'HiRankNumFullCharges' cannot be negative");
    } else if (m_hiRankNumFullCharges < m_minNumFullCharges) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'HiRankNumFullCharges' cannot be less than 'MinNumFullCharges'");
    }
    if (m_urgentTime < 0.0f) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'UrgentTime' cannot be negative");
    } else if (m_urgentTime > m_drillTime) {
        rage_DebugLog("gdDrillChargingData::PostLoadProperties() - 'UrgentTime' cannot be greater than 'DrillTime'");
    }
}

/** gdDrillChargingData::IsType @ 0x821DF330 | size: 0x58 */
bool gdDrillChargingData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_CHARGING_DATA);
}

/** gdDrillChargingData::GetTypeName @ 0x821DF388 | size: 0xC */
const char* gdDrillChargingData::GetTypeName() const {
    return "gdDrillChargingData";
}

/** gdDrillChargingData::RegisterFields @ 0x821DF448 | size: 0xD8 */
void gdDrillChargingData::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "DrillTime", &m_drillTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ChargePerFrame", &m_chargePerFrame, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MinNumFullCharges", &m_minNumFullCharges, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "HiRankNumFullCharges", &m_hiRankNumFullCharges, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "UrgentTime", &m_urgentTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ChargeValCarriesOver", &m_chargeValCarriesOver, &g_boolFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillSpinData, gdDrillFocusShotData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillSpinDataBase::RegisterFields @ 0x821DF898 | size: 0x74 */
void gdDrillSpinDataBase::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "MinSpin", &m_minSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ProbSameSpin", &m_probSameSpin, &g_floatFieldType, 0);
}

/** gdDrillSpinData::PostLoadProperties @ 0x821DF700 | size: 0xA4 */
void gdDrillSpinData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();
    if (m_minSpin < 0.0f) {
        rage_DebugLog("gdDrillSpinData::PostLoadProperties() - 'MinSpin' cannot be negative");
    } else if (m_minSpin > 1.0f) {
        rage_DebugLog("gdDrillSpinData::PostLoadProperties() - 'MinSpin' cannot be greater than 1.0");
    }
    if (m_probSameSpin < 0.0f) {
        rage_DebugLog("gdDrillSpinData::PostLoadProperties() - 'ProbSameSpin' cannot be negative");
    } else if (m_probSameSpin > 1.0f) {
        rage_DebugLog("gdDrillSpinData::PostLoadProperties() - 'ProbSameSpin' cannot be greater than 1.0");
    }
}

/** gdDrillFocusShotData::PostLoadProperties @ 0x821DF910 | size: 0xA4 */
void gdDrillFocusShotData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();
    if (m_minSpin < 0.0f) {
        rage_DebugLog("gdDrillFocusShotData::PostLoadProperties() - 'MinSpin' cannot be negative");
    } else if (m_minSpin > 1.0f) {
        rage_DebugLog("gdDrillFocusShotData::PostLoadProperties() - 'MinSpin' cannot be greater than 1.0");
    }
    if (m_probSameSpin < 0.0f) {
        rage_DebugLog("gdDrillFocusShotData::PostLoadProperties() - 'ProbSameSpin' cannot be negative");
    } else if (m_probSameSpin > 1.0f) {
        rage_DebugLog("gdDrillFocusShotData::PostLoadProperties() - 'ProbSameSpin' cannot be greater than 1.0");
    }
}

/** gdDrillSpinData::IsType @ 0x821DF610 | size: 0x58 */
bool gdDrillSpinData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_SPIN_DATA);
}

/** gdDrillSpinData::GetTypeName @ 0x821DF668 | size: 0xC */
const char* gdDrillSpinData::GetTypeName() const {
    return "gdDrillSpinData";
}

/** gdDrillFocusShotData::IsType @ 0x821DF7A8 | size: 0x58 */
bool gdDrillFocusShotData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_FOCUS_SHOT_DATA);
}

/** gdDrillFocusShotData::GetTypeName @ 0x821DF800 | size: 0xC */
const char* gdDrillFocusShotData::GetTypeName() const {
    return "gdDrillFocusShotData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDrillCounterSpinData
// ─────────────────────────────────────────────────────────────────────────────

/** gdDrillCounterSpinData::PostLoadProperties @ 0x821DFB90 | size: 0x128 */
void gdDrillCounterSpinData::PostLoadProperties() {
    gdTrainingDrillData::PostLoadProperties();
    if (m_minSpin < 0.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MinSpin' cannot be negative");
    } else if (m_minSpin > 1.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MinSpin' cannot be greater than 1.0");
    }
    if (m_probSameSpin < 0.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'ProbSameSpin' cannot be negative");
    } else if (m_probSameSpin > 1.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'ProbSameSpin' cannot be greater than 1.0");
    }
    if (m_minPrimarySpin < 0.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MinPrimarySpin' cannot be negative");
    } else if (m_minPrimarySpin > 1.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MinPrimarySpin' cannot be greater than 1.0");
    }
    if (m_maxSecondaryTopBackSpin < 0.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MaxSecondaryTopBackSpin' cannot be negative");
    } else if (m_maxSecondaryTopBackSpin > 1.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MaxSecondaryTopBackSpin' cannot be greater than 1.0");
    }
    if (m_maxSecondaryLeftRightSpin < 0.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MaxSecondaryLeftRightSpin' cannot be negative");
    } else if (m_maxSecondaryLeftRightSpin > 1.0f) {
        rage_DebugLog("gdDrillCounterSpinData::PostLoadProperties() - 'MaxSecondaryLeftRightSpin' cannot be greater than 1.0");
    }
}

/** gdDrillCounterSpinData::IsType @ 0x821DF9B8 | size: 0x58 */
bool gdDrillCounterSpinData::IsType(uint32_t typeId) const {
    return IsDrillType(typeId, TYPE_DRILL_COUNTER_SPIN_DATA);
}

/** gdDrillCounterSpinData::GetTypeName @ 0x821DFA10 | size: 0xC */
const char* gdDrillCounterSpinData::GetTypeName() const {
    return "gdDrillCounterSpinData";
}

/** gdDrillCounterSpinData::RegisterFields @ 0x821DFAC8 | size: 0xC8 */
void gdDrillCounterSpinData::RegisterFields() {
    gdTrainingDrillData::RegisterFields();
    RegisterSerializedField(this, "MinSpin", &m_minSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ProbSameSpin", &m_probSameSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MinPrimarySpin", &m_minPrimarySpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSecondaryTopBackSpin", &m_maxSecondaryTopBackSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxSecondaryLeftRightSpin", &m_maxSecondaryLeftRightSpin, &g_floatFieldType, 0);
}
