/**
 * xapi_content.c - calls for content and for operations in the background
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Part of the console's XAPI library. See xam/content.h.
 */

#include "xam/content.h"

#include "crt/crt_internal.h"
#include "xam/xapi.h"

#include <stddef.h>

enum {
    kErrorInvalidParameter = 87,
    kStatusPending         = 0x103
};

void Crt_SetLastNtError(int32_t status);        /* status -> last error @ 0x8242BF10 (was game_CrtFatalExit_thunk), body at 0x8242C330 */

/* The console's system library. */
uint32_t XamContentCreate(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                          uint32_t* disposition, uint32_t* licenseMask, XOVERLAPPED* overlapped); /* @ 0x825861AC */

/** XGetOverlappedResult @ 0x8242BF18 | size: 0x98 */
uint32_t XGetOverlappedResult(XOVERLAPPED* overlapped, uint32_t* result, int32_t wait)
{
    if (overlapped->InternalLow == kErrorIoPending) {
        uint32_t waitResult = kWaitTimedOut;
        if (wait && overlapped->hEvent != NULL) {
            waitResult = sysThread_WaitTimeout(overlapped->hEvent, 0xFFFFFFFFu);
        }
        if (waitResult == kWaitTimedOut) {
            return kErrorIoIncomplete;
        }
        if (waitResult != 0) {
            return (uint32_t)GetLastError();
        }
    }
    if (result != NULL) {
        *result = overlapped->InternalHigh;
    }
    return overlapped->InternalLow;
}

/** XGetOverlappedExtendedError @ 0x82568A40 | size: 0x28 */
uint32_t XGetOverlappedExtendedError(const XOVERLAPPED* overlapped)
{
    if (overlapped == NULL) {
        return (uint32_t)GetLastError();
    }
    return overlapped->InternalLow == kErrorIoPending ? kErrorIoIncomplete : overlapped->dwExtendedError;
}

/** GetOverlappedResult @ 0x825678A0 | size: 0xA8 */
int32_t GetOverlappedResult(void* file, OVERLAPPED* overlapped, uint32_t* bytes, int32_t wait)
{
    if (overlapped->Internal == kStatusPending) {
        uint32_t waitResult = kWaitTimedOut;
        if (wait) {
            waitResult = sysThread_WaitTimeout(overlapped->hEvent != NULL ? overlapped->hEvent : file, 0xFFFFFFFFu);
        }
        if (waitResult == kWaitTimedOut) {
            Crt_SetLastError(kErrorIoIncomplete);
            return 0;
        }
        if (waitResult != 0) {
            return 0;
        }
    }
    *bytes = overlapped->InternalHigh;
    if ((int32_t)overlapped->Internal < 0) {
        Crt_SetLastNtError((int32_t)overlapped->Internal);
        return 0;
    }
    return 1;
}

/** Number of table blocks for `count` blocks or tables; none if one table higher up has room for them. */
static uint32_t GetTableCount(uint32_t count)
{
    enum { kEntriesPerTable = 0xAA };
    return count > 1 ? (count + kEntriesPerTable - 1) / kEntriesPerTable : 0;
}

/**
 * XContentCalculateSize @ 0x82567590 | size: 0x80
 *
 * Devices store content in blocks of 4 KB, with two copies of each table that
 * describes them.
 */
uint64_t XContentCalculateSize(uint64_t bytes, uint32_t folders)
{
    enum { kBlockSize = 0x1000 };

    const uint32_t folderSize = ((folders * 64 + 0x103F) * 2) & ~0x1FFFu;
    const uint32_t blocks = (folderSize + (((uint32_t)bytes + kBlockSize - 1) & ~(kBlockSize - 1u))) / kBlockSize;
    const uint32_t tables = (blocks + 0xA9) / 0xAA;
    const uint32_t tables2 = GetTableCount(tables);
    const uint32_t tables3 = GetTableCount(tables2);
    const uint32_t count = (tables + tables2 + tables3) * 2 + blocks;
    return ((uint64_t)count + 10) * kBlockSize;
}

/** XContentCreate @ 0x82567550 | size: 0x20 */
uint32_t XContentCreate(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                        uint32_t* disposition, uint32_t* licenseMask, XOVERLAPPED* overlapped)
{
    if (content == NULL || content->DeviceID == 0) {
        return kErrorInvalidParameter;
    }
    return XamContentCreate(user, root, content, flags, disposition, licenseMask, overlapped);
}
