/**
 * host_display.hpp — pictures that do not have the shape of the console's screen
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. There the picture is 1280 x 720 pixels and 16:9. The game goes on to count in these pixels;
 * the renderer of a host can stretch them over another shape. The camera then has to see more at the sides or above and
 * below, and what is drawn flat must not become wider. Implementation: src/platform/apple/host_scene.cpp.
 */
#pragma once

#include "platform/platform.h"

namespace rage {
struct swfDRAWSTATE;
class swfOBJECT;
}

/** What happens to a picture of 16:9 on a screen of another shape. */
enum hostPictureFit {
    kHostFitStretch,    // it covers the screen: fades, and everything that belongs to the scene
    kHostFitInside,     // the screen of 16:9 is seen with its own shape, and what goes on beside it: texts and menus
    kHostFitClipped,    // the same without what is beside it: parts of a movie that wait there
    kHostFitCover       // it covers the screen with its own shape, two edges are cut: movies in the background
};

#if TT_PLATFORM_APPLE
/** For the aspect ratio of the game that of the picture. */
float hostDisplay_GetAspectRatio(float aspectRatio);
/** Degrees, vertical. A picture that is less wide than 16:9 shows more above and below, not less at the sides. */
float hostDisplay_GetFieldOfView(float fieldOfView);
/** For all drawing calls until the next call. */
void  hostDisplay_SetFit(hostPictureFit fit);
/**
 * Before a Flash movie. endsAtStage: what reaches over the upper or lower edge of the stage ends there, unless it is as wide as
 * the stage. That is for the movie of a match: a second meter, which no console shows, waits above the picture, and its empty
 * parts reach into it. In menus such parts are stripes that have to go on beside the stage.
 */
void  hostDisplay_BeginFlashMovie(bool endsAtStage);
/** Before and after a part of a Flash movie. What covers the whole stage there covers the screen, and what is
 *  beside the stage stays hidden. */
void  hostDisplay_BeginFlashObject(rage::swfOBJECT& object, const rage::swfDRAWSTATE& state);
void  hostDisplay_EndFlashObject();
#else
inline float hostDisplay_GetAspectRatio(float aspectRatio) { return aspectRatio; }
inline float hostDisplay_GetFieldOfView(float fieldOfView) { return fieldOfView; }
inline void  hostDisplay_SetFit(hostPictureFit) {}
inline void  hostDisplay_BeginFlashMovie(bool) {}
inline void  hostDisplay_BeginFlashObject(rage::swfOBJECT&, const rage::swfDRAWSTATE&) {}
inline void  hostDisplay_EndFlashObject() {}
#endif
