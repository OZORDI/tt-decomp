/**
 * gd_ladder.cpp — opponents of the offline tournaments
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_ladder.hpp"

#include <cstdlib>
#include <cstring>

#include "gd_char_data.hpp"
#include "gd_cr_data.hpp"
#include "gd_level_data.hpp"
#include "game/match/pong_ladder.hpp"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game
extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

namespace {

enum : uint32_t {
    TYPE_RIVALRY_DATA = 0x825C5F68,
    TYPE_RIVALRY = 0x825C5F6C,
    TYPE_TIER_MEMBER = 0x825C5F70,
    TYPE_TIER = 0x825C5F74,
    TYPE_LADDER_COMMON_DATA = 0x825C5F78,
    TYPE_LADDER_MATCH = 0x825C5F7C,
    TYPE_DIFFICULTY_LADDER = 0x825C5F80,
    TYPE_LADDER = 0x825C5F84,
};

bool IsEmpty(const char* text) {
    return text == nullptr || text[0] == '\0';
}

bool IsSame(const char* a, const char* b) {
    return strcmp(a, b) == 0;
}

/** The array is allocated only once, but always filled. */
template <typename Node>
void CollectChildren(const xmlNode* parent, uint32_t typeId, int count, xmlArray<Node*>& nodes) {
    if (nodes.m_capacity == 0) {
        nodes.Allocate(count);
    }
    nodes.m_count = static_cast<uint16_t>(count);

    int position = 0;
    for (xmlNode* node = parent->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(typeId)) {
            nodes[position++] = static_cast<Node*>(node);
        }
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdRivalryData
// ─────────────────────────────────────────────────────────────────────────────

gdRivalryData::~gdRivalryData() {
    rage_free(m_pRivalName);
    rage_free(m_pCharacterName);
}

/** gdRivalryData::PostLoadProperties @ 0x821F07A8 | size: 0xE0 */
void gdRivalryData::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_pCharacterName)) {
        rage_debugLog("gdRivalryData::PostLoadProperties() - 'CharacterName' not specified");
    }
    if (IsEmpty(m_pRivalName)) {
        rage_debugLog("gdRivalryData::PostLoadProperties() - 'RivalName' not specified");
    }
    m_rival = g_pCharDataMgr->FindCharacter(m_pRivalName);
    if (m_rival < 0) {
        rage_debugLog("gdRivalryData::PostLoadProperties() - unknown rival character '%s'", m_pRivalName);
    }
}

/** gdRivalryData::IsType @ 0x821F0650 | size: 0x48 */
bool gdRivalryData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_RIVALRY_DATA);
}

/** gdRivalryData::RegisterFields @ 0x821F0738 | size: 0x70 */
void gdRivalryData::RegisterFields() {
    RegisterSerializedField(this, "CharacterName", &m_pCharacterName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "RivalName", &m_pRivalName, &g_stringFieldType, 0);
}

/** gdRivalryData::GetTypeName @ 0x821F0698 | size: 0xC */
const char* gdRivalryData::GetTypeName() const {
    return "gdRivalryData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdRivalry
// ─────────────────────────────────────────────────────────────────────────────

/** gdRivalry::PostLoadChildren @ 0x821F09D0 | size: 0x1B8. An unknown character is reported, but still used. */
void gdRivalry::PostLoadChildren() {
    const int characterCount = g_pCharDataMgr->m_count;
    if (m_rivals.m_capacity == 0) {
        m_rivals.Allocate(characterCount);
    }
    m_rivals.m_count = static_cast<uint16_t>(characterCount);
    for (int i = 0; i < characterCount; ++i) {
        m_rivals[i] = nullptr;
    }

    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_RIVALRY_DATA)) {
            rage_debugLog("gdRivalry::PostLoadChildren() - unknown node type '%s'", node->GetName());
            continue;
        }
        gdRivalryData* const rivalry = static_cast<gdRivalryData*>(node);
        const int32_t character = g_pCharDataMgr->FindCharacter(rivalry->m_pCharacterName);
        if (character < 0) {
            rage_debugLog("gdRivalry::PostLoadChildren() - unknown character '%s'", rivalry->m_pCharacterName);
        }
        if (m_rivals[character] != nullptr) {
            rage_debugLog("gdRivalry::PostLoadChildren() - duplicate entries for character '%s'",
                          rivalry->m_pCharacterName);
        } else {
            m_rivals[character] = rivalry;
        }
    }

    for (int i = 0; i < m_rivals.m_count; ++i) {
        if (m_rivals[i] == nullptr) {
            rage_debugLog("gdRivalry::PostLoadChildren() - '%s' does not have a rival",
                          g_pCharDataMgr->m_ppCharacters[i]->m_pCreature->m_modelNames[0][0]);
        }
    }
}

/** gdRivalry::IsType @ 0x821F0888 | size: 0x48 */
bool gdRivalry::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_RIVALRY);
}

/** gdRivalry::GetTypeName @ 0x821F08D0 | size: 0xC */
const char* gdRivalry::GetTypeName() const {
    return "gdRivalry";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdTierMember
// ─────────────────────────────────────────────────────────────────────────────

gdTierMember::~gdTierMember() {
    rage_free(m_pCharacterName);
}

/** gdTierMember::PostLoadProperties @ 0x821F0C88 | size: 0xA0 */
void gdTierMember::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_pCharacterName)) {
        rage_debugLog("gdTierMember::PostLoadProperties() - 'CharacterName' not specified");
    }
    m_character = g_pCharDataMgr->FindCharacter(m_pCharacterName);
    if (m_character < 0) {
        rage_debugLog("gdTierMember::PostLoadProperties() - unknown character '%s'", m_pCharacterName);
    }
}

/** gdTierMember::IsType @ 0x821F0B88 | size: 0x48 */
bool gdTierMember::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_TIER_MEMBER);
}

/** gdTierMember::RegisterFields @ 0x821F0C68 | size: 0x20 */
void gdTierMember::RegisterFields() {
    RegisterSerializedField(this, "CharacterName", &m_pCharacterName, &g_stringFieldType, 0);
}

/** gdTierMember::GetTypeName @ 0x821F0BD0 | size: 0xC */
const char* gdTierMember::GetTypeName() const {
    return "gdTierMember";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdTier
// ─────────────────────────────────────────────────────────────────────────────

/** gdTier::~gdTier @ 0x821F0E10 | size: 0x70 (scalar deleting wrapper at 0x821150D8) */
gdTier::~gdTier() {
    m_members.Clear();
    rage_free(m_pName);
}

/** gdTier::PostLoadProperties @ 0x821F0EA0 | size: 0x70 */
void gdTier::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_pName)) {
        rage_debugLog("gdTier::PostLoadProperties() - 'TierName' not specified");
    }
}

/** gdTier::PostLoadChildren @ 0x821F0F10 | size: 0x120 */
void gdTier::PostLoadChildren() {
    int count = 0;
    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_TIER_MEMBER)) {
            ++count;
        } else {
            rage_debugLog("gdTier::PostLoadChildren() - unknown node type '%s'", node->GetName());
        }
    }
    CollectChildren(this, TYPE_TIER_MEMBER, count, m_members);
}

/** gdTier::IsType @ 0x821F0D28 | size: 0x48 */
bool gdTier::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_TIER);
}

/** gdTier::RegisterFields @ 0x821F0E80 | size: 0x20 */
void gdTier::RegisterFields() {
    RegisterSerializedField(this, "TierName", &m_pName, &g_stringFieldType, 0);
}

/** gdTier::GetTypeName @ 0x821F0D70 | size: 0xC */
const char* gdTier::GetTypeName() const {
    return "gdTier";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLadderCommonData
// ─────────────────────────────────────────────────────────────────────────────

/** gdLadderCommonData::PostLoadChildren @ 0x821F11D0 | size: 0x1C0 */
void gdLadderCommonData::PostLoadChildren() {
    int tierCount = 0;
    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_RIVALRY)) {
            if (m_pRivalry != nullptr) {
                rage_debugLog("gdLadderCommonData::PostLoadChildren() - cannot have more than one '%s'",
                              m_pRivalry->GetTypeName());
            } else {
                m_pRivalry = static_cast<gdRivalry*>(node);
            }
        } else if (node->IsType(TYPE_TIER)) {
            ++tierCount;
        } else {
            rage_debugLog("gdLadderCommonData::PostLoadChildren() - unknown node type '%s'", node->GetName());
        }
    }
    if (m_pRivalry == nullptr) {
        gdRivalry unused;       // the original made it for the text of an error report
    }
    CollectChildren(this, TYPE_TIER, tierCount, m_tiers);
}

/** gdLadderCommonData::IsType @ 0x821F1030 | size: 0x48 */
bool gdLadderCommonData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LADDER_COMMON_DATA);
}

/** gdLadderCommonData::GetTypeName @ 0x821F1078 | size: 0xC */
const char* gdLadderCommonData::GetTypeName() const {
    return "gdLadderCommonData";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLadderMatch
// ─────────────────────────────────────────────────────────────────────────────

/** gdLadderMatch::~gdLadderMatch @ 0x82115028 | size: 0x60 (deleting: 0x821F14A0) */
gdLadderMatch::~gdLadderMatch() {
    rage_free(m_pCrowdRowdinessName);
    rage_free(m_pCrowdSizeName);
    rage_free(m_pTourneyTypeName);
    rage_free(m_pTourneyLevelName);
    rage_free(m_pArenaName);
    rage_free(m_pOpponentName);
}

void gdLadderMatch::FindOpponent() {
    if (IsSame(m_pOpponentName, "Rival")) {
        m_opponentType = OPPONENT_RIVAL;
        return;
    }
    const xmlArray<gdTier*>& tiers = g_pTournamentData->m_pCommonData->m_tiers;
    for (int i = 0; i < tiers.m_count; ++i) {
        if (IsSame(m_pOpponentName, tiers[i]->m_pName)) {
            m_opponentType = OPPONENT_TIER;
            m_opponent = i;
            return;
        }
    }
    const int32_t character = g_pCharDataMgr->FindCharacter(m_pOpponentName);
    if (character >= 0) {
        m_opponentType = OPPONENT_CHARACTER;
        m_opponent = character;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown opponent '%s'", m_pOpponentName);
    }
}

void gdLadderMatch::FindArena() {
    if (IsSame(m_pArenaName, "Home")) {
        m_arenaType = ARENA_HOME;
        return;
    }
    if (IsSame(m_pArenaName, "Rival")) {
        m_arenaType = ARENA_RIVAL;
        return;
    }
    const int32_t level = g_pLevelDataManager->FindLevel(m_pArenaName);
    if (level >= 0) {
        m_arenaType = ARENA_LEVEL;
        m_arena = level;
        return;
    }
    // the file counts the matches from 1
    const int32_t match = atoi(m_pArenaName) - 1;
    if (match >= 0 && match < pongLadder::MAX_MATCHES) {
        m_arenaType = ARENA_OPPONENT;
        m_arena = match;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown arena '%s'", m_pArenaName);
    }
}

/** gdLadderMatch::PostLoadProperties @ 0x821F15F0 | size: 0x580 */
void gdLadderMatch::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (IsEmpty(m_pOpponentName)) {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - 'Opponent' not specified");
    }
    if (IsEmpty(m_pArenaName)) {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - 'Arena' not specified");
    }
    if (IsEmpty(m_pTourneyLevelName)) {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - 'TourneyLevel' not specified");
    }
    if (IsEmpty(m_pTourneyTypeName)) {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - 'TourneyType' not specified");
    }

    FindOpponent();
    FindArena();

    if (IsSame(m_pTourneyLevelName, "Regional")) {
        m_tourneyLevel = TOURNEY_REGIONAL;
    } else if (IsSame(m_pTourneyLevelName, "National")) {
        m_tourneyLevel = TOURNEY_NATIONAL;
    } else if (IsSame(m_pTourneyLevelName, "World")) {
        m_tourneyLevel = TOURNEY_WORLD;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown tourney level '%s'", m_pTourneyLevelName);
    }

    if (IsSame(m_pTourneyTypeName, "Playoffs")) {
        m_tourneyType = TOURNEY_PLAYOFFS;
    } else if (IsSame(m_pTourneyTypeName, "Quarterfinals")) {
        m_tourneyType = TOURNEY_QUARTERFINALS;
    } else if (IsSame(m_pTourneyTypeName, "Semifinals")) {
        m_tourneyType = TOURNEY_SEMIFINALS;
    } else if (IsSame(m_pTourneyTypeName, "Championships")) {
        m_tourneyType = TOURNEY_CHAMPIONSHIPS;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown tourney type '%s'", m_pTourneyTypeName);
    }

    if (_stricmp(m_pCrowdSizeName, "Small") == 0) {
        m_crowdSize = 0;
    } else if (_stricmp(m_pCrowdSizeName, "Large") == 0) {
        m_crowdSize = 1;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown crowd size '%s'", m_pCrowdSizeName);
    }

    if (_stricmp(m_pCrowdRowdinessName, "Normal") == 0) {
        m_crowdRowdiness = 0;
    } else if (_stricmp(m_pCrowdRowdinessName, "Rowdy") == 0) {
        m_crowdRowdiness = 1;
    } else {
        rage_debugLog("gdLadderMatch::PostLoadProperties() - unknown crowd rowdiness '%s'", m_pCrowdRowdinessName);
    }
}

/** gdLadderMatch::IsType @ 0x821F1390 | size: 0x48 */
bool gdLadderMatch::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LADDER_MATCH);
}

/** gdLadderMatch::RegisterFields @ 0x821F14F0 | size: 0x100 */
void gdLadderMatch::RegisterFields() {
    RegisterSerializedField(this, "Opponent", &m_pOpponentName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Arena", &m_pArenaName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TourneyLevel", &m_pTourneyLevelName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "TourneyType", &m_pTourneyTypeName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CrowdSize", &m_pCrowdSizeName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CrowdRowdiness", &m_pCrowdRowdinessName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Difficulty", &m_difficulty, &g_xmlType_Int, 0);
}

/** gdLadderMatch::GetTypeName @ 0x821F13D8 | size: 0xC */
const char* gdLadderMatch::GetTypeName() const {
    return "gdLadderMatch";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdDifficultyLadder
// ─────────────────────────────────────────────────────────────────────────────

/** gdDifficultyLadder::PostLoadProperties @ 0x821F1D30 | size: 0x50 */
void gdDifficultyLadder::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    if (m_level < 0 || m_level >= gdLadder::DIFFICULTY_COUNT) {
        rage_debugLog("gdDifficultyLadder::PostLoadProperties() - invalid level value '%d'", m_level);
    }
}

/** gdDifficultyLadder::PostLoadChildren @ 0x821F1D80 | size: 0x120 */
void gdDifficultyLadder::PostLoadChildren() {
    int count = 0;
    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_LADDER_MATCH)) {
            ++count;
        } else {
            rage_debugLog("gdDifficultyLadder::PostLoadChildren() - unknown node type '%s'", node->GetName());
        }
    }
    CollectChildren(this, TYPE_LADDER_MATCH, count, m_matches);
}

/** gdDifficultyLadder::IsType @ 0x821F1B70 | size: 0x48 */
bool gdDifficultyLadder::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_DIFFICULTY_LADDER);
}

/** gdDifficultyLadder::RegisterFields @ 0x821F1D10 | size: 0x20 */
void gdDifficultyLadder::RegisterFields() {
    RegisterSerializedField(this, "Level", &m_level, &g_xmlType_Int, 0);
}

/** gdDifficultyLadder::GetTypeName @ 0x821F1BB8 | size: 0xC */
const char* gdDifficultyLadder::GetTypeName() const {
    return "gdDifficultyLadder";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdLadder
// ─────────────────────────────────────────────────────────────────────────────

/** gdLadder::PostLoadChildren @ 0x821F1FE8 | size: 0x148 */
void gdLadder::PostLoadChildren() {
    if (m_ladders.m_capacity == 0) {
        m_ladders.Allocate(DIFFICULTY_COUNT);
    }
    m_ladders.m_count = DIFFICULTY_COUNT;
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        m_ladders[i] = nullptr;
    }

    for (xmlNode* node = m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_DIFFICULTY_LADDER)) {
            rage_debugLog("gdLadder::PostLoadChildren() - unknown node type '%s'", node->GetName());
            continue;
        }
        gdDifficultyLadder* const ladder = static_cast<gdDifficultyLadder*>(node);
        if (m_ladders[ladder->m_level] != nullptr) {
            rage_debugLog("gdLadder::PostLoadChildren() - duplicate entries for level '%d'", ladder->m_level);
        } else {
            m_ladders[ladder->m_level] = ladder;
        }
    }

    for (int i = 0; i < m_ladders.m_count; ++i) {
        if (m_ladders[i] == nullptr) {
            rage_debugLog("gdLadder::PostLoadChildren() - level '%d' does not have a ladder", i);
        }
    }
}

/** gdLadder::IsType @ 0x821F1EA0 | size: 0x48 */
bool gdLadder::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_LADDER);
}

/** gdLadder::GetTypeName @ 0x821F1EE8 | size: 0xC */
const char* gdLadder::GetTypeName() const {
    return "gdLadder";
}
