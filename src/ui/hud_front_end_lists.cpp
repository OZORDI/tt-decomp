/**
 * hud_front_end_lists.cpp — the characters, outfits and levels that can be chosen in the main menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "hud_front_end.hpp"

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/gd_unlock_data.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/data/player_slots.hpp"
#include "game/network/pong_gamer_settings.hpp"
#include "game/random_order.hpp"
#include "hud_internal.hpp"

extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
extern "C" const int32_t g_defaultSlotCharacters[2];    // @ 0x825C76EC
extern bool pongLiveManager_IsGamerSignedIn(const void* gamer);    // @ 0x823695A8

namespace {

using rage::swfCONTEXT;
using rage::swfVALUE;

constexpr int kLoadedStream = 1;
constexpr int kFirstLevel = 4;              // chosen when the level of the last match cannot be chosen
enum Difficulty { DIFFICULTY_EASY = 0, DIFFICULTY_MEDIUM = 1, DIFFICULTY_HARD = 2 };

uint8_t ToByte(float value) {
    const float limited = value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    return static_cast<uint8_t>(static_cast<int32_t>(limited * 255.0f));
}

/** A colour in 32 bits: alpha 255, then red, green and blue. */
struct PackedColor {
    explicit PackedColor(const vec3& color);
    uint32_t m_value;
};

/** PackedColor::PackedColor @ 0x8223F758 | size: 0xE8 */
PackedColor::PackedColor(const vec3& color)
    : m_value(0xFF000000u | ToByte(color.x) << 16 | ToByte(color.y) << 8 | ToByte(color.z)) {}

}  // namespace

/** GetPreferredDifficulty @ 0x82329118 | size: 0xE0 */
int32_t GetPreferredDifficulty(int controller) {
    if (controller < kControllerCount) {
        const LiveManagerUnlocks::Gamer* const gamer = &g_pLiveManager->m_gamers[controller];
        if (gamer != nullptr && pongLiveManager_IsGamerSignedIn(gamer)) {
            switch (gamer->m_settings.GetDifficulty()) {
            case GamerSettings::DIFFICULTY_NORMAL:
                return DIFFICULTY_MEDIUM;
            case GamerSettings::DIFFICULTY_EASY:
                return DIFFICULTY_EASY;
            case GamerSettings::DIFFICULTY_HARD:
                return DIFFICULTY_HARD;
            default:
                rage_debugLog("Gamer Profile Difficulty: Unknown(%d)", DIFFICULTY_MEDIUM);
                break;
            }
        }
    }
    return DIFFICULTY_MEDIUM;
}

/** hudFrontEnd::IsLocked @ 0x82329D08 | size: 0x60. With two players all profiles count. */
bool hudFrontEnd::IsLocked(int group, const char* name) const {
    const int32_t controller = g_pInputDataMgr->m_activeIndex;
    if (m_playerCount > 1 || static_cast<uint32_t>(controller) >= kControllerCount) {
        return g_pUnlockMgr->IsLockedForAll(group, name);
    }
    return g_pUnlockMgr->IsLocked(controller, group, name);
}

// ─────────────────────────────────────────────────────────────────────────────
// Lists
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::UpdateLists @ 0x823291F8 | size: 0x1D8. After something may have been unlocked. */
void hudFrontEnd::UpdateLists() {
    GetFlashContext()->SetInt("charViewerLocked", 0);
    const bool isAllStarLocked = IsLocked(UNLOCK_GROUP_GAME_MODES, "allstar");
    GetFlashContext()->SetInt("GLOBAL_LOCK_TOURNEYS", isAllStarLocked ? 1 : 0);

    MakeCharacterList();
    if (m_playerCount > 0) {
        for (int player = 0; player < kPlayerCount; ++player) {
            if (player < m_playerCount && m_characterEntries[player] < m_characters.GetCount() - 1) {
                if (!ChooseCharacter(player, g_pGameData->m_players[player].m_character)) {
                    ChooseCharacter(player, g_defaultSlotCharacters[player]);
                }
            } else {
                m_characterEntries[player] = m_characters.GetCount() - 1;
            }
        }
        for (int player = 0; player < kPlayerCount; ++player) {
            const PlayerManagerView* const manager = GetPlayerManager();
            ShowVariations(player, manager->m_streams[manager->m_slotPlayers[player]][kLoadedStream].m_variation);
        }
    }

    MakeLevelList();
    if (m_levelEntry < m_levels.GetCount() - 1) {
        if (!ChooseLevel(g_pGameData->m_level)) {
            ChooseLevel(kFirstLevel);
        }
    } else {
        m_levelEntry = m_levels.GetCount() - 1;
    }
    m_bUnlocksChanged = false;
}

/** hudFrontEnd::MakeCharacterList @ 0x823293D0 | size: 0x310. The locked ones come last. */
void hudFrontEnd::MakeCharacterList() {
    bool isRandom[kPlayerCount];
    for (int player = 0; player < kPlayerCount; ++player) {
        isRandom[player] = m_characterEntries[player] >= 0 && m_characterEntries[player] >= m_characters.GetCount() - 1;
    }
    m_characters.Resize(0);
    AddCharacters(false);
    AddCharacters(true);
    Entry& random = m_characters.Append();
    random.m_bLocked = false;
    random.m_index = g_pCharDataMgr->m_count;
    for (int player = 0; player < kPlayerCount; ++player) {
        if (isRandom[player]) {
            m_characterEntries[player] = m_characters.GetCount() - 1;
        }
    }

    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const swfVALUE* const ids = movie->FindVariable("GLOBAL_CHARACTER_IDS");
    const swfVALUE* const locks = movie->FindVariable("GLOBAL_CHARACTER_SELECT_LOCKED");
    const int count = m_characters.GetCount();
    for (int i = 0; i < count; ++i) {
        SetElement(*ids, i, swfVALUE(m_characters[i].m_index));
        SetElement(*locks, i, swfVALUE(m_characters[i].m_bLocked ? 1 : 0));
    }
    movie->SetInt("GLOBAL_CHARACTER_IDS_SIZE", count);
}

/** hudFrontEnd::AddCharacters @ 0x823296E0 | size: 0x100. A boss is kept secret while he is locked. */
void hudFrontEnd::AddCharacters(bool locked) {
    const int32_t count = g_pCharDataMgr->m_count;
    for (int i = 0; i < count; ++i) {
        const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[i];
        const bool isLocked = IsLocked(UNLOCK_GROUP_CHARACTERS, character->m_pCreature->m_modelNames[0][0]);
        if ((isLocked && character->m_bIsBoss) || isLocked != locked) {
            continue;
        }
        Entry& entry = m_characters.Append();
        entry.m_index = i;
        entry.m_bLocked = isLocked;
    }
}

/** hudFrontEnd::MakeLevelList @ 0x823297E0 | size: 0x1F0 */
void hudFrontEnd::MakeLevelList() {
    const bool isRandom = m_levelEntry >= 0 && m_levelEntry >= m_levels.GetCount() - 1;
    m_levels.Resize(0);
    AddLevels(false);
    AddLevels(true);
    Entry& random = m_levels.Append();
    random.m_bLocked = false;
    random.m_index = g_pLevelDataManager->m_selectableCount;
    if (isRandom) {
        m_levelEntry = m_levels.GetCount() - 1;
    }

    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const swfVALUE* const ids = movie->FindVariable("GLOBAL_LEVEL_IDS");
    const swfVALUE* const locks = movie->FindVariable("GLOBAL_LEVEL_SELECT_LOCKED");
    const int count = m_levels.GetCount();
    for (int i = 0; i < count; ++i) {
        SetElement(*ids, i, swfVALUE(m_levels[i].m_index));
        SetElement(*locks, i, swfVALUE(m_levels[i].m_bLocked ? 1 : 0));
    }
    movie->SetInt("GLOBAL_LEVEL_IDS_SIZE", count);
}

/** hudFrontEnd::AddLevels @ 0x823299D0 | size: 0xF0 */
void hudFrontEnd::AddLevels(bool locked) {
    const int32_t count = g_pLevelDataManager->m_levelCount;
    for (int i = 0; i < count; ++i) {
        const gdLevelData* const level = g_pLevelDataManager->GetLevel(i);
        if (!level->m_bIsSelectable) {
            continue;
        }
        const bool isLocked = IsLocked(UNLOCK_GROUP_LEVELS, level->m_pName);
        if (isLocked != locked) {
            continue;
        }
        Entry& entry = m_levels.Append();
        entry.m_index = i;
        entry.m_bLocked = isLocked;
    }
}

/** hudFrontEnd::ChooseCharacter @ 0x82329B28 | size: 0xA0. False if he is locked or not there; the first one then. */
bool hudFrontEnd::ChooseCharacter(int player, int32_t character) {
    for (int i = 0; i < m_characters.GetCount() - 1; ++i) {
        if (m_characters[i].m_index == character && !m_characters[i].m_bLocked) {
            m_characterEntries[player] = i;
            ShowCharacterChoice(player, false);
            return true;
        }
    }
    m_characterEntries[player] = 0;
    return false;
}

/** hudFrontEnd::ChooseLevel @ 0x82329BC8 | size: 0x90 */
bool hudFrontEnd::ChooseLevel(int32_t level) {
    for (int i = 0; i < m_levels.GetCount() - 1; ++i) {
        if (m_levels[i].m_index == level && !m_levels[i].m_bLocked) {
            m_levelEntry = i;
            ShowLevelChoice();
            return true;
        }
    }
    m_levelEntry = 0;
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// Random choices
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::ResolveRandomCharacter @ 0x82325948 | size: 0xF0 */
void hudFrontEnd::ResolveRandomCharacter(int player) {
    if (m_characterEntries[player] < m_characters.GetCount() - 1) {
        return;
    }
    do {
        m_characterEntries[player] = NextRandom() % (m_characters.GetCount() - 1);
    } while (m_characters[m_characterEntries[player]].m_bLocked);
    g_pGameData->CalculateVariation(player, m_characters[m_characterEntries[player]].m_index, 1,
                                 gdGameData::VARIATION_RANDOM);
    m_characterEntries[player] = m_characters.GetCount() - 1;
}

/** hudFrontEnd::ResolveRandomLevel @ 0x82325A38 | size: 0xD4 */
void hudFrontEnd::ResolveRandomLevel() {
    const bool isRandom = m_levelEntry >= m_levels.GetCount() - 1;
    if (isRandom) {
        do {
            m_levelEntry = NextRandom() % (m_levels.GetCount() - 1);
        } while (m_levels[m_levelEntry].m_bLocked);
    }
    g_pGameData->m_level = m_levels[m_levelEntry].m_index;
    if (isRandom) {
        m_levelEntry = m_levels.GetCount() - 1;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Outfits
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::ChooseVariation @ 0x82329C58 | size: 0xB0. Nobody is in the way of a player who is alone. */
void hudFrontEnd::ChooseVariation(int player, int choice) {
    if (m_playerCount == 1 || m_characterEntries[1 - player] >= m_characters.GetCount() - 1) {
        g_pGameData->m_players[1 - player].m_variation = -1;
    }
    g_pGameData->CalculateVariation(player, m_characters[m_characterEntries[player]].m_index, 1, choice);
    ShowVariations(player, g_pGameData->m_players[player].m_variation);
}

/** hudFrontEnd::ShowVariations @ 0x823252F8 | size: 0x1B8 */
void hudFrontEnd::ShowVariations(int player, int variation) {
    const int32_t character = m_characters[m_characterEntries[player]].m_index;
    if (character < 0 || character >= g_pCharDataMgr->m_count) {
        return;
    }
    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    const gdCrData* const creature = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature;
    const int32_t count = creature->m_variationCount;
    char statesName[0x20];
    char colorsName[0x20];
    rage_snprintf(statesName, sizeof(statesName), "GLOBAL_VARIANT_STATES_%d", player);
    rage_snprintf(colorsName, sizeof(colorsName), "GLOBAL_VARIANT_COLORS_%d", player);
    const swfVALUE* const states = movie->FindVariable(statesName);
    const swfVALUE* const colors = movie->FindVariable(colorsName);
    enum { STATE_NONE = -1, STATE_FREE = 0, STATE_WORN = 1 };
    for (int i = 0; i < gdCrData::kMaxVariations; ++i) {
        int32_t state = STATE_NONE;
        if (i < count && !IsLocked(UNLOCK_GROUP_OUTFITS, creature->m_modelNames[0][i])) {
            state = variation == i ? STATE_WORN : STATE_FREE;
        }
        SetElement(*states, i, swfVALUE(state));
        SetElement(*colors, i, swfVALUE(static_cast<int32_t>(PackedColor(creature->m_modelColors[i]).m_value)));
    }
}

/** hudFrontEnd::ShowCharacter @ 0x82329AC0 | size: 0x68 */
void hudFrontEnd::ShowCharacter(int player, bool isImmediate) {
    if (m_characterEntries[player] >= m_characters.GetCount() - 1) {
        return;
    }
    m_fades[player].m_bShown = true;
    m_fades[player].m_unk08 = false;
    if (isImmediate) {
        m_fades[player].m_alpha = 0.0f;
        m_fades[player].m_unk0C = 1.0f;
    }
}
