/**
 * training_tips.cpp — conditions for the tips shown during a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/training_tips.hpp"
#include "game/data/xml_enum_types.hpp"
#include "rage/debug_log.h"

namespace {

// Dialog of each hit tip and serve tip, by type.
const int32_t kHitTipDialogs[hitTipData::HIT_TIP_TYPE_COUNT] = {1, 2, 5, 47, 49, 7};    // @ 0x8202D034
const int32_t kServeTipDialogs[serveTipData::SERVE_TIP_TYPE_COUNT] = {51};              // @ 0x8202D04C

// Neither kind of condition is complete: use the default. Returns true then.
bool SetDefaultCount(tipCounts& counts) {
    if (counts.m_inARow >= 0 || (counts.m_outOf >= 0 && counts.m_atLeast >= 0)) {
        return false;
    }
    counts.m_inARow = 2;
    return true;
}

void RegisterCounts(rage::xmlNodeStruct* tip, tipCounts& counts) {
    RegisterSerializedField(tip, "AtLeast", &counts.m_atLeast, &g_intFieldType, 0);
    RegisterSerializedField(tip, "OutOf", &counts.m_outOf, &g_intFieldType, 0);
    RegisterSerializedField(tip, "InARow", &counts.m_inARow, &g_intFieldType, 0);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// hitTipData
// ─────────────────────────────────────────────────────────────────────────────

/** hitTipData::GetDialogId @ 0x821F2130 | size: 0x18 */
int32_t hitTipData::GetDialogId() const {
    return kHitTipDialogs[m_type];
}

/** hitTipData::PostLoadProperties @ 0x821F2298 | size: 0x88 */
void hitTipData::PostLoadProperties() {
    if (m_type < 0 || m_type >= HIT_TIP_TYPE_COUNT) {
        rage_DebugLog("Invalid hit tip found: %d", m_type);
    }
    if (SetDefaultCount(m_counts)) {
        rage_DebugLog("Invalid hit tip, setting InARow to default");
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** hitTipData::IsType @ 0x821F2188 | size: 0x48 */
bool hitTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_HIT_TIP);
}

/** hitTipData::GetTypeName @ 0x82115BD8 | size: 0xC */
const char* hitTipData::GetTypeName() const {
    return "HitTip";
}

/** hitTipData::AddValues @ 0x821F21D0 | size: 0xC8 */
void hitTipData::AddValues() {
    rage::xmlNodeStruct* const node = this;
    RegisterSerializedField(node, "Type", &m_type, &g_hitTipFieldType, 0);
    RegisterCounts(node, m_counts);
    RegisterSerializedField(node, "Param1", &m_param1, &g_floatFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// serveTipData
// ─────────────────────────────────────────────────────────────────────────────

/** serveTipData::GetDialogId @ 0x821F2158 | size: 0x18 */
int32_t serveTipData::GetDialogId() const {
    return kServeTipDialogs[m_type];
}

/** serveTipData::PostLoadProperties @ 0x821F2410 | size: 0x88 */
void serveTipData::PostLoadProperties() {
    if (m_type < 0 || m_type >= SERVE_TIP_TYPE_COUNT) {
        rage_DebugLog("Invalid serve tip found: %d", m_type);
    }
    if (SetDefaultCount(m_counts)) {
        rage_DebugLog("Invalid serve tip, setting InARow to default");
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** serveTipData::IsType @ 0x821F2320 | size: 0x48 */
bool serveTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SERVE_TIP);
}

/** serveTipData::GetTypeName @ 0x82115CB8 | size: 0xC */
const char* serveTipData::GetTypeName() const {
    return "ServeTip";
}

/** serveTipData::AddValues @ 0x821F2368 | size: 0xA8 */
void serveTipData::AddValues() {
    rage::xmlNodeStruct* const node = this;
    RegisterSerializedField(node, "Type", &m_type, &g_serveTipFieldType, 0);
    RegisterCounts(node, m_counts);
}

// ─────────────────────────────────────────────────────────────────────────────
// focusMeterTipData
// ─────────────────────────────────────────────────────────────────────────────

/** focusMeterTipData::PostLoadProperties @ 0x821F2550 | size: 0x70 */
void focusMeterTipData::PostLoadProperties() {
    if (m_focusMeterFills < 0) {
        rage_DebugLog("Incorrect FocusMeterFills[%d], using default", m_focusMeterFills);
        m_focusMeterFills = 3;
    }
    if (m_focusShotsUsed < 0) {
        rage_DebugLog("Incorrect FocusShotsUsed[%d], using default", m_focusShotsUsed);
        m_focusShotsUsed = 0;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** focusMeterTipData::IsType @ 0x821F2498 | size: 0x48 */
bool focusMeterTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_FOCUS_METER_TIP);
}

/** focusMeterTipData::GetTypeName @ 0x82115D90 | size: 0xC */
const char* focusMeterTipData::GetTypeName() const {
    return "FocusMeterTip";
}

/** focusMeterTipData::AddValues @ 0x821F24E0 | size: 0x6C */
void focusMeterTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "FocusMeterFills", &m_focusMeterFills, &g_intFieldType, 0);
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "FocusShotsUsed", &m_focusShotsUsed, &g_intFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// forcedFromTableCenterTipData
// ─────────────────────────────────────────────────────────────────────────────

/** forcedFromTableCenterTipData::PostLoadProperties @ 0x821F2628 | size: 0x50 */
void forcedFromTableCenterTipData::PostLoadProperties() {
    if (m_atLeastPointLost < 1) {
        rage_DebugLog("Incorrect AtLeastPointsLost[%d], using default", m_atLeastPointLost);
        m_atLeastPointLost = 4;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** forcedFromTableCenterTipData::IsType @ 0x821F25C0 | size: 0x48 */
bool forcedFromTableCenterTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_FORCED_FROM_TABLE_CENTER_TIP);
}

/** forcedFromTableCenterTipData::GetTypeName @ 0x82115E68 | size: 0xC */
const char* forcedFromTableCenterTipData::GetTypeName() const {
    return "ForcedFromTableCenterTip";
}

/** forcedFromTableCenterTipData::AddValues @ 0x821F2608 | size: 0x1C */
void forcedFromTableCenterTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "AtLeastPointLost", &m_atLeastPointLost, &g_intFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// noSoftShotsTipData
// ─────────────────────────────────────────────────────────────────────────────

/** noSoftShotsTipData::PostLoadProperties @ 0x821F2730 | size: 0x70 */
void noSoftShotsTipData::PostLoadProperties() {
    if (m_atLeastGame < 1) {
        rage_DebugLog("Incorrect AtLeastGame[%d], using default", m_atLeastGame);
        m_atLeastGame = 2;
    }
    if (m_softShotsUsed < 0) {
        rage_DebugLog("Incorrect SoftShotsUsed[%d], using default", m_softShotsUsed);
        m_softShotsUsed = 0;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** noSoftShotsTipData::IsType @ 0x821F2678 | size: 0x48 */
bool noSoftShotsTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_NO_SOFT_SHOTS_TIP);
}

/** noSoftShotsTipData::GetTypeName @ 0x82115F38 | size: 0xC */
const char* noSoftShotsTipData::GetTypeName() const {
    return "NoSoftShotsTip";
}

/** noSoftShotsTipData::AddValues @ 0x821F26C0 | size: 0x6C */
void noSoftShotsTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "AtLeastGame", &m_atLeastGame, &g_intFieldType, 0);
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "SoftShotsUsed", &m_softShotsUsed, &g_intFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// tooFarFromTableTipData
// ─────────────────────────────────────────────────────────────────────────────

/** tooFarFromTableTipData::PostLoadProperties @ 0x821F2808 | size: 0x50 */
void tooFarFromTableTipData::PostLoadProperties() {
    if (m_timesPerGame < 1) {
        rage_DebugLog("Incorrect TimesPerGame[%d], using default", m_timesPerGame);
        m_timesPerGame = 2;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** tooFarFromTableTipData::IsType @ 0x821F27A0 | size: 0x48 */
bool tooFarFromTableTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_TOO_FAR_FROM_TABLE_TIP);
}

/** tooFarFromTableTipData::GetTypeName @ 0x82116010 | size: 0xC */
const char* tooFarFromTableTipData::GetTypeName() const {
    return "TooFarFromTableTip";
}

/** tooFarFromTableTipData::AddValues @ 0x821F27E8 | size: 0x1C */
void tooFarFromTableTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "TimesPerGame", &m_timesPerGame, &g_intFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// badSoftShotTipData
// ─────────────────────────────────────────────────────────────────────────────

/** badSoftShotTipData::PostLoadProperties @ 0x821F28C0 | size: 0x50 */
void badSoftShotTipData::PostLoadProperties() {
    if (m_timesPerMatch < 1) {
        rage_DebugLog("Incorrect TimesPerMatch[%d], using default", m_timesPerMatch);
        m_timesPerMatch = 2;
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** badSoftShotTipData::IsType @ 0x821F2858 | size: 0x48 */
bool badSoftShotTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_BAD_SOFT_SHOT_TIP);
}

/** badSoftShotTipData::GetTypeName @ 0x821160E8 | size: 0xC */
const char* badSoftShotTipData::GetTypeName() const {
    return "BadSoftShotTip";
}

/** badSoftShotTipData::AddValues @ 0x821F28A0 | size: 0x1C */
void badSoftShotTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "TimesPerMatch", &m_timesPerMatch, &g_intFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// backspinTipData, firstServeTipData
// ─────────────────────────────────────────────────────────────────────────────

/** backspinTipData::IsType @ 0x821F2910 | size: 0x48 */
bool backspinTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_BACKSPIN_TIP);
}

/** backspinTipData::GetTypeName @ 0x821161C0 | size: 0xC */
const char* backspinTipData::GetTypeName() const {
    return "BadBackSpinDefenseTip";
}

/** firstServeTipData::IsType @ 0x821F2958 | size: 0x48 */
bool firstServeTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_FIRST_SERVE_TIP);
}

/** firstServeTipData::GetTypeName @ 0x82116288 | size: 0xC */
const char* firstServeTipData::GetTypeName() const {
    return "FirstServeTip";
}

// ─────────────────────────────────────────────────────────────────────────────
// reviewOnlyTipData. All ten classes share one deleting destructor, 0x821F29E8; their tables lead there by way of the
// thunk 0x821F2AB8, because the xmlNodeStruct is at +0x14.
// ─────────────────────────────────────────────────────────────────────────────

/** reviewOnlyTipData::PostLoadProperties @ 0x821F2A68 | size: 0x50 */
void reviewOnlyTipData::PostLoadProperties() {
    if (m_dialogId <= 0 || m_dialogId >= kDialogCount) {
        rage_DebugLog("Invalid Dialog ID %d, for review only tip!", m_dialogId);
    }
    rage::xmlNodeStruct::PostLoadProperties();
}

/** reviewOnlyTipData::IsType @ 0x821F29A0 | size: 0x48 */
bool reviewOnlyTipData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_REVIEW_ONLY_TIP);
}

/** reviewOnlyTipData::GetTypeName @ 0x82116358 | size: 0xC */
const char* reviewOnlyTipData::GetTypeName() const {
    return "ReviewOnlyTip";
}

/** reviewOnlyTipData::AddValues @ 0x821F2A48 | size: 0x1C */
void reviewOnlyTipData::AddValues() {
    RegisterSerializedField(static_cast<rage::xmlNodeStruct*>(this), "DialogID", &m_dialogId, &g_intFieldType, 0);
}
