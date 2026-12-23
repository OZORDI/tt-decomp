/**
 * content.c - the console's storage devices, on the host
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The host has no storage devices and no saved games: every operation fails at
 * once. In the original the XContent functions here jump to the functions of
 * the system library with the same names.
 */

#include "xam/content.h"

#include <stddef.h>

enum { kErrorDeviceNotConnected = 1167 };

/** Jumps to XamShowDeviceSelectorUI @ 0x8258617C. @ 0x825670D8 */
uint32_t XShowDeviceSelectorUI(uint32_t user, uint32_t contentType, uint32_t flags, uint64_t size,
                               uint32_t* device, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)contentType;
    (void)flags;
    (void)size;
    (void)device;
    (void)overlapped;
    return kErrorDeviceNotConnected;
}

/** Jumps to XamContentCreateEnumerator @ 0x825861EC. @ 0x82567588 */
uint32_t XContentCreateEnumerator(uint32_t user, uint32_t device, uint32_t contentType, uint32_t flags,
                                  uint32_t count, uint32_t* bufferSize, void** enumerator)
{
    (void)user;
    (void)device;
    (void)contentType;
    (void)flags;
    (void)count;
    (void)bufferSize;
    (void)enumerator;
    return kErrorDeviceNotConnected;
}

/** XamContentCreate @ 0x825861AC */
uint32_t XamContentCreate(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                          uint32_t* disposition, uint32_t* licenseMask, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)root;
    (void)content;
    (void)flags;
    (void)disposition;
    (void)licenseMask;
    (void)overlapped;
    return kErrorDeviceNotConnected;
}

/** Jumps to XamContentClose @ 0x825861CC. @ 0x82567578 */
uint32_t XContentClose(const char* root, XOVERLAPPED* overlapped)
{
    (void)root;
    (void)overlapped;
    return kErrorDeviceNotConnected;
}

/** Jumps to XamContentSetThumbnail @ 0x825861DC. @ 0x82567580 */
uint32_t XContentSetThumbnail(uint32_t user, const XCONTENT_DATA* content, const void* image,
                              uint32_t imageSize, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)content;
    (void)image;
    (void)imageSize;
    (void)overlapped;
    return kErrorDeviceNotConnected;
}

/** Jumps to XamContentDelete @ 0x825861BC. @ 0x82567570 */
uint32_t XContentDelete(uint32_t user, const XCONTENT_DATA* content, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)content;
    (void)overlapped;
    return kErrorDeviceNotConnected;
}
