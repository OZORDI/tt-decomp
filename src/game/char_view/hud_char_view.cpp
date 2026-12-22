/**
 * hud_char_view.cpp — movie of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "charviewer" movie. pongCharViewContext in char_view.cpp drives it.
 */

#include "hud_char_view.hpp"

#include <cstdio>

#include "char_view_types.hpp"
#include "ui/hud_internal.hpp"

/** Sets an element of a two-dimensional array of a movie. @ 0x823F96D0, not decompiled */
extern void SinglesNetworkClient_96D0_g(FlashContext* movie, const char* arrayName, int row, int column,
                                        const FlashVariable* value);

namespace {

constexpr int kStatCount = 4;

struct Label {
    const char* m_stringId;
    const char* m_variable;
};

// In the order of m_labels.
const Label kLabels[12] = {
    {"stxt_charview_confirm", "t_confirm"},   {"stxt_charview_back", "t_back"},
    {"stxt_charview_clothes", "t_x_button"},  {"stxt_controls", "t_controls"},
    {"stxt_charview_rotate", "t_help_rotate"}, {"stxt_charview_pan", "t_help_pan"},
    {"stxt_zoom_in", "t_zoom_in"},            {"stxt_zoom_out", "t_zoom_out"},
    {"stxt_spin", "t_spin"},                  {"stxt_speed", "t_speed"},
    {"stxt_power", "t_power"},                {"stxt_accuracy", "t_accuracy"},
};

const Label kFactLabels[4] = {
    {"stxt_born", "t_born"},
    {"stxt_age", "t_age"},
    {"stxt_height", "t_height"},
    {"stxt_weight", "t_weight"},
};

template <size_t Size>
void LoadFact(const char* prefix, const char* characterName, char (&text)[Size]) {
    char stringId[0x20];
    snprintf(stringId, sizeof(stringId), "%s_%s", prefix, characterName);
    CopyLocalizedText(stringId, text, Size);
}

}  // namespace

/** hudCharViewScreen::hudCharViewScreen @ 0x82320A20 | size: 0x100. The texts are not cleared. */
hudCharViewScreen::hudCharViewScreen() {
    m_pMovieInfo = new FlashMovieInfo("charviewer", 500, 0x1400);
    m_unk08 = 1.0f;
}

/** hudCharViewScreen::~hudCharViewScreen @ 0x82320B70 | size: 0x6C */
hudCharViewScreen::~hudCharViewScreen() {
    delete m_pMovieInfo;
}

/** hudCharViewScreen::OnEnter @ 0x82320BE0 | size: 0x184 */
void hudCharViewScreen::OnEnter() {
    if (m_isFirstEntry) {
        AdvanceOneFrame();
    }

    {
        FlashLock lock(this);
        m_movieState = -1;
        FlashContext* const movie = GetFlashContext();
        FlashContext_SetInt(movie, "aspect", GetMovieAspect());
        FlashContext_SetInt(movie, "CMD_RESET", 1);

        if (m_isFirstEntry) {
            m_isFirstEntry = 0;
            LoadLabels();
            const GameCharacters* const game = GetGameCharacters();
            for (int i = 0; i < game->m_characterCount; ++i) {
                for (int stat = 0; stat < kStatCount; ++stat) {
                    FlashVariable value;
                    value.m_int = game->m_ppCharacters[i]->m_stats[stat];
                    value.m_type = FLASH_VARIABLE_INT;
                    SinglesNetworkClient_96D0_g(movie, "characterStats", i, stat, &value);
                }
            }
        }
    }

    m_isHelpShown = 0;
    AdvanceOneFrame();
}

/** hudCharViewScreen::LoadLabels @ 0x82321190 | size: 0x418 */
void hudCharViewScreen::LoadLabels() {
    for (int i = 0; i < 12; ++i) {
        CopyLocalizedText(kLabels[i].m_stringId, m_labels[i], sizeof(m_labels[i]));
        FlashContext_SetString(GetFlashContext(), kLabels[i].m_variable, m_labels[i]);
    }
    CopyLocalizedText("stxt_loading", m_loadingText, sizeof(m_loadingText));
    FlashContext_SetString(GetFlashContext(), "t_loading", m_loadingText);
    for (int i = 0; i < 4; ++i) {
        CopyLocalizedText(kFactLabels[i].m_stringId, m_factLabels[i], sizeof(m_factLabels[i]));
        FlashContext_SetString(GetFlashContext(), kFactLabels[i].m_variable, m_factLabels[i]);
    }
}

/** hudCharViewScreen::Update @ 0x82320D68 | size: 0x90 */
void hudCharViewScreen::Update() {
    constexpr float kFrameTime = 1.0f / 60.0f;  // @ 0x825CAF0C, writable in the original
    Advance(kFrameTime);

    FlashLock lock(this);
    if (const FlashVariable* state = FlashContext_FindVariable(GetFlashContext(), "CURRENT_STATE")) {
        m_movieState = FlashVariable_ToInt(state);
    }
}

/** hudCharViewScreen::GoToView @ 0x82320DF8 | size: 0xD0 */
void hudCharViewScreen::GoToView(int view) {
    FlashLock lock(this);
    FlashContext_SetInt(GetFlashContext(), "CMD_GOTO_VIEW", view);
    FlashContext_SetInt(GetFlashContext(), "CMD_SHOW_CONFIRM", 0);
    FlashContext_SetInt(GetFlashContext(), "CMD_SHOW_BACK", 0);
    FlashContext_SetInt(GetFlashContext(), "CMD_SHOW_X", 0);
}

/** hudCharViewScreen::ShowCharacter @ 0x82320EC8 | size: 0x250 */
void hudCharViewScreen::ShowCharacter(int character) {
    const char* const name = GetGameCharacters()->m_ppCharacters[character]->m_pInfo->m_costumeNames[0];
    LoadFact("name", name, m_name);
    LoadFact("strengths", name, m_strengths);
    LoadFact("born", name, m_born);
    LoadFact("age", name, m_age);
    LoadFact("height", name, m_height);
    LoadFact("weight", name, m_weight);

    FlashLock lock(this);
    FlashContext* const movie = GetFlashContext();
    FlashContext_SetString(movie, "t_name", m_name);
    FlashContext_SetInt(movie, "CHARACTER", character);
    FlashContext_SetString(movie, "t_strengths", m_strengths);
    FlashContext_SetString(movie, "t_born_desc", m_born);
    FlashContext_SetString(movie, "t_age_desc", m_age);
    FlashContext_SetString(movie, "t_height_desc", m_height);
    FlashContext_SetString(movie, "t_weight_desc", m_weight);
}

/** hudCharViewScreen::SetPartShown @ 0x82321118 | size: 0x74 */
void hudCharViewScreen::SetPartShown(const char* command, bool isShown) {
    FlashLock lock(this);
    FlashContext_SetInt(GetFlashContext(), command, isShown ? 2 : 0);
}

/** hudCharViewScreen::SetArrowsHidden @ 0x823215A8 | size: 0x74 */
void hudCharViewScreen::SetArrowsHidden(bool isHidden) {
    FlashLock lock(this);
    FlashContext_SetInt(GetFlashContext(), "arrows_alpha", isHidden ? 0 : 100);
}

void hudCharViewScreen::SetActiveController(int controller) {
    FlashLock lock(this);
    FlashContext_SetInt(GetFlashContext(), "ACTIVE_CONTROLLER", controller);
}

bool hudCharViewScreen::IsFadedOut() {
    FlashLock lock(this);
    // Without the variable the original compares an unset register.
    const FlashVariable* const fade = FlashContext_FindVariable(GetFlashContext(), "FADE");
    return fade != nullptr && FlashVariable_ToInt(fade) == 2;
}
