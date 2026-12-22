/**
 * video.c - Xbox 360 display imports for the host
 * Rockstar Presents Table Tennis
 *
 * See include/xam/video.h.
 */

#include "xam/video.h"

void VdQueryVideoMode(void* pMode)
{
    *(VIDEO_MODE*)pMode = (VIDEO_MODE){
        .dwDisplayWidth = 1280, .dwDisplayHeight = 720, .fIsWideScreen = 1, .fIsHiDef = 1,
        .RefreshRate = 60.0f, .VideoStandard = 1,
    };
}

void XGetVideoMode(void* pMode)
{
    VdQueryVideoMode(pMode);
}
