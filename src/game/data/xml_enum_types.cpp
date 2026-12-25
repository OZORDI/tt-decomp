/**
 * xml_enum_types.cpp — XML fields whose value is one of a list of names
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "xml_enum_types.hpp"
#include "anim/pcr_serve_blender.hpp"
#include "anim/pcr_swing.hpp"
#include "game/ball/pong_ball_hit_data.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "game/data/gd_blend_targets.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/data/gd_stats_data.hpp"
#include "game/data/gd_unlock_conditions.hpp"
#include "game/data/gd_unlock_group.hpp"
#include "game/drill/training_tips.hpp"
#include "game/match/pong_ui_data.hpp"
#include "ui/movies.hpp"
#include "rage/rage_string.h"

#include <cstddef>
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
// xmlNodeStructEnumIncremental
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x82227B88 | size: 0x1C */
bool xmlNodeStructEnumIncremental::Load(void* field, const char* text) const {
    return Parse(text, static_cast<int32_t*>(field));
}

/** @ 0x82227BA8 | size: 0x4C */
void xmlNodeStructEnumIncremental::Save(char* text, const void* field) const {
    rage_snprintf(text, 0x100, GetValueName(*static_cast<const int32_t*>(field)));
}

/** @ 0x82227BF8 | size: 0xD4 — an unknown name leaves *value as it was. */
bool xmlNodeStructEnumIncremental::Parse(const char* text, int32_t* value) const {
    for (int i = 0; i < GetNameCount(); ++i) {
        if (strcmp(text, GetValueName(i)) == 0) {
            *value = GetFirstValue() + i;
            return true;
        }
    }
    return false;
}

/** @ 0x82227CD0 | size: 0x50 */
const char* xmlNodeStructEnumIncremental::GetValueName(int32_t value) const {
    const int first = GetFirstValue();
    return GetNames()[value - first];
}

// ─────────────────────────────────────────────────────────────────────────────
// The enumerations
// ─────────────────────────────────────────────────────────────────────────────

const pcrActivationCategory::xmlNodeStructCategory g_categoryFieldType;     // @ 0x825C9FEC

/** Names @ 0x825C9CD0 */
static const char* const kCategoryNames[] = {
    "Undefined", "AlwaysActive", "Normal", "NormalNear", "NormalFar", "ExtendedLeft", "ExtendedRight",
    "DefensiveNear", "DefensiveFar", "Forward", "DefensiveLeft", "DefensiveRight", "ProtectiveLeft",
    "ProtectiveRight",
};

/** pcrActivationCategory::xmlNodeStructCategory::GetNames @ 0x820D4F78 | size: 0xC */
const char* const* pcrActivationCategory::xmlNodeStructCategory::GetNames() const {
    static_assert(sizeof(kCategoryNames) / sizeof(kCategoryNames[0]) == kCount, "wrong number of names");
    return kCategoryNames;
}

const pcrServeData::xmlNodeStructServeType g_serveTypeFieldType;     // @ 0x825C9FF0

/** Names @ 0x825C9C68 */
static const char* const kServeTypeNames[] = {
    "Forehand", "Backhand",
};

/** pcrServeData::xmlNodeStructServeType::GetNames @ 0x820DD8F0 | size: 0xC */
const char* const* pcrServeData::xmlNodeStructServeType::GetNames() const {
    static_assert(sizeof(kServeTypeNames) / sizeof(kServeTypeNames[0]) == kCount, "wrong number of names");
    return kServeTypeNames;
}

const LocomotionController::xmlNodeStructEntryPose g_entryPoseFieldType;     // @ 0x825CA008

/** Names @ 0x825C9B90 */
static const char* const kEntryPoseNames[] = {
    "normal", "high", "fh", "bh",
};

/** LocomotionController::xmlNodeStructEntryPose::GetNames @ 0x820DF128 | size: 0xC */
const char* const* LocomotionController::xmlNodeStructEntryPose::GetNames() const {
    static_assert(sizeof(kEntryPoseNames) / sizeof(kEntryPoseNames[0]) == kCount, "wrong number of names");
    return kEntryPoseNames;
}

const pcrSwingSet::xmlNodeStructSpecialty g_specialtyFieldType;     // @ 0x825CA00C

/** Names @ 0x825C9AB0 */
static const char* const kSpecialtyNames[] = {
    "None", "TopspinOnly", "BackspinOnly", "SidespinOnly",
};

/** pcrSwingSet::xmlNodeStructSpecialty::GetNames @ 0x820EB200 | size: 0xC */
const char* const* pcrSwingSet::xmlNodeStructSpecialty::GetNames() const {
    static_assert(sizeof(kSpecialtyNames) / sizeof(kSpecialtyNames[0]) == kCount, "wrong number of names");
    return kSpecialtyNames;
}

const pcrSwingAbortData::xmlNodeStructApproxHitZone g_approxHitZoneFieldType;     // @ 0x825CA010

/** Names @ 0x825C9A94 */
static const char* const kApproxHitZoneNames[] = {
    "Forehand", "AutoMoveForehand", "MidAutoMoveForehand", "Backhand", "AutoMoveBackhand",
    "MidAutoMoveBackhand",
};

/** pcrSwingAbortData::xmlNodeStructApproxHitZone::GetNames @ 0x820EB618 | size: 0xC */
const char* const* pcrSwingAbortData::xmlNodeStructApproxHitZone::GetNames() const {
    static_assert(sizeof(kApproxHitZoneNames) / sizeof(kApproxHitZoneNames[0]) == kCount, "wrong number of names");
    return kApproxHitZoneNames;
}

const gdBlendTargetName::xmlNodeStructBlendFcnType g_blendFunctionFieldType;     // @ 0x825CB3D4

/** Names @ 0x825C76A4 */
static const char* const kBlendFcnTypeNames[] = {
    "AVERAGE",
};

/** gdBlendTargetName::xmlNodeStructBlendFcnType::GetNames @ 0x821D45C8 | size: 0xC */
const char* const* gdBlendTargetName::xmlNodeStructBlendFcnType::GetNames() const {
    static_assert(sizeof(kBlendFcnTypeNames) / sizeof(kBlendFcnTypeNames[0]) == kCount, "wrong number of names");
    return kBlendFcnTypeNames;
}

const gdBTgtBoneName::xmlNodeStructInterpFcnType g_interpFunctionFieldType;     // @ 0x825CB3D8

/** Names @ 0x825C76AC */
static const char* const kInterpFcnTypeNames[] = {
    "LINEAR",
};

/** gdBTgtBoneName::xmlNodeStructInterpFcnType::GetNames @ 0x821D45D8 | size: 0xC */
const char* const* gdBTgtBoneName::xmlNodeStructInterpFcnType::GetNames() const {
    static_assert(sizeof(kInterpFcnTypeNames) / sizeof(kInterpFcnTypeNames[0]) == kCount, "wrong number of names");
    return kInterpFcnTypeNames;
}

const gdBTgtBoneName::xmlNodeStructAvgFcnType g_averageFunctionFieldType;     // @ 0x825CB3DC

/** Names @ 0x825C76B0 */
static const char* const kAvgFcnTypeNames[] = {
    "AVERAGE",
};

/** gdBTgtBoneName::xmlNodeStructAvgFcnType::GetNames @ 0x821D45E8 | size: 0xC */
const char* const* gdBTgtBoneName::xmlNodeStructAvgFcnType::GetNames() const {
    static_assert(sizeof(kAvgFcnTypeNames) / sizeof(kAvgFcnTypeNames[0]) == kCount, "wrong number of names");
    return kAvgFcnTypeNames;
}

const pongBallHitData::xmlNodeStructHitZone g_hitZoneFieldType;     // @ 0x825CB3E0

/** Names @ 0x825C7620 */
static const char* const kHitZoneNames[] = {
    "Push", "FH", "FH_Lunge", "FH_LungeFar", "FH_Slam", "FH_Scoop", "FH_OTT", "FH_SOT", "FH_JIT", "BH",
    "BH_Lunge", "BH_LungeFar", "BH_Slam", "BH_Scoop", "BH_OTT", "BH_SOT", "BH_JIT", "SoftPush", "SoftMid",
};

/** pongBallHitData::xmlNodeStructHitZone::GetNames @ 0x821D6930 | size: 0xC */
const char* const* pongBallHitData::xmlNodeStructHitZone::GetNames() const {
    static_assert(sizeof(kHitZoneNames) / sizeof(kHitZoneNames[0]) == kCount, "wrong number of names");
    return kHitZoneNames;
}

const pongBallHitData::xmlNodeStructSwingType g_swingTypeFieldType;     // @ 0x825CB3E4

/** Names @ 0x825C766C */
static const char* const kSwingTypeNames[] = {
    "None", "Serve", "SoftServe", "Soft", "Block", "Normal", "Special", "Slam", "ITZSlam", "ITZ_Partial",
    "ITZ_Full", "ITZ_Max",
};

/** pongBallHitData::xmlNodeStructSwingType::GetNames @ 0x821D6948 | size: 0xC */
const char* const* pongBallHitData::xmlNodeStructSwingType::GetNames() const {
    static_assert(sizeof(kSwingTypeNames) / sizeof(kSwingTypeNames[0]) == kCount, "wrong number of names");
    return kSwingTypeNames;
}

const hitTipData::xmlNodeStructGroupType g_hitTipFieldType;     // @ 0x825CB5B4

/** Names @ 0x825C5F28 */
static const char* const kHitTipTypeNames[] = {
    "LATE_SWING", "NO_SPIN", "BAD_POSITION", "SIDESPIN_BAD_POSITION", "CHARGES_BUT_MISSES",
    "NOT_MOVING_TABLE_TARGET",
};

/** hitTipData::xmlNodeStructGroupType::GetNames @ 0x821F2148 | size: 0xC */
const char* const* hitTipData::xmlNodeStructGroupType::GetNames() const {
    static_assert(sizeof(kHitTipTypeNames) / sizeof(kHitTipTypeNames[0]) == kCount, "wrong number of names");
    return kHitTipTypeNames;
}

const serveTipData::xmlNodeStructGroupType g_serveTipFieldType;     // @ 0x825CB5B8

/** Names @ 0x825C5F40 */
static const char* const kServeTipTypeNames[] = {
    "DID_NOT_CLEAR_NET",
};

/** serveTipData::xmlNodeStructGroupType::GetNames @ 0x821F2170 | size: 0xC */
const char* const* serveTipData::xmlNodeStructGroupType::GetNames() const {
    static_assert(sizeof(kServeTipTypeNames) / sizeof(kServeTipTypeNames[0]) == kCount, "wrong number of names");
    return kServeTipTypeNames;
}

const gdPropData::xmlNodeStructPropType g_propTypeFieldType;     // @ 0x825CB5BC

/** Names @ 0x825C5DDC */
static const char* const kPropTypeNames[] = {
    "PADDLE", "BALL",
};

/** gdPropData::xmlNodeStructPropType::GetNames @ 0x82211300 | size: 0xC */
const char* const* gdPropData::xmlNodeStructPropType::GetNames() const {
    static_assert(sizeof(kPropTypeNames) / sizeof(kPropTypeNames[0]) == kCount, "wrong number of names");
    return kPropTypeNames;
}

const gdCamData::xmlNodeStructCamType g_camTypeFieldType;     // @ 0x825CB660

/** Names @ 0x825C5B58 */
static const char* const kCamTypeNames[] = {
    "CAM_SWING", "CAM_SIDE", "CAM_LOOKATLERP", "CAM_LOOKATLERP_POSZ", "CAM_LOOKATLERP_NEGZ",
    "CAM_LOOKATLERP_BALL", "CAM_LOOKATELLIPSE", "CAM_LOOKATELLIPSE_POSZ", "CAM_LOOKATELLIPSE_NEGZ",
    "CAM_LOOKATELLIPSE_BALL", "CAM_LOOKATTARGET_ELLIPSE", "CAM_LOOKATTARGET_ELLIPSE_POSZ",
    "CAM_LOOKATTARGET_ELLIPSE_NEGZ", "CAM_LOOKATTARGET_ELLIPSE_BALL", "CAM_ANIMATED",
    "CAM_ANIMATED_BALL_TRACKER", "CAM_ANIMATED_POSZ_TRACKER", "CAM_ANIMATED_NEGZ_TRACKER", "CAM_REPLAY",
};

/** gdCamData::xmlNodeStructCamType::GetNames @ 0x82217838 | size: 0xC */
const char* const* gdCamData::xmlNodeStructCamType::GetNames() const {
    static_assert(sizeof(kCamTypeNames) / sizeof(kCamTypeNames[0]) == kCount, "wrong number of names");
    return kCamTypeNames;
}

const gdCamData::xmlNodeStructSubCamType g_subCamTypeFieldType;     // @ 0x825CB664

/** Names @ 0x825C5BA4 */
static const char* const kSubCamTypeNames[] = {
    "SUBCAMTYPE_FOCUSSHOT_1", "SUBCAMTYPE_LUNGE_1", "SUBCAMTYPE_MINIEMOTE", "SUBCAMTYPE_MISS_FAR",
    "SUBCAMTYPE_MISS_NEAR", "SUBCAMTYPE_NETGLANCE", "SUBCAMTYPE_NETSTOP_CENTER", "SUBCAMTYPE_NETSTOP_SIDE",
    "SUBCAMTYPE_OUT_CENTER", "SUBCAMTYPE_OUT_SIDE", "SUBCAMTYPE_SERVE", "SUBCAMTYPE_SERVEREADY",
    "SUBCAMTYPE_TABLEEDGE_CENTER", "SUBCAMTYPE_TABLEEDGE_SIDE",
};

/** gdCamData::xmlNodeStructSubCamType::GetNames @ 0x82217848 | size: 0xC */
const char* const* gdCamData::xmlNodeStructSubCamType::GetNames() const {
    static_assert(sizeof(kSubCamTypeNames) / sizeof(kSubCamTypeNames[0]) == kCount, "wrong number of names");
    return kSubCamTypeNames;
}

const listItemData::xmlNodeStructColType g_colTypeFieldType;     // @ 0x825CB668

/** Names @ 0x825C47EC */
static const char* const kColTypeNames[] = {
    "NORMAL", "HEADING", "SUBHEADING", "INACTIVE",
};

/** listItemData::xmlNodeStructColType::GetNames @ 0x82218298 | size: 0xC */
const char* const* listItemData::xmlNodeStructColType::GetNames() const {
    static_assert(sizeof(kColTypeNames) / sizeof(kColTypeNames[0]) == kCount, "wrong number of names");
    return kColTypeNames;
}

const gdUnlockConditionSettingsData::xmlNodeStructDifficulty g_difficultyFieldType;     // @ 0x825CB66C

/** Names @ 0x825C5A6C */
static const char* const kDifficultyNames[] = {
    "EASY", "MEDIUM", "HARD", "ALLSTAR",
};

/** gdUnlockConditionSettingsData::xmlNodeStructDifficulty::GetNames @ 0x82219440 | size: 0xC */
const char* const* gdUnlockConditionSettingsData::xmlNodeStructDifficulty::GetNames() const {
    static_assert(sizeof(kDifficultyNames) / sizeof(kDifficultyNames[0]) == kCount, "wrong number of names");
    return kDifficultyNames;
}

const gdUnlockConditionSettingsData::xmlNodeStructGameType g_gameTypeFieldType;     // @ 0x825CB670

/** Names @ 0x825C5A7C */
static const char* const kGameTypeNames[] = {
    "DEMO", "EXHIBITION_1P", "EXHIBITION_2P", "TOURNAMENT_1P", "NET_EXHIBITION", "NET_TOURNAMENT",
};

/** gdUnlockConditionSettingsData::xmlNodeStructGameType::GetNames @ 0x82219450 | size: 0xC */
const char* const* gdUnlockConditionSettingsData::xmlNodeStructGameType::GetNames() const {
    static_assert(sizeof(kGameTypeNames) / sizeof(kGameTypeNames[0]) == kCount, "wrong number of names");
    return kGameTypeNames;
}

const gdUnlockConditionSettingsData::xmlNodeStructPointsPerGame g_pointsPerGameFieldType;     // @ 0x825CB674

/** Names @ 0x825C5A94 */
static const char* const kPointsPerGameNames[] = {
    "POINTS_5_PER_GAME", "POINTS_7_PER_GAME", "POINTS_11_PER_GAME", "POINTS_21_PER_GAME",
};

/** gdUnlockConditionSettingsData::xmlNodeStructPointsPerGame::GetNames @ 0x82219460 | size: 0xC */
const char* const* gdUnlockConditionSettingsData::xmlNodeStructPointsPerGame::GetNames() const {
    static_assert(sizeof(kPointsPerGameNames) / sizeof(kPointsPerGameNames[0]) == kCount, "wrong number of names");
    return kPointsPerGameNames;
}

const gdUnlockConditionSettingsData::xmlNodeStructGamesPerMatch g_gamesPerMatchFieldType;     // @ 0x825CB678

/** Names @ 0x825C5AA4 */
static const char* const kGamesPerMatchNames[] = {
    "GAMES_1_OUT_OF_1", "GAMES_2_OUT_OF_3", "GAMES_3_OUT_OF_5",
};

/** gdUnlockConditionSettingsData::xmlNodeStructGamesPerMatch::GetNames @ 0x82219470 | size: 0xC */
const char* const* gdUnlockConditionSettingsData::xmlNodeStructGamesPerMatch::GetNames() const {
    static_assert(sizeof(kGamesPerMatchNames) / sizeof(kGamesPerMatchNames[0]) == kCount, "wrong number of names");
    return kGamesPerMatchNames;
}

const gdUnlockConditionFinalHitData::xmlNodeStructSpinType g_spinTypeFieldType;     // @ 0x825CB67C

/** Names @ 0x825C760C */
static const char* const kSpinTypeNames[] = {
    "TOP", "BACK", "LEFT", "RIGHT",
};

/** gdUnlockConditionFinalHitData::xmlNodeStructSpinType::GetNames @ 0x82219480 | size: 0xC */
const char* const* gdUnlockConditionFinalHitData::xmlNodeStructSpinType::GetNames() const {
    static_assert(sizeof(kSpinTypeNames) / sizeof(kSpinTypeNames[0]) == kCount, "wrong number of names");
    return kSpinTypeNames;
}

const gdUnlockConditionFinalHitData::xmlNodeStructHitType g_hitTypeFieldType;     // @ 0x825CB680

/** Names @ 0x825C5AC4 */
static const char* const kHitTypeNames[] = {
    "PUSH", "FOREHAND", "BACKHAND", "LUNGE", "SLAM", "SCOOP", "OTT", "SOT", "JIT",
};

/** gdUnlockConditionFinalHitData::xmlNodeStructHitType::GetNames @ 0x82219490 | size: 0xC */
const char* const* gdUnlockConditionFinalHitData::xmlNodeStructHitType::GetNames() const {
    static_assert(sizeof(kHitTypeNames) / sizeof(kHitTypeNames[0]) == kCount, "wrong number of names");
    return kHitTypeNames;
}

const gdUnlockConditionFinalHitData::xmlNodeStructSwingType g_unlockSwingTypeFieldType;     // @ 0x825CB684

/** Names @ 0x825C5AE8 */
static const char* const kUnlockSwingTypeNames[] = {
    "SOFT", "ITZ",
};

/** gdUnlockConditionFinalHitData::xmlNodeStructSwingType::GetNames @ 0x822194A0 | size: 0xC */
const char* const* gdUnlockConditionFinalHitData::xmlNodeStructSwingType::GetNames() const {
    static_assert(sizeof(kUnlockSwingTypeNames) / sizeof(kUnlockSwingTypeNames[0]) == kCount, "wrong number of names");
    return kUnlockSwingTypeNames;
}

const gdUnlockGroupData::xmlNodeStructGroupType g_unlockGroupFieldType;     // @ 0x825CB688

/** Names @ 0x825C5A44 */
static const char* const kGroupTypeNames[] = {
    "GROUP_CHARACTERS", "GROUP_LEVELS", "GROUP_OUTFITS", "GROUP_VIEWER", "GROUP_GAME_MODES",
    "GROUP_TRAINING_DRILLS", "GROUP_ACHIEVEMENTS",
};

/** gdUnlockGroupData::xmlNodeStructGroupType::GetNames @ 0x8221C248 | size: 0xC */
const char* const* gdUnlockGroupData::xmlNodeStructGroupType::GetNames() const {
    static_assert(sizeof(kGroupTypeNames) / sizeof(kGroupTypeNames[0]) == kCount, "wrong number of names");
    return kGroupTypeNames;
}

const xmlNodeStructReverbMode g_reverbModeFieldType;     // @ 0x825CB6DC

/** Names @ 0x825C2BD0 */
static const char* const kReverbModeNames[] = {
    "I3DL2_ENVIRONMENT_PRESET_DEFAULT", "I3DL2_ENVIRONMENT_PRESET_GENERIC",
    "I3DL2_ENVIRONMENT_PRESET_PADDEDCELL", "I3DL2_ENVIRONMENT_PRESET_ROOM",
    "I3DL2_ENVIRONMENT_PRESET_BATHROOM", "I3DL2_ENVIRONMENT_PRESET_LIVINGROOM",
    "I3DL2_ENVIRONMENT_PRESET_STONEROOM", "I3DL2_ENVIRONMENT_PRESET_AUDITORIUM",
    "I3DL2_ENVIRONMENT_PRESET_CONCERTHALL", "I3DL2_ENVIRONMENT_PRESET_CAVE", "I3DL2_ENVIRONMENT_PRESET_ARENA",
    "I3DL2_ENVIRONMENT_PRESET_HANGAR", "I3DL2_ENVIRONMENT_PRESET_CARPETEDHALLWAY",
    "I3DL2_ENVIRONMENT_PRESET_HALLWAY", "I3DL2_ENVIRONMENT_PRESET_STONECORRIDOR",
    "I3DL2_ENVIRONMENT_PRESET_ALLEY", "I3DL2_ENVIRONMENT_PRESET_FOREST", "I3DL2_ENVIRONMENT_PRESET_CITY",
    "I3DL2_ENVIRONMENT_PRESET_MOUNTAINS", "I3DL2_ENVIRONMENT_PRESET_QUARRY", "I3DL2_ENVIRONMENT_PRESET_PLAIN",
    "I3DL2_ENVIRONMENT_PRESET_PARKINGLOT", "I3DL2_ENVIRONMENT_PRESET_SEWERPIPE",
    "I3DL2_ENVIRONMENT_PRESET_UNDERWATER", "I3DL2_ENVIRONMENT_PRESET_SMALLROOM",
    "I3DL2_ENVIRONMENT_PRESET_MEDIUMROOM", "I3DL2_ENVIRONMENT_PRESET_LARGEROOM",
    "I3DL2_ENVIRONMENT_PRESET_MEDIUMHALL", "I3DL2_ENVIRONMENT_PRESET_LARGEHALL",
    "I3DL2_ENVIRONMENT_PRESET_PLATE",
};

/** xmlNodeStructReverbMode::GetNames @ 0x82227D20 | size: 0xC */
const char* const* xmlNodeStructReverbMode::GetNames() const {
    static_assert(sizeof(kReverbModeNames) / sizeof(kReverbModeNames[0]) == kCount, "wrong number of names");
    return kReverbModeNames;
}

const gdMovieData::xmlNodeStructMovieType g_movieTypeFieldType;     // @ 0x825D1C38

/** Names @ 0x825C4790 */
static const char* const kMovieTypeNames[] = {
    "LOGO", "ATTRACT", "FE_A", "SWEDEN_ARENA", "AUSTRIA_ARENA", "JAPAN_ARENA", "USA_ARENA", "CHINA_ARENA",
    "FRANCE_ARENA", "EGYPT_ARENA", "BRAZIL_ARENA", "SWEDEN_HOME", "AUSTRIA_HOME", "JAPAN_HOME", "USA_HOME",
    "CHINA_HOME", "FRANCE_HOME", "EGYPT_HOME", "BRAZIL_HOME", "ENGLAND_HOME", "IRELAND_HOME", "KOREA_HOME",
    "RANDOM_LEVEL",
};

/** gdMovieData::xmlNodeStructMovieType::GetNames @ 0x8240AF90 | size: 0xC, GetNameCount @ 0x8240AFA0 */
const char* const* gdMovieData::xmlNodeStructMovieType::GetNames() const {
    static_assert(sizeof(kMovieTypeNames) / sizeof(kMovieTypeNames[0]) == kCount, "wrong number of names");
    return kMovieTypeNames;
}

const xmlNodeStructAlignmentType g_alignmentFieldType;     // @ 0x825D1C40

/** Names @ 0x825C2BA0 */
static const char* const kAlignmentTypeNames[] = {
    "Left", "Center", "Right",
};

/** xmlNodeStructAlignmentType::GetNames @ 0x8240BCA0 | size: 0xC */
const char* const* xmlNodeStructAlignmentType::GetNames() const {
    static_assert(sizeof(kAlignmentTypeNames) / sizeof(kAlignmentTypeNames[0]) == kCount, "wrong number of names");
    return kAlignmentTypeNames;
}

const fontData::xmlNodeStructFaceType g_faceFieldType;     // @ 0x825D1C3C

/** Names @ 0x825C2B94 */
static const char* const kFaceTypeNames[] = {
    "Samson", "Century Gothic", "SpaceOutBold",
};

/** fontData::xmlNodeStructFaceType::GetNames @ 0x8240BCB0 | size: 0xC */
const char* const* fontData::xmlNodeStructFaceType::GetNames() const {
    static_assert(sizeof(kFaceTypeNames) / sizeof(kFaceTypeNames[0]) == kCount, "wrong number of names");
    return kFaceTypeNames;
}
