/**
 * host_latency.hpp — how old the player's input is when its picture is shown
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The console draws each picture in the time of one screen refresh. A host whose graphics chip
 * is busy all the time would read the controller first and then let the picture wait behind two others. So the game waits
 * before it reads the controller, not after it. Implementation: src/platform/apple/host_latency.cpp.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_APPLE
/** Before the first update of a picture, which reads the controllers. */
void hostLatency_WaitForInput();
/** After its last update. */
void hostLatency_EndUpdates();
#else
inline void hostLatency_WaitForInput() {}
inline void hostLatency_EndUpdates() {}
#endif
