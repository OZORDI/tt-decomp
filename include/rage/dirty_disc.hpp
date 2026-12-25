/**
 * dirty_disc.hpp — what the game shows when the disc cannot be read
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

namespace rage {

/** Draws the message. The base class is abstract (vtable @ 0x82034A54). */
struct fiDirtyDisc {
    virtual ~fiDirtyDisc() = default;   // [0]  @ 0x821510C8
    virtual void Draw() = 0;            // [1]  called again and again
    virtual void Begin() = 0;           // [2]  called once before that
};

}  // namespace rage

using rage::fiDirtyDisc;

extern fiDirtyDisc* g_dirtyDisc;        // @ 0x82606604  main sets it

// Events that stay set.
extern void* g_hDiscError;              // @ 0x826065F8
extern void* g_hDiscErrorDone;          // @ 0x826065FC  the render thread waits for it after an error; nothing sets it
extern void* g_hRendererIdle;           // @ 0x82606600  nothing draws, so that the message can take the screen

/** Starts the thread that waits for a read error. Needs g_dirtyDisc. @ 0x822E2430 */
void SetupDirtyDisc();

/**
 * Stops the game and shows the message. Returns only if the system is not set
 * up. @ 0x822E2510
 */
void ShowDirtyDiscError();
