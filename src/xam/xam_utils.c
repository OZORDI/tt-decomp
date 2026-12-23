/**
 * xam_utils.c - permissions, screens and launch functions
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * See src/include/xam/xam_utils.h. The voice functions that used to be here are
 * in voice_chat.c. The registration of the command line options "netassets",
 * "path", "fast", "singlebufferverts", "noclothnet", "cfgPlatform", "cfgBuild",
 * "cfgOutput" and "nodbcb" (0x8257B940 and every 0x20 bytes after it) was here
 * too, taken for static initialisers of XAM. TODO: it belongs with
 * g_pCmdArgRegistry, whose records are 20 bytes long.
 */

#include "xam/xam_utils.h"

#include "xam/input.h"
#include "xam/kernel.h"

#include <stddef.h>
#include <string.h>

void rage_DebugLog(const char* fmt, ...);   /* empty in this build @ 0x8240E6D0 */
uint32_t XamEnumerate(void* enumerator, uint32_t flags, void* buffer, uint32_t bufferSize,
                      uint32_t* itemCount, void* overlapped);
void XamLoaderLaunchTitle(const char* path, uint32_t flags);

/** rlGamerProfileReader_IsPending @ 0x82425FF8 (was xam_5FF8_w) | size: 0x1C - another class. */
bool rlGamerProfileReader_IsPending(const void* object)
{
    return *(const int32_t*)((const uint8_t*)object + 0x24) == 1;
}

/* ── XAM library ─────────────────────────────────────────────────────────── */

/** XEnumerate @ 0x82567948 | size: 0x18 */
uint32_t XEnumerate(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                    void* overlapped)
{
    return XamEnumerate(enumerator, 0, buffer, bufferSize, itemCount, overlapped);
}

/**
 * XUserCheckPrivilege @ 0x8257B1A8 | size: 0x90
 *
 * On a console with a system older than 2.0.2411 the original first refuses
 * users that are only signed in locally. A userIndex of 255 means any user.
 */
uint32_t XUserCheckPrivilege(uint32_t userIndex, uint32_t privilege, int32_t* pResult)
{
    enum { kAnyUser = 255, kErrorNotLoggedOn = 1245 };

    if (XamGetSystemVersion() < 0x20096B00u) {
        const uint32_t first = userIndex == kAnyUser ? 0 : userIndex;
        const uint32_t last = userIndex == kAnyUser ? 3 : userIndex;
        for (uint32_t i = first; i <= last; ++i) {
            if (XamUserGetSigninState(i) == eXUserSigninState_SignedInLocally) {
                *pResult = 0;
                return kErrorNotLoggedOn;
            }
        }
    }
    return XamUserCheckPrivilege(userIndex, privilege, pResult);
}

/**
 * XLaunchNewImage @ 0x82569010 | size: 0x8C
 *
 * Two names stand for places in the system. Does not return.
 */
void XLaunchNewImage(const char* path, uint32_t flags)
{
    if (path != NULL) {
        if (strcmp(path, "XLNI_DET_MEDIA") == 0) {
            flags |= 2;
            path = NULL;
        } else if (strcmp(path, "XLNI_DASH_ARCADE") == 0) {
            flags |= 0x100;
            path = NULL;
        }
    }
    XamLoaderLaunchTitle(path, flags);
}

/** XShowGamerCardUI @ 0x825670C0 | size: 0x8 */
uint32_t XShowGamerCardUI(uint32_t userIndex, uint64_t xuid)
{
    return XamShowGamerCardUIForXUID(userIndex, xuid);
}

/** XShowFriendsUI @ 0x825670B8 | size: 0x8 */
uint32_t XShowFriendsUI(uint32_t userIndex)
{
    return XamShowFriendsUI(userIndex);
}

/** XShowPlayerReviewUI @ 0x825670D0 | size: 0x8 */
uint32_t XShowPlayerReviewUI(uint32_t userIndex, uint64_t xuid)
{
    return XamShowPlayerReviewUI(userIndex, xuid);
}

/** XShowDirtyDiscErrorUI @ 0x825670E0 | size: 0x1C - does not return. */
void XShowDirtyDiscErrorUI(uint32_t userIndex)
{
    XamShowDirtyDiscErrorUI(userIndex);
    XLaunchNewImage(NULL, 0);
}
