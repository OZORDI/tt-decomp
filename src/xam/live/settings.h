/**
 * settings.h - settings of players on other consoles
 * Rockstar Presents Table Tennis
 */
#pragma once

#include <stdint.h>

#include "xam/session.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Fills an XUSER_READ_PROFILE_SETTING_RESULT with its values behind it; `size` is that of both. */
uint32_t LiveSettings_Read(uint64_t xuid, uint32_t idCount, const uint32_t* ids, void* results, uint32_t size,
                           XOVERLAPPED* overlapped);

#ifdef __cplusplus
}
#endif
