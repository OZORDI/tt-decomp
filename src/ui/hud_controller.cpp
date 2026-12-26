/**
 * hud_controller.cpp — picture of a controller with the use of every button
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "controller" movie. Menus and training screens ask for it through
 * a variable of their own movies, see hudFlashBase::UpdateControllerScreen.
 */

#include "hud_internal.hpp"
#include "rage/time_manager.hpp"

#include <cstdio>

/** hudController::hudController @ 0x8231ED70 | size: 0xF8 */
hudController::hudController() {
    SetMovie("controller", 400, 400, 400, 400, 0x1400);
    m_reservedBeforeControllers = 200.0f;
    m_sortKey = 6.0f;
}

/** hudController::~hudController @ 0x8231EEB8, deleting destructor @ 0x8231EE68 */
hudController::~hudController() {
    delete m_pMovieInfo;
}

/** hudController::OnEnter @ 0x8231EF28 | size: 0xA8 */
void hudController::OnEnter() {
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    GetFlashContext()->SetInt("aspect", GetMovieAspect());
}

/** hudController::Show @ 0x8231EFF0 | size: 0xFC */
void hudController::Show(int page, int x, int y, int scale) {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("show", 1);
    movie->SetInt("update_position", 1);
    movie->SetInt("controller_x", x);
    movie->SetInt("controller_y", y);
    movie->SetInt("controller_scale", scale);
    SetPage(page);
}

void hudController::Hide() {
    FlashLock lock(this);
    GetFlashContext()->SetInt("show", 0);
}

/** hudController::SetPage @ 0x8231F0F0 | size: 0x108 */
void hudController::SetPage(int page) {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("update_config", 1);
    for (int i = 0; i < kLabelCount; ++i) {
        char stringId[32];
        snprintf(stringId, sizeof(stringId), "ctrl_%d_label_%d", page, i);
        CopyLocalizedText(stringId, m_labels[i], kLabelSize);
        movie->SetArrayElement("t_labels", i, rage::swfVALUE(static_cast<const char*>(m_labels[i])));
    }
}

bool hudController::IsShown() {
    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    // The original tests an uninitialised stack word when the movie does not have the variables.
    int32_t value = 0;
    if (const rage::swfVALUE* show = movie->FindVariable("show")) {
        value = show->ToInt();
    }
    if (value > 0) {
        return true;
    }
    value = 0;
    movie->ReadInt("controller_alpha", &value);
    return value > 0;
}
