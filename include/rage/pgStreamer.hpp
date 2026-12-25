/**
 * pgStreamer.hpp — reading of files on a thread of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/sys_param.hpp"
#include "xam/xapi.h"

namespace rage {
struct fiDevice;
}
using rage::fiDevice;

/** Called on the streaming thread when the data is there. */
typedef void (*pgStreamerCallback)(void* userData, void* buffer, int32_t offset, int32_t bytesRead);

/** A part of a file to read (0x18 bytes). */
struct pgStreamerRequest {
    int32_t m_file;                     // +0x00
    /** Bit 0 cancels the read; the reader then sets all of it to 0. */
    uintptr_t m_buffer;                 // +0x04
    int32_t m_offset;                   // +0x08
    uint32_t m_size;                    // +0x0C
    pgStreamerCallback m_callback;      // +0x10  null: the thread ends
    void* m_userData;                   // +0x14
};

/** An open file (0xA0 bytes). */
struct pgStreamerFile {
    int32_t m_id;                       // +0x00  index, plus the capacity for each time it was closed
    int32_t m_handle;                   // +0x04  of the device; -1: not in use
    int32_t m_size;                     // +0x08
    fiDevice* m_device;                 // +0x0C
    int32_t m_pendingReads;             // +0x10  if not in use, the next free file
    char m_name[0x7C];                  // +0x14
    bool m_isCacheable;                 // +0x90  to be copied to the hard disk
    uint64_t m_time;                    // +0x98  of the file on the disc
};

/** Files are numbers that are only valid until the file is closed; -1 is none. */
struct pgStreamer {
    static void Init();                                                                 // @ 0x820F8A00

    /**
     * Opens a file for reading. Names that start with '$' can be copied to the
     * hard disk, if `isCacheable` is set.
     */
    static int32_t Open(const char* name, uint32_t* size, bool isCacheable);            // @ 0x820F8520

    /**
     * Starts to read. Returns the request, or null if there are too many. With
     * the option "synchronous" the call does the work itself; it then returns
     * a pointer that is not to be used, with all bits set.
     */
    static const pgStreamerRequest* Read(int32_t file, void* buffer, int32_t offset, uint32_t size,
                                         pgStreamerCallback callback, void* userData);  // @ 0x820F8318

    /** Waits for the reads of the file and closes it. */
    static bool Close(int32_t file);                                                    // @ 0x820F88F8
    /** Waits for all reads. */
    static void Drain();                                                                // @ 0x820F8B00
};

/** A whole file that is being read into memory (0x14 bytes). */
struct pgFileLoad {
    int32_t m_file;                         // +0x00
    const pgStreamerRequest* m_request;     // +0x04
    void* m_buffer;                         // +0x08
    uint32_t m_size;                        // +0x0C
    void* m_doneSemaphore;                  // +0x10
};

/** Opens a resource file; a name without a dot gets the extension. @ 0x820F8D18 */
bool pgFileLoad_Open(const char* name, pgFileLoad* load);
/**
 * Starts to read a resource file, into resource memory if there is no buffer.
 * Returns the buffer, or null. @ 0x820F8C38
 */
void* pgFileLoad_Start(const char* name, pgFileLoad* load, void* buffer);
/** False if the file is still being read; with `isWaiting`, waits for the end. @ 0x820F9178 */
bool pgFileLoad_Finish(pgFileLoad* load, bool isWaiting);

extern sysParam g_synchronousOption;    // @ 0x825CA074

/** Gives up a load; the original has no function for it. Waits only for the block being read. */
inline void pgFileLoad_Cancel(pgFileLoad* load) {
    if (load->m_request == nullptr) {
        return;
    }
    if (!g_synchronousOption.IsSet()) {
        const_cast<pgStreamerRequest*>(load->m_request)->m_buffer |= 1;
    }
    load->m_request = nullptr;
    sysIpcHandle_Close(load->m_doneSemaphore);
    load->m_doneSemaphore = nullptr;
    pgStreamer::Close(load->m_file);
    load->m_file = -1;
}
