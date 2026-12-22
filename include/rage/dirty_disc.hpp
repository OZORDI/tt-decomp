/**
 * dirty_disc.hpp — what the game shows when the disc cannot be read
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/** Draws the message. The base class is abstract (vtable @ 0x82034A54). */
struct fiDirtyDisc {
    virtual ~fiDirtyDisc() = default;   // [0]  @ 0x821510C8
    virtual void Draw() = 0;            // [1]  called again and again
    virtual void Begin() = 0;           // [2]  called once before that
};

extern fiDirtyDisc* g_dirtyDisc;        // @ 0x82606604  main sets it

/** Starts the thread that waits for a read error. Needs g_dirtyDisc. @ 0x822E2430 */
void SetupDirtyDisc();

/**
 * Stops the game and shows the message. Returns only if the system is not set
 * up. @ 0x822E2510
 */
void ShowDirtyDiscError();
