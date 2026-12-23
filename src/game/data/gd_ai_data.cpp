/**
 * gd_ai_data.cpp — computer player tuning read from aidata.xml
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * gdaiMeterLogic and gdaiComeBackLogic are in gd_ai_logic.cpp. The destructors
 * of these classes (slot 0) only call the one of the base class.
 */

#include "gd_ai_data.hpp"

#include "game/player/pong_player_internal.hpp"

using namespace pongGuest;

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game
extern void* g_pTournamentData;                         // @ 0x8271A334

// Not decompiled. @ 0x82115280
extern void* Tournament_GetRound(void* tournament);

// ─────────────────────────────────────────────────────────────────────────────
// gdaiData
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiData::IsType @ 0x821E8950 | size: 0x48 */
bool gdaiData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiData::RegisterFields @ 0x821E8BC0 | size: 0x18C */
void gdaiData::RegisterFields() {
    RegisterSerializedField(this, "ExhibitionEasy", &m_exhibitionEasy, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ExhibitionMedium", &m_exhibitionMedium, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ExhibitionHard", &m_exhibitionHard, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ExhibitionAllStar", &m_exhibitionAllStar, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "TournamentEasyMin", &m_tournamentEasyMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentEasyMax", &m_tournamentEasyMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentMediumMin", &m_tournamentMediumMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentMediumMax", &m_tournamentMediumMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentHardMin", &m_tournamentHardMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentHardMax", &m_tournamentHardMax, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentAllStarMin", &m_tournamentAllStarMin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TournamentAllStarMax", &m_tournamentAllStarMax, &g_floatFieldType, 0);
}

/** gdaiData::GetTypeName @ 0x821E8998 | size: 0xC */
const char* gdaiData::GetTypeName() const {
    return "gdaiData";
}

/** gdaiData::GetDifficulty @ 0x821E8A60 | size: 0x160 */
float gdaiData::GetDifficulty(int setting, int gameMode) const {
    if (gameMode == 3) {
        const uint8_t* tournament = static_cast<const uint8_t*>(g_pTournamentData);
        const void* round = Tournament_GetRound(g_pTournamentData);
        const uint32_t* opponents = ReadGuestPtr<uint32_t>(round, 0x14);
        const void* opponent = GuestPtr<void>(opponents[FieldAt<int32_t>(tournament, 0x80)]);
        return static_cast<float>(FieldAt<int32_t>(opponent, 0x48));
    }
    switch (setting) {
    case 0:  return static_cast<float>(m_exhibitionEasy);
    case 2:  return static_cast<float>(m_exhibitionHard);
    case 3:  return static_cast<float>(m_exhibitionAllStar);
    default: return static_cast<float>(m_exhibitionMedium);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiDefPos
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiDefPos::IsType @ 0x821E8DB0 | size: 0x48 */
bool gdaiDefPos::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiDefPos::RegisterFields @ 0x821E8EA8 | size: 0xC0 */
void gdaiDefPos::RegisterFields() {
    RegisterSerializedField(this, "Awareness", &m_awareness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LearningModifier", &m_learningModifier, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FavorMyStrongHand", &m_favorMyStrongHand, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinAdjustment", &m_spinAdjustment, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DefendSlam", &m_defendSlam, &g_floatFieldType, 0);
}

/** gdaiDefPos::GetTypeName @ 0x821E8DF8 | size: 0xC */
const char* gdaiDefPos::GetTypeName() const {
    return "gdaiDefPos";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiOffPos
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiOffPos::IsType @ 0x821E8FC8 | size: 0x48 */
bool gdaiOffPos::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiOffPos::RegisterFields @ 0x821E90B8 | size: 0xA4 */
void gdaiOffPos::RegisterFields() {
    RegisterSerializedField(this, "Awareness", &m_awareness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "FavorMyStrongHand", &m_favorMyStrongHand, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpinAdjustment", &m_spinAdjustment, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ChooseBestPosition", &m_chooseBestPosition, &g_floatFieldType, 0);
}

/** gdaiOffPos::GetTypeName @ 0x821E9010 | size: 0xC */
const char* gdaiOffPos::GetTypeName() const {
    return "gdaiOffPos";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiShotSelection
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiShotSelection::IsType @ 0x821E93D8 | size: 0x48 */
bool gdaiShotSelection::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiShotSelection::RegisterFields @ 0x821E94F8 | size: 0x1F4 */
void gdaiShotSelection::RegisterFields() {
    RegisterSerializedField(this, "Awareness", &m_awareness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Charging", &m_charging, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UseTargetCounter", &m_useTargetCounter, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UseSpinCounter", &m_useSpinCounter, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AttackOpenSide", &m_attackOpenSide, &g_floatFieldType, 0);
    RegisterSerializedField(this, "CombineSpin", &m_combineSpin, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AttackWeakSide", &m_attackWeakSide, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AttackLong", &m_attackLong, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AttackShort", &m_attackShort, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AttackWide", &m_attackWide, &g_floatFieldType, 0);
    RegisterSerializedField(this, "DefendSoftShot", &m_defendSoftShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "AimForEdge", &m_aimForEdge, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UseTouch", &m_useTouch, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MixUpTargets", &m_mixUpTargets, &g_floatFieldType, 0);
    RegisterSerializedField(this, "UseKillShot", &m_useKillShot, &g_floatFieldType, 0);
    RegisterSerializedField(this, "LearningModifier", &m_learningModifier, &g_floatFieldType, 0);
}

/** gdaiShotSelection::GetTypeName @ 0x821E9420 | size: 0xC */
const char* gdaiShotSelection::GetTypeName() const {
    return "gdaiShotSelection";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiSkillSet
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiSkillSet::IsType @ 0x821E9750 | size: 0x48 */
bool gdaiSkillSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiSkillSet::RegisterFields @ 0x821E9850 | size: 0x114 */
void gdaiSkillSet::RegisterFields() {
    RegisterSerializedField(this, "ShotTiming", &m_shotTiming, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Positioning", &m_positioning, &g_floatFieldType, 0);
    RegisterSerializedField(this, "ReactionTime", &m_reactionTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Decisiveness", &m_decisiveness, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Precision", &m_precision, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Accuracy", &m_accuracy, &g_floatFieldType, 0);
    RegisterSerializedField(this, "TopSpeed", &m_topSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "Intelligence", &m_intelligence, &g_floatFieldType, 0);
}

/** gdaiSkillSet::GetTypeName @ 0x821E9798 | size: 0xC */
const char* gdaiSkillSet::GetTypeName() const {
    return "gdaiSkillSet";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiDifficulty
// ─────────────────────────────────────────────────────────────────────────────

/** Keeps the first child of each type. */
template <typename Node, typename Child>
static bool KeepFirst(Node*& slot, Child* child, const char* duplicateMessage) {
    if (!child->IsType(Node::kTypeId)) {
        return false;
    }
    if (slot == nullptr) {
        slot = static_cast<Node*>(child);
    } else {
        rage_debugLog(duplicateMessage, child->GetName());
    }
    return true;
}

/** gdaiDifficulty::PostLoadChildren @ 0x821E9AB0 | size: 0x21C */
void gdaiDifficulty::PostLoadChildren() {
    for (auto* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        KeepFirst(m_pMeterLogic, child, "awareness node already found in shots.xml: %s")
            || KeepFirst(m_pDefPos, child, "def pos node already found in shots.xml: %s")
            || KeepFirst(m_pOffPos, child, "off pos node already found in shots.xml: %s")
            || KeepFirst(m_pShotSelection, child, "off pos node already found in shots.xml: %s")
            || KeepFirst(m_pSkillSet, child, "spin detection node already found in shots.xml: %s");
    }
}

/** gdaiDifficulty::IsType @ 0x821E99C8 | size: 0x48 */
bool gdaiDifficulty::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiDifficulty::GetTypeName @ 0x821E9A10 | size: 0xC */
const char* gdaiDifficulty::GetTypeName() const {
    return "gdaiDifficulty";
}

/** gdaiDifficulty::CreateShotSelection @ 0x821E9CD0 | size: 0xDC */
void gdaiDifficulty::CreateShotSelection() {
    m_pShotSelection = new gdaiShotSelection;
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiSkillStats
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiSkillStats::IsType @ 0x821E9E10 | size: 0x48 */
bool gdaiSkillStats::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiSkillStats::RegisterFields @ 0x821E9F10 | size: 0x130 */
void gdaiSkillStats::RegisterFields() {
    RegisterSerializedField(this, "WorstShotTiming", &m_worstShotTiming, &g_floatFieldType, 0);
    RegisterSerializedField(this, "WorstPositioning", &m_worstPositioning, &g_floatFieldType, 0);
    RegisterSerializedField(this, "WorstReactionTime", &m_worstReactionTime, &g_floatFieldType, 0);
    RegisterSerializedField(this, "WorstPrecision", &m_worstPrecision, &g_floatFieldType, 0);
    RegisterSerializedField(this, "WorstAccuracy", &m_worstAccuracy, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SafeZoneX", &m_safeZoneX, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SafeZoneZ", &m_safeZoneZ, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MinTopSpeed", &m_minTopSpeed, &g_floatFieldType, 0);
    RegisterSerializedField(this, "MaxTopSpeed", &m_maxTopSpeed, &g_floatFieldType, 0);
}

/** gdaiSkillStats::GetTypeName @ 0x821E9E58 | size: 0xC */
const char* gdaiSkillStats::GetTypeName() const {
    return "gdaiSkillStats";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiDeficit
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiDeficit::IsType @ 0x821EA6D0 | size: 0x48 */
bool gdaiDeficit::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiDeficit::RegisterFields @ 0x821EA7C0 | size: 0x8C */
void gdaiDeficit::RegisterFields() {
    RegisterSerializedField(this, "PreviousDeficit", &m_previousGap, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "CurrentDeficit", &m_currentGap, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DifficultyOffset", &m_difficultyOffset, &g_floatFieldType, 0);
}

/** gdaiDeficit::GetTypeName @ 0x821EA718 | size: 0xC */
const char* gdaiDeficit::GetTypeName() const {
    return "gdaiDeficit";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdaiLead
// ─────────────────────────────────────────────────────────────────────────────

/** gdaiLead::IsType @ 0x821EA8B0 | size: 0x48 */
bool gdaiLead::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdaiLead::RegisterFields @ 0x821EA9A0 | size: 0x8C */
void gdaiLead::RegisterFields() {
    RegisterSerializedField(this, "PreviousLead", &m_previousGap, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "CurrentLead", &m_currentGap, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "DifficultyOffset", &m_difficultyOffset, &g_floatFieldType, 0);
}

/** gdaiLead::GetTypeName @ 0x821EA8F8 | size: 0xC */
const char* gdaiLead::GetTypeName() const {
    return "gdaiLead";
}
