/**
 * hud_internal.hpp — small helpers shared by the HUD screen sources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/match_timing.hpp"
#include "game/match/pong_context.hpp"
#include "rage/game_loop_types.h"
#include "rage/time_manager.hpp"
#include "hud.hpp"
#include "xam/xapi.h"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern int32_t g_pausingPlayer;             // @ 0x825C478C
extern void fsmMachine_SetNextState(void* machine, int stateIndex);     // @ 0x82222800

inline void* CreateManualResetEvent() {
    return xam_CreateEvent(nullptr, 1, 0, nullptr);
}

/** Holds the flash lock for a scope. The original expands this inline. */
class FlashLock {
public:
    explicit FlashLock(hudFlashBase* screen) : m_pScreen(screen), m_bLocked(screen->LockFlash()) {}
    ~FlashLock() {
        if (m_bLocked) {
            m_pScreen->UnlockFlash();
        }
    }
    FlashLock(const FlashLock&) = delete;
    FlashLock& operator=(const FlashLock&) = delete;

private:
    hudFlashBase* m_pScreen;
    bool m_bLocked;
};


/** Gives a variable of the movie a text of the current language. The movie keeps `buffer`. */
template <uint32_t kSize>
void SetLocalizedText(rage::swfCONTEXT* movie, const char* variable, const char* stringId, char (&buffer)[kSize]) {
    CopyLocalizedText(stringId, buffer, kSize);
    movie->SetString(variable, buffer);
}

// The movies' "aspect" variable: 0 when the display mode index is 1, else 1.
inline int GetMovieAspect() {
    return g_pShell->m_nDisplayModeIdx != 1 ? 1 : 0;
}

/** Goes to the pause menu. Expanded inline in the original. */
inline void PauseMatch(int player) {
    pongMatchTiming::SpeedRequest& request = GetMatchTiming()->m_requests[0];
    request.m_speed = 1.0f;
    request.m_priority = 0;
    request.m_flags &= static_cast<uint8_t>(~pongMatchTiming::SpeedRequest::kIsTimeWarp);
    fsmMachine_SetNextState(g_pShell, GAME_STATE_PAUSE);
    g_pausingPlayer = player;
}
