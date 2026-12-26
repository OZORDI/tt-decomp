/**
 * hud_shell.cpp — small messages on top of every screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "shell" movie: a ring of lights with a text, which tells for
 * example that a game is being saved. pongShellContext drives it.
 */

#include "hud_internal.hpp"
#include "rage/time_manager.hpp"

/** hudShell::hudShell @ 0x82316778 | size: 0x108 */
hudShell::hudShell() {
    SetMovie("shell", 400, 400, 400, 400, 0x1400);
    m_reservedBeforeControllers = 200.0f;
    m_sortKey = 7.0f;
    m_bAnimating = false;
    m_bEnabled = true;
}

/** hudShell::~hudShell @ 0x823168D0, deleting destructor @ 0x82316880 */
hudShell::~hudShell() {
    delete m_pMovieInfo;
}

/** hudShell::OnEnter @ 0x82316940 | size: 0xDC */
void hudShell::OnEnter() {
    if (!m_bEnabled) {
        return;
    }
    AdvanceOneFrame();
    {
        FlashLock lock(this);
        rage::swfCONTEXT* const movie = GetFlashContext();
        movie->SetInt("aspect", GetMovieAspect());
        movie->SetInt("reset", 1);
    }
    for (int i = 0; i < 3; ++i) {
        AdvanceOneFrame();
    }
}

/** hudShell::Update @ 0x82316A20 | size: 0xA8 */
void hudShell::Update() {
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    // The original tests an uninitialised stack word when the movie has no such
    // variable; -1 ("no animation") is used here instead.
    int currentAnimation = ANIM_NONE;
    if (const rage::swfVALUE* variable = GetFlashContext()->FindVariable("ANIM_CURRENT")) {
        currentAnimation = variable->ToInt();
    }
    m_bAnimating = currentAnimation != ANIM_NONE;
}

/** hudShell::SetStatus @ 0x82316AC8 | size: 0x12C */
void hudShell::SetStatus(int player, int animation, const char* stringId) {
    if (stringId != nullptr) {
        CopyLocalizedText(stringId, m_statusText, sizeof(m_statusText));
    }

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    if (player >= 0) {
        for (int i = 0; i < 4; ++i) {
            movie->SetArrayElement("LIGHT_RING", i, rage::swfVALUE(static_cast<int32_t>(player == i)));
        }
    }
    movie->SetInt("CMD_PLAY_ANIM", animation);
    movie->SetString("t_status", m_statusText);
    movie->SetInt("CMD_UPDATE", 1);
}
