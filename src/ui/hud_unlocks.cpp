/**
 * hud_unlocks.cpp — what has been unlocked for each character
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "unlockable" movie. It has a page per character with the skills,
 * the medals and the state of the outfits and levels. In the front end the
 * player can look at all of it; after a match only the new items are shown.
 * pongUnlockContext drives it.
 */

#include "hud_internal.hpp"

#include <cstdio>
#include <cstring>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_stats_mgr.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/pong_controls.hpp"
#include "game/random_order.hpp"

extern ControllerRecords* g_pInputDataMgr;              // @ 0x8271A31C
extern "C" const int32_t g_defaultSlotCharacters[2];    // @ 0x825C76EC
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

constexpr int kNewItemPages = 5;        // entries of the movie's NEXT_PAGE and NEXT_ITEM
constexpr int kDialogUnlockedByCheat = 94;

/** Statistics of a character with one medal each; what they are for is not known. */
constexpr int kFirstMedalStat = 4;
constexpr int kMedalCount = 4;

/** Variable of the movie with the item states of a character, in the order of characters.xml. */
const char* const s_listNames[] = {
    "LIST_JESPER", "LIST_JUERGEN", "LIST_KUMI",   "LIST_HALEY", "LIST_LIU_PING", "LIST_LUC",
    "LIST_SOLAYMAN", "LIST_KARMEN", "LIST_JUNG_SOO", "LIST_MARK", "LIST_CASSIDY",
};  // @ 0x825C470C

/** In the front end; the flag has the name of the renderer's use of it. */
bool IsInFrontEnd() {
    return g_pShell->m_bClearColor != 0;
}

/** In the screens after a match. */
bool IsAfterMatch() {
    return g_pShell->m_bClearStencil != 0;
}

/** Whether a rule may still unlock something, so that its hint is worth giving. */
bool IsRuleAvailable(const gdUnlockRuleData* rule, int controller) {
    return rule->m_globalLimit < 0 || rule->m_useCounts[controller].m_total < rule->m_globalLimit;
}

}  // namespace

/** hudUnlocks::hudUnlocks @ 0x82315058 | size: 0x128 */
hudUnlocks::hudUnlocks() {
    m_bCloseRequested = false;
    m_bCloseSent = false;
    m_bDone = false;
    m_bFirstEnter = true;
    m_controller = 0;
    m_character = 0;
    m_selection = 0;
    m_pNames = nullptr;
    m_nameCount = 0;
    m_nameCapacity = 0;
    m_pMovieInfo = new FlashMovieInfo("unlockable", 2000, 0x1400);
    m_unk50 = 200.0f;
    m_sortKey = 3.0f;
}

/** hudUnlocks::~hudUnlocks @ 0x823151D0 (scalar deleting wrapper at 0x82315180) */
hudUnlocks::~hudUnlocks() {
    delete m_pMovieInfo;
}

void hudUnlocks::AllocateNames(int count) {
    m_pNames = count != 0 ? new NameText[count] : nullptr;
    m_nameCapacity = static_cast<uint16_t>(count);
    for (int i = 0; i < count; ++i) {
        ++m_nameCount;
    }
}

/** hudUnlocks::OnEnter @ 0x82315250 | size: 0x1F0 */
void hudUnlocks::OnEnter() {
    m_bCloseRequested = false;
    m_bCloseSent = false;
    m_bDone = false;
    m_character = -1;
    m_selection = -1;
    AdvanceOneFrame();

    {
        FlashLock lock(this);
        rage::swfCONTEXT* const movie = GetFlashContext();
        const bool isLoading = !IsInFrontEnd() && !IsAfterMatch();
        if (rage::swfVALUE* const variable = movie->FindOrAddVariable("LOADING")) {
            variable->m_bool = isLoading;
            variable->m_type = rage::SWF_VALUE_BOOL;
        }

        if (m_bFirstEnter) {
            m_bFirstEnter = false;
            EnableControllers();
            movie->SetInt("aspect", GetMovieAspect());
            LoadTexts(movie);
            for (int i = 0; i < g_pCharDataMgr->m_count; ++i) {
                const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[i];
                for (int k = 0; k < gdCharData::SKILL_COUNT; ++k) {
                    movie->SetArrayElement("characterStats", i, k, rage::swfVALUE(character->m_menuSkills[k]));
                }
            }
        }
        SelectFirst();
        UpdateList();
        movie->SetInt("resetUnlock", 1);
    }

    AdvanceOneFrame();
}

/** hudUnlocks::Update @ 0x82315440 | size: 0x158 */
void hudUnlocks::Update() {
    Advance(kFrameSeconds);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    // The original uses uninitialised stack words for variables that the movie does not have.
    int32_t character = 0;
    if (const rage::swfVALUE* variable = movie->FindVariable("STATE_CURRENT")) {
        character = variable->ToInt();
    }
    int32_t selection = 0;
    if (const rage::swfVALUE* variable = movie->FindVariable("CURRENT_SELECTION")) {
        selection = variable->ToInt();
    }
    if (character != m_character || selection != m_selection) {
        UpdateDetails(movie);
        m_character = character;
        m_selection = selection;
    }

    if (m_bCloseRequested && !m_bCloseSent) {
        movie->SetInt("STATE_CURRENT", -1);
        m_bCloseSent = true;
    }
    int32_t done = 0;
    if (const rage::swfVALUE* variable = movie->FindVariable("DONE")) {
        done = variable->ToInt();
    }
    m_bDone = done > 0;
}

/** hudUnlocks::UpdateDetails @ 0x82315598 | size: 0x54C */
void hudUnlocks::UpdateDetails(rage::swfCONTEXT* movie) {
    int32_t state = 0;
    if (const rage::swfVALUE* variable = movie->FindVariable("STATE_CURRENT")) {
        state = variable->ToInt();
    }
    if (state < 0 || state >= g_pCharDataMgr->m_count) {
        return;
    }
    int32_t selection = state;      // the original reads both into the same variable
    movie->ReadInt("CURRENT_SELECTION", &selection);

    const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[state];
    const char* const characterName = character->m_pCreature->m_modelNames[0][0];
    const char* name = nullptr;
    int group = -1;
    if (selection == SELECTION_CHARACTER) {
        group = UNLOCK_GROUP_CHARACTERS;
        name = characterName;
    } else if (selection >= SELECTION_FIRST_OUTFIT && selection <= SELECTION_LAST_OUTFIT) {
        group = UNLOCK_GROUP_OUTFITS;
        name = character->m_pCreature->m_modelNames[0][selection - SELECTION_FIRST_OUTFIT];
    } else if (selection == SELECTION_FIRST_LEVEL) {
        group = UNLOCK_GROUP_LEVELS;
        name = character->m_arenaLevel >= 0 ? character->m_pArenaLevelName : character->m_pHomeLevelName;
    } else if (selection == SELECTION_SECOND_LEVEL) {
        group = UNLOCK_GROUP_LEVELS;
        name = character->m_pHomeLevelName;
    }
    char text[32];
    if (name != nullptr) {
        size_t length = 0;
        for (; length < sizeof(text) - 1 && name[length] != '\0'; ++length) {
            text[length] = name[length];
        }
        text[length] = '\0';
    }

    // With another selection the original goes on with the group before the first and an
    // uninitialised name. The movie has no such entries.
    bool addsViewerReminder = false;
    const gdUnlockItemData* const item = g_pUnlockMgr->GetGroup(group)->FindItem(text);
    if (item == nullptr) {
        // Outfits without rules. The first two come with the character.
        bool isUnknown = true;
        if ((selection == SELECTION_FIRST_OUTFIT || selection == SELECTION_FIRST_OUTFIT + 1) &&
            g_pUnlockMgr->IsLocked(m_controller, UNLOCK_GROUP_CHARACTERS, characterName)) {
            CopyLocalizedText("hint_unlock_outfitab", m_methodText, sizeof(m_methodText));
            isUnknown = false;
        }
        if (isUnknown) {
            m_methodText[0] = '\0';
            m_unlockedText[0] = '\0';
        }
        addsViewerReminder = selection == SELECTION_CHARACTER;
    } else if (item->m_states[m_controller].m_bLocked && !lbl_825C5EC8[CHEAT_EVERYTHING_UNLOCKED].m_bEntered) {
        // Give the hint of any rule that can still unlock it.
        bool hasHint = false;
        for (int i = 0; i < item->m_rules.m_count && !hasHint; ++i) {
            const gdUnlockRuleData* const rule = item->m_rules[i]->m_pRule;
            hasHint = rule->m_pHint != nullptr && IsRuleAvailable(rule, m_controller);
        }
        if (hasHint) {
            const char* hint = nullptr;
            while (hint == nullptr) {
                const gdUnlockRuleData* const rule = item->m_rules[NextRandom() % item->m_rules.m_count]->m_pRule;
                if (rule->m_pHint != nullptr && IsRuleAvailable(rule, m_controller)) {
                    hint = rule->m_pHint;
                }
            }
            CopyLocalizedText(hint, m_methodText, sizeof(m_methodText));
        } else {
            rage_debugLog("No rule hints available to unlock [%s], group [%d]", item->m_pName, group);
            m_methodText[0] = '\0';
        }
    } else {
        const gdUnlockItemData::State& itemState = item->m_states[m_controller];
        const int dialogId = itemState.m_bLocked ? kDialogUnlockedByCheat : itemState.m_dialogId;
        snprintf(text, sizeof(text), "dialog_%d", dialogId);
        CopyLocalizedText(text, m_methodText, sizeof(m_methodText));
        CopyLocalizedText("stxt_unlocked", m_unlockedText, sizeof(m_unlockedText));
        addsViewerReminder = selection == SELECTION_CHARACTER;
    }

    if (addsViewerReminder) {
        // The limit of the original is the size of the buffer, not what is left of it.
        if (m_methodText[0] != '\0') {
            strncat(m_methodText, "\r", sizeof(m_methodText));
        }
        char reminder[kMethodTextSize];
        CopyLocalizedText("stxt_viewer_reminder", reminder, sizeof(reminder));
        strncat(m_methodText, reminder, sizeof(m_methodText));
    }
    movie->SetString("t_unlock_method", m_methodText);
    movie->SetString("t_unlocked", m_unlockedText);
}

/** hudUnlocks::UpdateList @ 0x82315AE8 | size: 0x474 */
void hudUnlocks::UpdateList() {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("ACTIVE_CONTROLLER", m_controller);

    const rage::swfVALUE* const names = movie->FindVariable("charNames");
    const rage::swfVALUE* const medals = movie->FindVariable("LIST_MEDALS");
    const int count = g_pCharDataMgr->m_count;
    for (int i = 0; i < count; ++i) {
        const rage::swfVALUE& list = *movie->FindVariable(s_listNames[i]);
        rage::swfVALUE characterMedals;
        medals->ToObject()->GetMember(rage::swfVALUE(static_cast<int32_t>(i)), characterMedals);

        const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[i];
        const gdCrData* const creature = character->m_pCreature;
        const char* const* const modelNames = creature->m_modelNames[0];
        const ItemState characterState = GetItemState(UNLOCK_GROUP_CHARACTERS, modelNames[0]);
        SetElement(list, SELECTION_CHARACTER, rage::swfVALUE(static_cast<int32_t>(characterState)));

        for (int k = 0; k < kMedalCount; ++k) {
            const gdStatsOfflineCharacter* const stats = g_pStatsMgr->m_controllers[m_controller].m_pOfflineCharacter;
            const bool hasMedal = stats->m_pCharacters[i][kFirstMedalStat + k].m_int > 0;
            characterMedals.ToObject()->SetMember(rage::swfVALUE(static_cast<int32_t>(k)),
                                                  rage::swfVALUE(static_cast<int32_t>(hasMedal)));
        }

        char* const nameText = m_pNames[i].m_text;
        if (characterState == ITEM_LOCKED) {
            CopyLocalizedText("stxt_label_locked", nameText, kTextSize);
        } else {
            char stringId[32];
            snprintf(stringId, sizeof(stringId), "name_%s", modelNames[0]);
            CopyLocalizedText(stringId, nameText, kTextSize);
        }
        SetElement(*names, i, rage::swfVALUE(static_cast<const char*>(nameText)));

        for (int k = 0; k < creature->m_variationCount; ++k) {
            const ItemState state = characterState == ITEM_LOCKED
                                        ? ITEM_LOCKED
                                        : GetItemState(UNLOCK_GROUP_OUTFITS, modelNames[k]);
            SetElement(list, SELECTION_FIRST_OUTFIT + k, rage::swfVALUE(static_cast<int32_t>(state)));
        }

        int next = SELECTION_FIRST_LEVEL;
        if (character->m_arenaLevel >= 0) {
            const ItemState state = GetItemState(UNLOCK_GROUP_LEVELS, character->m_pArenaLevelName);
            SetElement(list, next++, rage::swfVALUE(static_cast<int32_t>(state)));
        }
        const ItemState state = GetItemState(UNLOCK_GROUP_LEVELS, character->m_pHomeLevelName);
        SetElement(list, next, rage::swfVALUE(static_cast<int32_t>(state)));
    }
    UpdateDetails(movie);
}

/** hudUnlocks::LoadTexts @ 0x82315F60 | size: 0x2BC */
void hudUnlocks::LoadTexts(rage::swfCONTEXT* movie) {
    SetLocalizedText(movie, "t_spin", "stxt_spin", m_spinText);
    SetLocalizedText(movie, "t_speed", "stxt_speed", m_speedText);
    SetLocalizedText(movie, "t_power", "stxt_power", m_powerText);
    SetLocalizedText(movie, "t_accuracy", "stxt_accuracy", m_accuracyText);
    SetLocalizedText(movie, "t_unlockables", "stxt_unlockables", m_unlockablesText);
    SetLocalizedText(movie, "t_back", "stxt_back", m_backText);
    SetLocalizedText(movie, "t_next_page", "stxt_next_page", m_nextPageText);
    SetLocalizedText(movie, "t_previous_page", "stxt_previous_page", m_previousPageText);
    SetLocalizedText(movie, "t_unlocked", "stxt_unlocked", m_unlockedText);
    SetLocalizedText(movie, "t_locked", "stxt_locked", m_lockedText);
    SetLocalizedText(movie, "t_next", "stxt_next_unlocked_item", m_nextItemText);
    SetLocalizedText(movie, "t_continue", "stxt_continue", m_continueText);
}

/** hudUnlocks::SelectFirst @ 0x82316220 | size: 0x3DC */
void hudUnlocks::SelectFirst() {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("POST_GAME", IsAfterMatch());

    if (!IsAfterMatch()) {
        int player = -1;
        for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
            if (g_pInputDataMgr->m_playerControllers[i] == m_controller) {
                player = i;
                break;
            }
        }
        if (!IsInFrontEnd() && player >= 0) {
            SelectCharacter(g_pGameData->m_players[player].m_character);
        } else {
            SelectCharacter(g_defaultSlotCharacters[0]);
        }
        return;
    }

    const rage::swfVALUE* const pages = movie->FindVariable("NEXT_PAGE");
    const rage::swfVALUE* const items = movie->FindVariable("NEXT_ITEM");
    int count = 0;
    const auto addIfNew = [&](int group, const char* name, int character, int selection) {
        const gdUnlockItemData* const item = g_pUnlockMgr->GetGroup(group)->FindItem(name);
        if (item == nullptr || item->m_states[m_controller].m_bLocked || !item->m_states[m_controller].m_bNew) {
            return;
        }
        SetElement(*pages, count, rage::swfVALUE(static_cast<int32_t>(character)));
        SetElement(*items, count, rage::swfVALUE(static_cast<int32_t>(selection)));
        ++count;
    };

    const int characterCount = g_pCharDataMgr->m_count;
    for (int i = 0; i < characterCount && count < kNewItemPages; ++i) {
        const gdCharData* const character = g_pCharDataMgr->m_ppCharacters[i];
        const char* const* const modelNames = character->m_pCreature->m_modelNames[0];
        addIfNew(UNLOCK_GROUP_CHARACTERS, modelNames[0], i, SELECTION_CHARACTER);

        int selection = SELECTION_FIRST_LEVEL;
        for (int k = 0; k < 2 && count < kNewItemPages; ++k) {
            const char* const level = k == 0 ? character->m_pArenaLevelName : character->m_pHomeLevelName;
            if (level != nullptr) {
                addIfNew(UNLOCK_GROUP_LEVELS, level, i, selection++);
            }
        }
        const int outfitCount = character->m_pCreature->m_variationCount;
        for (int k = 0; k < outfitCount && count < kNewItemPages; ++k) {
            addIfNew(UNLOCK_GROUP_OUTFITS, modelNames[k], i, SELECTION_FIRST_OUTFIT + k);
        }
    }
    for (; count < kNewItemPages; ++count) {
        SetElement(*pages, count, rage::swfVALUE(static_cast<int32_t>(-1)));
    }
}

/** hudUnlocks::SelectCharacter @ 0x82316600 | size: 0x88 */
void hudUnlocks::SelectCharacter(int character) {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("STATE_CURRENT", character);
    movie->SetInt("CURRENT_SELECTION", SELECTION_CHARACTER);
}

/** hudUnlocks::GetItemState @ 0x82316688 | size: 0xEC */
hudUnlocks::ItemState hudUnlocks::GetItemState(int group, const char* name) const {
    if (!IsAfterMatch()) {
        return g_pUnlockMgr->IsLocked(m_controller, group, name) ? ITEM_LOCKED : ITEM_UNLOCKED;
    }
    const gdUnlockItemData* const item = g_pUnlockMgr->GetGroup(group)->FindItem(name);
    if (item == nullptr) {
        return ITEM_UNLOCKED;
    }
    const gdUnlockItemData::State& state = item->m_states[m_controller];
    if (state.m_bLocked && !lbl_825C5EC8[CHEAT_EVERYTHING_UNLOCKED].m_bEntered) {
        return ITEM_LOCKED;
    }
    return state.m_bNew ? ITEM_NEW : ITEM_UNLOCKED;
}
