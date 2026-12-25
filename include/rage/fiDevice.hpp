/**
 * fiDevice.hpp — file devices and the folders they are mounted on
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/fiStreamBuf.h"

/** What a search returns for a file or folder (0x118 bytes). */
struct fiFindData {
    static constexpr uint32_t kDirectory = 0x10;

    char m_name[0x100];         // +0x000
    int64_t m_size;             // +0x100
    uint64_t m_writeTime;       // +0x108
    uint32_t m_attributes;      // +0x110  Win32 file attributes
};

namespace rage {

/**
 * fiDevice — a place that files can be in (vtable @ 0x8205A1DC)
 *
 * The defaults are those of a device that cannot do the operation.
 */
struct fiDevice {
    static constexpr int32_t kInvalidHandle = -1;
    enum SeekOrigin { kSeekBegin, kSeekCurrent, kSeekEnd };

    virtual ~fiDevice() = default;                                                     // [0]  @ 0x822E89D0
    virtual int32_t Open(const char* name, bool isReadOnly) = 0;                       // [1]
    virtual int32_t Create(const char* name) = 0;                                      // [2]
    /** Read and Write return the number of bytes, or -1. */
    virtual int32_t Read(int32_t handle, void* buffer, int32_t size) = 0;              // [3]
    virtual int32_t Write(int32_t handle, const void* buffer, int32_t size) = 0;       // [4]
    /** Returns the new position, or -1. */
    virtual int32_t Seek(int32_t handle, int32_t offset, int32_t origin) = 0;          // [5]
    virtual int32_t Close(int32_t handle) = 0;                                         // [6]
    virtual int32_t Size(int32_t handle);                                              // [7]  @ 0x822E1A10
    virtual int32_t Flush(int32_t) { return 0; }                                       // [8]
    virtual bool Delete(const char*) { return false; }                                 // [9]
    virtual bool MakeDirectory(const char*) { return false; }                          // [10]
    virtual bool UnmakeDirectory(const char*, bool /*isRecursive*/) { return false; }  // [11]
    /** 0 if the file does not exist. */
    virtual int64_t GetFileSize(const char* name);                                     // [12] @ 0x822E1988
    virtual uint64_t GetFileTime(const char* name) = 0;                                // [13]
    virtual bool SetFileTime(const char* name, uint64_t time) = 0;                     // [14]
    virtual int32_t FindFileBegin(const char*, fiFindData*) { return kInvalidHandle; } // [15]
    virtual bool FindFileNext(int32_t, fiFindData*) { return false; }                  // [16]
    virtual int32_t FindFileEnd(int32_t) { return -1; }                                // [17]
    /** Cuts the file at its position. */
    virtual bool SetEndOfFile(int32_t) { return false; }                               // [18]
    virtual uint32_t GetAttributes(const char*) { return 0xFFFFFFFF; }                 // [19]
    virtual bool SetAttributes(const char*, uint32_t) { return false; }                // [20]
    /** The operating system's handle for a file of this device. */
    virtual int32_t GetSystemHandle(int32_t handle) { return handle; }                 // [21] @ 0x822E1B48
    /** True if the file starts with the 0x20-byte header of a compressed resource. */
    virtual bool ReadResourceHeader(const char* name, uint32_t (&header)[8]);          // [22] @ 0x822E1A90

    /**
     * Finds the device for a file name. The prefixes "memory:", "tcpip:",
     * "cache:" and "game:" have fixed devices. Other names go to the longest
     * mounted path; if several devices share it, the last one mounted that has
     * the file. Returns null if there is no device. @ 0x822E12A0
     */
    static fiDevice* GetDevice(const char* name, bool isReadOnly);

    /**
     * Adds a device for all names that start with a path, which must end with a
     * slash. The path "default" sets the device for all other names, once.
     * @ 0x822E14E8
     */
    static bool Mount(const char* path, fiDevice* device, bool unused);
    /** Removes a path with all its devices. @ 0x822E17B0 */
    static bool Unmount(const char* path);
};

}  // namespace rage

using rage::fiDevice;

/** One mounted path (0x114 bytes). */
struct fiMount {
    static constexpr int kMaxPathLength = 0x104;

    char m_path[0x106];                 // +0x000
    uint16_t m_isReadOnly;              // +0x106  set by every Mount
    uint16_t m_pathLength;              // +0x108
    atArray<fiDevice*> m_devices{uint16_t{1}}; // +0x10C

    fiMount() {}                                            // @ 0x822E11C0
    fiMount& operator=(const fiMount& other) = default;     // @ 0x822E2330
};

namespace rage {

/** Blocks of memory that are read like files: "memory:$<address>,<size>,<owned>:<text>". */
struct fiDeviceMemory : fiDevice {                                        // vtable @ 0x8205A2AC
    int32_t Open(const char* name, bool isReadOnly) override;                   // [1]  @ 0x822E1C00
    int32_t Create(const char* name) override;                                  // [2]  @ 0x822E1D08
    int32_t Read(int32_t handle, void* buffer, int32_t size) override;          // [3]  @ 0x822E1DF8
    /** Returns 0 if the block has not enough room, after filling it. */
    int32_t Write(int32_t handle, const void* buffer, int32_t size) override;   // [4]  @ 0x822E1E98
    int32_t Seek(int32_t handle, int32_t offset, int32_t origin) override;      // [5]  @ 0x822E2020
    int32_t Close(int32_t handle) override;                                     // [6]  @ 0x822E1F40
    uint64_t GetFileTime(const char*) override { return 0; }                    // [13]
    bool SetFileTime(const char*, uint64_t) override { return false; }          // [14]
};

/** The console's own file system. */
struct fiDeviceLocal : fiDevice {                                         // vtable @ 0x8205A244
    int32_t Open(const char* name, bool isReadOnly) override;                   // [1]  @ 0x822EA3C8
    int32_t Create(const char* name) override;                                  // [2]  @ 0x822EA430
    /** Never fails: shows the dirty disc screen and tries again. */
    int32_t Read(int32_t handle, void* buffer, int32_t size) override;          // [3]  @ 0x822EA4D0
    int32_t Write(int32_t handle, const void* buffer, int32_t size) override;   // [4]  @ 0x822EA488
    int32_t Seek(int32_t handle, int32_t offset, int32_t origin) override;      // [5]  @ 0x822EA478
    int32_t Close(int32_t handle) override;                                     // [6]  @ 0x822EA550
    bool Delete(const char* name) override;                                     // [9]  @ 0x822EA968
    bool MakeDirectory(const char* name) override;                              // [10] @ 0x822EA9B0
    bool UnmakeDirectory(const char* name, bool isRecursive) override;          // [11] @ 0x822EA9F8
    int64_t GetFileSize(const char* name) override;                             // [12] @ 0x822EA588
    uint64_t GetFileTime(const char* name) override;                            // [13] @ 0x822EA618
    bool SetFileTime(const char* name, uint64_t time) override;                 // [14] @ 0x822EA6B0
    int32_t FindFileBegin(const char* name, fiFindData* data) override;         // [15] @ 0x822EA7D8
    bool FindFileNext(int32_t handle, fiFindData* data) override;               // [16] @ 0x822EA898
    int32_t FindFileEnd(int32_t handle) override;                               // [17] @ 0x822EA550
    bool SetEndOfFile(int32_t handle) override;                                 // [18] @ 0x822EA930
    uint32_t GetAttributes(const char* name) override;                          // [19] @ 0x822EA758
    bool SetAttributes(const char* name, uint32_t attributes) override;         // [20] @ 0x822EA788
};

/** A TCP connection as a file: "tcpip:<port>:<address>", or "tcpip:<port>:LISTEN". */
struct fiDeviceTcpIp : fiDevice {                                         // vtable @ 0x8205A82C
    int32_t Open(const char* name, bool isReadOnly) override;                   // [1]  @ 0x822E8A18
    int32_t Create(const char* name) override;                                  // [2]  @ 0x822E8BD8
    /** Read and Write return 0 if the call would have to wait. */
    int32_t Read(int32_t handle, void* buffer, int32_t size) override;          // [3]  @ 0x822E8C48
    int32_t Write(int32_t handle, const void* buffer, int32_t size) override;   // [4]  @ 0x822E8BF0
    int32_t Seek(int32_t, int32_t, int32_t) override { return -1; }             // [5]
    int32_t Close(int32_t handle) override;                                     // [6]  @ 0x822E8CA0
    uint64_t GetFileTime(const char*) override { return 0; }                    // [13]
    bool SetFileTime(const char*, uint64_t) override { return false; }          // [14]
};

}  // namespace rage

using rage::fiDeviceMemory;
using rage::fiDeviceLocal;
using rage::fiDeviceTcpIp;

/** Read when the first archive is mounted. */
extern int g_maxMounts;                 // @ 0x825C4820

extern fiDeviceLocal  g_deviceLocal;    // @ 0x825D0070
extern fiDeviceMemory g_deviceMemory;   // @ 0x825D0074
extern fiDeviceTcpIp  g_deviceTcpIp;    // @ 0x825D06C4
