/**
 * video.h - Xbox 360 display imports, implemented for the host
 * Rockstar Presents Table Tennis
 *
 * The other display imports (VdSwap, VdInitializeEngines, VdSetDisplayMode, the
 * ring buffer and so on) are called only by the graphics library that is linked
 * into the game. The host renderer replaces that library, so they are left out:
 * a call to one of them fails to link.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Start of XVIDEO_MODE. The console clears some reserved words after it. */
typedef struct _VIDEO_MODE {
    uint32_t dwDisplayWidth;    /* +0x00 */
    uint32_t dwDisplayHeight;   /* +0x04 */
    uint32_t fIsInterlaced;     /* +0x08 */
    uint32_t fIsWideScreen;     /* +0x0C */
    uint32_t fIsHiDef;          /* +0x10 */
    float    RefreshRate;       /* +0x14 */
    uint32_t VideoStandard;     /* +0x18  1 = NTSC */
} VIDEO_MODE;

/* Both report 1280x720, wide screen, 60 Hz, whatever the host's window is. */
void VdQueryVideoMode(void* pMode);     /* @ 0x825863DC */
void XGetVideoMode(void* pMode);        /* @ 0x82585F0C */

#ifdef __cplusplus
}
#endif
