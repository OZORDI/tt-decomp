/**
 * hud_internal.hpp — small helpers shared by the HUD screen sources
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/game_loop_types.h"
#include "hud.hpp"

extern gameLoop* g_pShell;                  // @ 0x825EAB30

// Kernel events, Win32 CreateEvent argument order. @ 0x82566C88
extern "C" void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name);
// CloseHandle. Bound by the label pong_misc.cpp uses for it. @ 0x82566F10
extern "C" void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");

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

const float kFrameSeconds = 1.0f / 60.0f;   // @ 0x825CAF0C, a writable global in the original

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
