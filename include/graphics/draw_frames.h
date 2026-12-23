/**
 * draw_frames.h — which copy of the drawn state belongs to which thread
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What changes from frame to frame exists twice, so that one frame can be drawn
 * while the next is filled. Both numbers are 0 or 1.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern uint32_t g_phFrameIndex;       /* @ 0x826065DC  the frame that is being filled */
extern uint32_t g_phFrameCounter;     /* @ 0x825C4898  the frame that is being drawn */

#ifdef __cplusplus
}
#endif
