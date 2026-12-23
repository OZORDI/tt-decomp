/**
 * pong_ladder.cpp — the offline tournament that is being played
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ladder.hpp"

#include <cstdio>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/random_order.hpp"

// Folders the files are looked for in, see hud_flash_base.cpp.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;              // +0x600
};
extern fiAssetManager g_assetManager;                                                   // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game

// ─────────────────────────────────────────────────────────────────────────────
// Loading
// ─────────────────────────────────────────────────────────────────────────────

namespace {

/** Creates a document and tells it about the elements of a ladder file. Expanded inline. */
XmlTree* CreateLadderTree() {
    XmlTree* const tree = new XmlTree(MakeXmlTree());
    AddXmlNodeType<gdLadder>(*tree, "gdLadder");                        // creator @ 0x821F1EF8
    AddXmlNodeType<gdDifficultyLadder>(*tree, "gdDifficultyLadder");    // creator @ 0x821F1BC8
    AddXmlNodeType<gdLadderMatch>(*tree, "gdLadderMatch");              // creator @ 0x821F13E8
    return tree;
}

void DeleteTree(XmlTree* tree) {
    if (tree != nullptr) {
        xmlTree_Destroy(tree);
        delete tree;
    }
}

}  // namespace

void pongLadder::DeleteTrees() {
    for (int i = 0; i < m_characterTrees.m_count; ++i) {
        DeleteTree(m_characterTrees[i]);
    }
    m_characterTrees.Clear();
    for (int i = 0; i < m_shuffledTiers.m_count; ++i) {
        m_shuffledTiers[i].Clear();
    }
    m_shuffledTiers.Clear();
    m_nextOfTier.Clear();
}

/** pongLadder::~pongLadder @ 0x82114108 | size: 0x260 */
pongLadder::~pongLadder() {
    DeleteTrees();
    xmlTree_Destroy(&m_commonTree);
}

/** pongLadder::Unload @ 0x82114368 | size: 0x1A8 */
void pongLadder::Unload() {
    DeleteTrees();
    Reset();
}

/** pongLadder::Load @ 0x82114510 | size: 0xB18 */
void pongLadder::Load() {
    rage_debugLog("Loading offline tournament ladder...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/tourney");

    AddXmlNodeType<gdLadderCommonData>(m_commonTree, "gdLadderCommonData"); // creator @ 0x821F1088
    AddXmlNodeType<gdRivalry>(m_commonTree, "gdRivalry");                   // creator @ 0x821F08E0
    AddXmlNodeType<gdRivalryData>(m_commonTree, "gdRivalryData");           // creator @ 0x821F06A8
    AddXmlNodeType<gdTier>(m_commonTree, "gdTier");                         // creator @ 0x821F0D80
    AddXmlNodeType<gdTierMember>(m_commonTree, "gdTierMember");             // creator @ 0x821F0BE0
    xmlTree_Load(&m_commonTree, "ladder_common_data", nullptr, 1);
    m_pCommonData = static_cast<gdLadderCommonData*>(m_commonTree.m_pRoot);

    const int tierCount = m_pCommonData->m_tiers.m_count;
    m_shuffledTiers.SetCount(tierCount);                                    // @ 0x82115A70
    for (int i = 0; i < tierCount; ++i) {
        m_shuffledTiers[i].SetCount(m_pCommonData->m_tiers[i]->m_members.m_count);
    }
    for (int i = 0; i < m_shuffledTiers.m_count; ++i) {
        for (int j = 0; j < m_shuffledTiers[i].m_count; ++j) {
            m_shuffledTiers[i][j] = -1;
        }
    }
    m_nextOfTier.SetCount(tierCount);
    for (int i = 0; i < tierCount; ++i) {
        m_nextOfTier[i] = 0;
    }

    const int characterCount = g_pCharDataMgr->m_count;
    m_characterTrees.SetCount(characterCount + 1);
    for (int i = 0; i < characterCount; ++i) {
        m_characterTrees[i] = nullptr;
        char fileName[0x40];
        snprintf(fileName, sizeof(fileName), "%s%s",
                 g_pCharDataMgr->m_ppCharacters[i]->m_pCreature->m_modelNames[0][0], "_ladder");
        XmlTree* const tree = CreateLadderTree();
        if (xmlTree_Load(tree, fileName, reinterpret_cast<void*>(1), 1)) {
            m_characterTrees[i] = tree;
        } else {
            DeleteTree(tree);
        }
    }

    XmlTree* const defaultTree = CreateLadderTree();
    xmlTree_Load(defaultTree, "char_default_ladder", nullptr, 1);
    m_characterTrees[characterCount] = defaultTree;

    --g_assetManager.m_folderDepth;
    rage_debugLog("Offline tournament ladder load done.");
}

// ─────────────────────────────────────────────────────────────────────────────
// A tournament
// ─────────────────────────────────────────────────────────────────────────────

/** pongLadder::Reset @ 0x82115178 | size: 0x108 */
void pongLadder::Reset() {
    for (Match& match : m_matches) {
        match = Match();
    }
    for (int i = 0; i < m_shuffledTiers.m_count; ++i) {
        for (int j = 0; j < m_shuffledTiers[i].m_count; ++j) {
            m_shuffledTiers[i][j] = -1;
        }
    }
    for (int i = 0; i < m_nextOfTier.m_count; ++i) {
        m_nextOfTier[i] = 0;
    }
    m_matchCount = 0;
    m_currentMatch = -1;
    m_character = -1;
}

/** pongLadder::GetLadder @ 0x82115280 | size: 0x68 */
const gdDifficultyLadder* pongLadder::GetLadder() const {
    const XmlTree* tree = m_characterTrees[m_character];
    if (tree == nullptr) {
        tree = m_characterTrees[m_characterTrees.m_count - 1];
    }
    const gdLadder* const ladder = static_cast<const gdLadder*>(tree->m_pRoot);
    return ladder->m_ladders[g_pOptionsData->m_values.m_difficulty];
}

/** pongLadder::ShuffleTier @ 0x821155F0 | size: 0x1B0 */
void pongLadder::ShuffleTier(int tier) {
    xmlArray<int32_t>& order = m_shuffledTiers[tier];
    const int count = order.m_count;
    for (int i = 0; i < count; ++i) {
        order[i] = -1;
    }

    // each member goes to a random place that is still free
    for (int member = 0; member < count - 1; ++member) {
        int freePlaces = NextRandom() % (count - member) + 1;
        for (int place = 0; place < count; ++place) {
            if (order[place] < 0 && --freePlaces == 0) {
                order[place] = member;
                break;
            }
        }
    }
    for (int place = 0; place < count; ++place) {
        if (order[place] < 0) {
            order[place] = count - 1;
            break;
        }
    }

    for (int i = 0; i < count; ++i) {
        order[i] = m_pCommonData->m_tiers[tier]->m_members[order[i]]->m_character;
    }
}

/**
 * pongLadder::ComputeLadder @ 0x821152E8 | size: 0x308
 *
 * Note: a tier with too few characters is reported, but the search goes on
 * after its end.
 */
void pongLadder::ComputeLadder(int32_t character) {
    m_character = character;
    for (Match& match : m_matches) {
        match = Match();
    }

    const gdDifficultyLadder* const ladder = GetLadder();
    const int32_t rival = m_pCommonData->m_pRivalry->m_rivals[character]->m_rival;
    for (int i = 0; i < m_shuffledTiers.m_count; ++i) {
        ShuffleTier(i);
    }
    for (int i = 0; i < m_nextOfTier.m_count; ++i) {
        m_nextOfTier[i] = 0;
    }

    m_matchCount = ladder->m_matches.m_count;
    for (int i = 0; i < m_matchCount; ++i) {
        const gdLadderMatch* const match = ladder->m_matches[i];
        switch (match->m_opponentType) {
        case gdLadderMatch::OPPONENT_RIVAL:
            m_matches[i].m_opponent = rival;
            break;
        case gdLadderMatch::OPPONENT_TIER: {
            const int32_t tier = match->m_opponent;
            int32_t opponent;
            do {
                if (m_nextOfTier[tier] >= m_shuffledTiers[tier].m_count) {
                    rage_debugLog("pongLadder::ComputeLadder() - out of characters to choose from tier '%s'",
                                  m_pCommonData->m_tiers[tier]->m_pName);
                }
                opponent = m_shuffledTiers[tier][m_nextOfTier[tier]++];
            } while (opponent == character || opponent == rival);
            m_matches[i].m_opponent = opponent;
            break;
        }
        case gdLadderMatch::OPPONENT_CHARACTER:
            m_matches[i].m_opponent = match->m_opponent;
            break;
        default:
            rage_debugLog("pongLadder::ComputeLadder() - unknown opponent type '%d' for match '%d'",
                          match->m_opponentType, i + 1);
            break;
        }
    }

    gdCharData* const* const characters = g_pCharDataMgr->m_ppCharacters;
    for (int i = 0; i < m_matchCount; ++i) {
        const gdLadderMatch* const match = ladder->m_matches[i];
        switch (match->m_arenaType) {
        case gdLadderMatch::ARENA_HOME:
            m_matches[i].m_level = characters[character]->m_tournamentLevel;
            break;
        case gdLadderMatch::ARENA_RIVAL:
            m_matches[i].m_level = characters[rival]->m_tournamentLevel;
            break;
        case gdLadderMatch::ARENA_LEVEL:
            m_matches[i].m_level = match->m_arena;
            break;
        case gdLadderMatch::ARENA_OPPONENT:
            m_matches[i].m_level = characters[m_matches[match->m_arena].m_opponent]->m_tournamentLevel;
            break;
        default:
            rage_debugLog("pongLadder::ComputeLadder() - unknown arena type '%d' for match '%d'",
                          match->m_arenaType, i + 1);
            break;
        }
    }
    m_currentMatch = m_matchCount > 0 ? 0 : -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Progress
// ─────────────────────────────────────────────────────────────────────────────

/** pongLadder::IsTourneyFinal @ 0x821157A0 | size: 0xA8 */
bool pongLadder::IsTourneyFinal() const {
    if (m_currentMatch == m_matchCount - 1) {
        return true;
    }
    const gdDifficultyLadder* const ladder = GetLadder();
    return ladder->m_matches[m_currentMatch]->m_tourneyLevel != ladder->m_matches[m_currentMatch + 1]->m_tourneyLevel;
}

/** pongLadder::GetTourneyCount @ 0x82115848 | size: 0x68 */
int32_t pongLadder::GetTourneyCount() const {
    const gdDifficultyLadder* const ladder = GetLadder();
    int32_t count = 0;
    int32_t previousLevel = -1;
    for (int i = 0; i < ladder->m_matches.m_count; ++i) {
        const int32_t level = ladder->m_matches[i]->m_tourneyLevel;
        if (level != previousLevel) {
            ++count;
        }
        previousLevel = level;
    }
    return count;
}

/** pongLadder::GetTourney @ 0x821158B0 | size: 0xD8 */
bool pongLadder::GetTourney(int32_t& level, int32_t& type, int32_t tourney) const {
    const gdDifficultyLadder* const ladder = GetLadder();
    const gdLadderMatch* match = nullptr;
    if (tourney < 0) {
        match = ladder->m_matches[m_currentMatch];
    } else {
        int32_t number = 0;
        int32_t previousLevel = -1;
        for (int i = 0; i < ladder->m_matches.m_count && match == nullptr; ++i) {
            const int32_t matchLevel = ladder->m_matches[i]->m_tourneyLevel;
            if (matchLevel != previousLevel && i != 0) {
                ++number;
            }
            if (tourney <= number) {
                match = ladder->m_matches[i];
            }
            previousLevel = matchLevel;
        }
    }
    if (match == nullptr) {
        return false;
    }
    level = match->m_tourneyLevel;
    type = match->m_tourneyType;
    return true;
}

/** pongLadder::GetProgress @ 0x82115988 | size: 0xE8 */
bool pongLadder::GetProgress(int32_t& matchCount, int32_t& matchesWon, int32_t& tourney) const {
    const gdDifficultyLadder* const ladder = GetLadder();
    bool isFound = false;
    int32_t number = 0;
    int32_t currentNumber = -1;
    int32_t matchOfTourney = 0;
    int32_t previousLevel = -1;
    for (int i = 0; i < ladder->m_matches.m_count; ++i) {
        const int32_t level = ladder->m_matches[i]->m_tourneyLevel;
        if (level != previousLevel && i != 0) {
            ++number;
            matchOfTourney = 0;
        }
        if (i == m_currentMatch) {
            currentNumber = number;
        }
        if (currentNumber == number) {
            if (isFound) {
                ++matchCount;
            } else {
                isFound = true;
                matchCount = matchOfTourney + 1;
                matchesWon = matchOfTourney;
                tourney = number;
            }
        } else if (isFound) {
            break;
        }
        ++matchOfTourney;
        previousLevel = level;
    }
    return isFound;
}
