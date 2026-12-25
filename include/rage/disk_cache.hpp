/**
 * disk_cache.hpp — copies of disc files on the hard disk
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

struct pgStreamerFile;
struct pgStreamerRequest;

/**
 * DiskCache — a thread that copies files in the background
 *
 * This program never makes one: g_diskCache stays null, and nothing is copied.
 */
struct DiskCache {
    bool m_isRunning;           // +0x00
    bool m_isSuspendDisabled;   // +0x01  true: Suspend and Resume do nothing
    bool m_reservedAfterSuspendDisabled;    // +0x02  purpose unknown, like the other reserved ones
    bool m_isSwitchingDisabled; // +0x03  the same; named by its use
    bool m_isPaused;            // +0x04  until Resume is called without a disc read
    bool m_isDiscInUse;         // +0x05  by the streamer
    uint8_t m_reservedAfterDiscInUse[6];    // +0x06
    bool m_isEnabled;           // +0x0C
    uint8_t m_reservedAfterEnabled[0x13];   // +0x0D
    uint32_t m_threadId;        // +0x20  0xFFFFFFFF: none
    void* m_threadSemaphore;    // +0x24  held by the thread when it must not stop
    void* m_reservedAfterThreadSemaphore;   // +0x28
    void* m_discSemaphore;      // +0x2C
    void* m_lock;               // +0x30
    uint8_t m_reservedAfterLock[0x3C];      // +0x34
    char m_folder[0x80];        // +0x70  size not known

    /** Stops the thread while the disc is read. @ 0x822E8058 */
    void Suspend();
    /** Lets it go on, after a read or for the first time. @ 0x822E8148 */
    void Resume(bool isAfterRead);

    /** Puts the cache folder in front of a name, with backslashes only. */
    void MakePath(char* out, const char* name) const;

    /**
     * Writes a file that has just been read to the hard disk and opens it
     * there. Older files are deleted for it. @ 0x822E8560
     */
    static void Copy(pgStreamerFile* file, pgStreamerRequest* request);

    /** True if a file and its copy have the same size and about the same time. @ 0x822E7F28 */
    bool IsSameFile(const char* name, const char* copyName) const;

private:
    /** Deletes the oldest files until there is room for one. @ 0x822E8240 */
    static bool MakeRoom(const pgStreamerFile& file);
};

extern DiskCache* g_diskCache;      // @ 0x82606608
