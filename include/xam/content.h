/**
 * content.h - saved games and other content on the console's storage devices
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * All functions return an error code of the system, 0 for success. With an
 * XOVERLAPPED they only start the operation and return kErrorIoPending;
 * XGetOverlappedResult tells how it ended. A package of content is a file
 * system of its own, which XContentCreate mounts as a drive.
 */

#ifndef XAM_CONTENT_H
#define XAM_CONTENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    kErrorIoIncomplete = 996,           /* not finished yet */
    kErrorIoPending    = 997            /* started */
};

/** Progress of an operation that goes on in the background (0x1C bytes). Cleared before use. */
typedef struct XOVERLAPPED {
    uint32_t InternalLow;               /* +0x00  error code, kErrorIoPending until it is known */
    uint32_t InternalHigh;              /* +0x04  the result */
    uint32_t InternalContext;           /* +0x08 */
    void* hEvent;                       /* +0x0C  signalled at the end; may be NULL */
    void* pCompletionRoutine;           /* +0x10 */
    uint32_t dwCompletionContext;       /* +0x14 */
    uint32_t dwExtendedError;           /* +0x18 */
} XOVERLAPPED;

/** Names a package of content (0x134 bytes). */
typedef struct XCONTENT_DATA {
    uint32_t DeviceID;                  /* +0x000 */
    uint32_t dwContentType;             /* +0x004  1 = saved game */
    uint16_t szDisplayName[128];        /* +0x008  UTF-16 */
    char szFileName[42];                /* +0x108  no terminator if all 42 are used */
} XCONTENT_DATA;

/** Waits for the end if `wait` is set. */
uint32_t XGetOverlappedResult(XOVERLAPPED* overlapped, uint32_t* result, int32_t wait);
/** The error that the service has given. That of the calling thread if `overlapped` is null. @ 0x82568A40 */
uint32_t XGetOverlappedExtendedError(const XOVERLAPPED* overlapped);

/** Lets the user choose a device with room for `size` bytes. */
uint32_t XShowDeviceSelectorUI(uint32_t user, uint32_t contentType, uint32_t flags, uint64_t size,
                               uint32_t* device, XOVERLAPPED* overlapped);
/** The room that content of this size takes up on a device. */
uint64_t XContentCalculateSize(uint64_t bytes, uint32_t folders);
/** XEnumerate then reads one XCONTENT_DATA for each package. */
uint32_t XContentCreateEnumerator(uint32_t user, uint32_t device, uint32_t contentType, uint32_t flags,
                                  uint32_t count, uint32_t* bufferSize, void** enumerator);
/** XEnumerate. @ 0x82567948 */
uint32_t XEnumerate(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount, void* overlapped);
/** Mounts a package as the drive `root`. */
uint32_t XContentCreate(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                        uint32_t* disposition, uint32_t* licenseMask, XOVERLAPPED* overlapped);
uint32_t XContentClose(const char* root, XOVERLAPPED* overlapped);
uint32_t XContentSetThumbnail(uint32_t user, const XCONTENT_DATA* content, const void* image,
                              uint32_t imageSize, XOVERLAPPED* overlapped);
uint32_t XContentDelete(uint32_t user, const XCONTENT_DATA* content, XOVERLAPPED* overlapped);

#ifdef __cplusplus
}
#endif

#endif
