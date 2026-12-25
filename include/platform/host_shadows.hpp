/**
 * host_shadows.hpp — soft shadows of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: shadows that are sharp where they touch what casts them and get softer with the distance.
 * The game draws its maps as always and says here what the lamps are. For the console nothing of this exists.
 * Implementation: src/platform/apple/host_shadows.cpp.
 */
#pragma once

#include "platform/platform.h"

struct cameraMatrix44;
struct cameraViewport;
namespace rage {
struct cmVec4;
}

#if TT_PLATFORM_APPLE
/** The lamps of the player who is drawn next. pComposites: view * projection of each lamp. */
void hostShadows_SetPlayerLamps(const cameraMatrix44* pComposites, int count);

/** Around everything that draws the shadows on the table and on the floor. */
void hostShadows_BeginPlanes(const cameraViewport& camera);
void hostShadows_EndPlanes();
/** What is drawn next casts the shadow of this lamp on a plane at this height, until EndCasters. */
void hostShadows_SetCaster(bool isTable, int lamp, const rage::cmVec4& position, float planeHeight);
void hostShadows_EndCasters();
/** What is drawn next makes the shadows on this plane soft, until EndPlanes or the next one. */
void hostShadows_SetBlur(bool isTable);
/** Half the size of a rectangle around a shadow: larger if the shadow can be. */
void hostShadows_Widen(rage::cmVec4& half);
#else
inline void hostShadows_SetPlayerLamps(const cameraMatrix44*, int) {}
inline void hostShadows_BeginPlanes(const cameraViewport&) {}
inline void hostShadows_EndPlanes() {}
inline void hostShadows_SetCaster(bool, int, const rage::cmVec4&, float) {}
inline void hostShadows_EndCasters() {}
inline void hostShadows_SetBlur(bool) {}
inline void hostShadows_Widen(rage::cmVec4&) {}
#endif
