/**
 * hud_char_view.cpp — movie of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "charviewer" movie. pongCharViewContext in char_view.cpp drives it.
 */

#include "hud_char_view.hpp"

#include <cstdio>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "ui/hud_internal.hpp"
#include "rage/time_manager.hpp"

namespace {

constexpr int kStatCount = 4;

template <size_t Size>
void LoadFact(const char* format, const char* characterName, char (&text)[Size]) {
    char stringId[0x20];
    snprintf(stringId, sizeof(stringId), format, characterName);
    CopyLocalizedText(stringId, text, Size);
}

}  // namespace

/** hudCharViewScreen::hudCharViewScreen @ 0x82320A20 | size: 0x100. The texts are not cleared. */
hudCharViewScreen::hudCharViewScreen() {
    SetMovie("charviewer", 500, 500, 500, 500, 0x1400);
    m_sortKey = 1.0f;
}

/** hudCharViewScreen::~hudCharViewScreen @ 0x82320B70, deleting destructor @ 0x82320B20 | size: 0x6C */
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
        rage::swfCONTEXT* const movie = GetFlashContext();
        movie->SetInt("aspect", GetMovieAspect());
        movie->SetInt("CMD_RESET", 1);

        if (m_isFirstEntry) {
            m_isFirstEntry = 0;
            LoadLabels();
            for (int i = 0; i < g_pCharDataMgr->m_count; ++i) {
                const int32_t* const skills = g_pCharDataMgr->m_ppCharacters[i]->m_menuSkills;
                for (int stat = 0; stat < kStatCount; ++stat) {
                    movie->SetArrayElement("characterStats", i, stat, rage::swfVALUE(skills[stat]));
                }
            }
        }
    }

    m_isHelpShown = 0;
    AdvanceOneFrame();
}

/** hudCharViewScreen::LoadLabels @ 0x82321190 | size: 0x418 */
void hudCharViewScreen::LoadLabels() {
    LoadLabel("stxt_charview_confirm", "t_confirm", m_confirmLabel);
    LoadLabel("stxt_charview_back", "t_back", m_backLabel);
    LoadLabel("stxt_charview_clothes", "t_x_button", m_clothesLabel);
    LoadLabel("stxt_controls", "t_controls", m_controlsLabel);
    LoadLabel("stxt_zoom_in", "t_zoom_in", m_zoomInLabel);
    LoadLabel("stxt_zoom_out", "t_zoom_out", m_zoomOutLabel);
    LoadLabel("stxt_charview_rotate", "t_help_rotate", m_rotateLabel);
    LoadLabel("stxt_charview_pan", "t_help_pan", m_panLabel);
    LoadLabel("stxt_spin", "t_spin", m_spinLabel);
    LoadLabel("stxt_speed", "t_speed", m_speedLabel);
    LoadLabel("stxt_power", "t_power", m_powerLabel);
    LoadLabel("stxt_accuracy", "t_accuracy", m_accuracyLabel);
    LoadLabel("stxt_loading", "t_loading", m_loadingText);
    LoadLabel("stxt_born", "t_born", m_bornLabel);
    LoadLabel("stxt_age", "t_age", m_ageLabel);
    LoadLabel("stxt_height", "t_height", m_heightLabel);
    LoadLabel("stxt_weight", "t_weight", m_weightLabel);
}

/** hudCharViewScreen::Update @ 0x82320D68 | size: 0x90 */
void hudCharViewScreen::Update() {
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    if (const rage::swfVALUE* state = GetFlashContext()->FindVariable("CURRENT_STATE")) {
        m_movieState = state->ToInt();
    }
}

/** hudCharViewScreen::GoToView @ 0x82320DF8 | size: 0xD0 */
void hudCharViewScreen::GoToView(int view) {
    FlashLock lock(this);
    GetFlashContext()->SetInt("CMD_GOTO_VIEW", view);
    GetFlashContext()->SetInt("CMD_SHOW_CONFIRM", 0);
    GetFlashContext()->SetInt("CMD_SHOW_BACK", 0);
    GetFlashContext()->SetInt("CMD_SHOW_X", 0);
}

/** hudCharViewScreen::ShowCharacter @ 0x82320EC8 | size: 0x250 */
void hudCharViewScreen::ShowCharacter(int character) {
    const char* const name = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0];
    LoadFact("name_%s", name, m_name);
    LoadFact("strengths_%s", name, m_strengths);
    LoadFact("born_%s", name, m_born);
    LoadFact("age_%s", name, m_age);
    LoadFact("height_%s", name, m_height);
    LoadFact("weight_%s", name, m_weight);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetString("t_name", m_name);
    movie->SetInt("CHARACTER", character);
    movie->SetString("t_strengths", m_strengths);
    movie->SetString("t_born_desc", m_born);
    movie->SetString("t_age_desc", m_age);
    movie->SetString("t_height_desc", m_height);
    movie->SetString("t_weight_desc", m_weight);
}

/** hudCharViewScreen::SetPartShown @ 0x82321118 | size: 0x74 */
void hudCharViewScreen::SetPartShown(const char* command, bool isShown) {
    FlashLock lock(this);
    GetFlashContext()->SetInt(command, isShown ? 2 : 0);
}

/** hudCharViewScreen::SetArrowsHidden @ 0x823215A8 | size: 0x74 */
void hudCharViewScreen::SetArrowsHidden(bool isHidden) {
    FlashLock lock(this);
    GetFlashContext()->SetInt("arrows_alpha", isHidden ? 0 : 100);
}

void hudCharViewScreen::SetActiveController(int controller) {
    FlashLock lock(this);
    GetFlashContext()->SetInt("ACTIVE_CONTROLLER", controller);
}

bool hudCharViewScreen::IsFadedOut() {
    FlashLock lock(this);
    // Without the variable the original compares an unset register.
    const rage::swfVALUE* const fade = GetFlashContext()->FindVariable("FADE");
    return fade != nullptr && fade->ToInt() == 2;
}
