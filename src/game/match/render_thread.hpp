/**
 * render_thread.hpp — the thread that draws while the game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The thread object hangs off the game loop at +0x22C. The states test and
 * start it with code expanded inline.
 */
#pragma once

bool HasRenderThread();
bool IsRenderThreadRunning();   // false without a thread
void StartRenderThread();
void StopRenderThread();
