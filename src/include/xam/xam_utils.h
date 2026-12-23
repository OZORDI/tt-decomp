/**
 * xam_utils.h - permissions, screens and launch functions
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The rlGamer, rlSession and rlSchema functions that used to be here are in
 * src/rage/network.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

bool xam_5FF8_w(const void* object);                         /* @ 0x82425FF8 */

/* ── XAM library ─────────────────────────────────────────────────────────── */

/** XEnumerate. @ 0x82567948 */
uint32_t xam_7948_g(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                    void* overlapped);
/** XUserCheckPrivilege. @ 0x8257B1A8 */
uint32_t xam_B1A8(uint32_t userIndex, uint32_t privilege, int32_t* pResult);
/** XLaunchNewImage. @ 0x82569010 */
void xam_9010_h(const char* path, uint32_t flags);
/** XShowDirtyDiscErrorUI. @ 0x825670E0 */
void xam_70E0(uint32_t userIndex);

#ifdef __cplusplus
}
#endif
