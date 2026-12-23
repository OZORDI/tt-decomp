/**
 * pgStreamer.cpp — reading of files on a thread of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/pgStreamer.hpp"

#include <cstring>

#include "rage/critical_section.hpp"
#include "rage/disk_cache.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiDevice.hpp"
#include "rage/resource_memory.hpp"
#include "rage/sys_param.hpp"
#include "rage/sys_thread.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);             // @ 0x8240E6D0
extern "C" void XMemFree(void* memory, uint32_t attributes);        // @ 0x820C02D0

sysParam g_synchronousOption("synchronous");    // @ 0x825CA074

namespace {

const uint32_t kForever = 0xFFFFFFFF;
const uint32_t kPhysicalMemory = 0xE0010000;    // attributes for XMemFree
const uintptr_t kCancelled = 1;
const int kMaxFiles = 256;

sysParam s_noDiskCacheOption("nohdcaching");    // @ 0x825CA088

int32_t s_pendingReads;             // @ 0x825EB25C
/** Never read. */
struct {
    uint32_t m_seekTime;            // @ 0x825EB260
    uint32_t m_readTime;            // @ 0x825EB264
    uint32_t m_readCount;           // @ 0x825EB268
} s_times;                          // @ 0x825EB260
uint32_t s_totalBytesRead;          // @ 0x825EB278
int32_t s_fileCapacity;             // @ 0x825EB26C  a power of two
int32_t s_firstFreeFile;            // @ 0x825EB270
pgStreamerFile* s_files;            // @ 0x825EB274

CriticalSection s_pendingLock;      // @ 0x82607A84  for the counts of pending reads

/** Reads that have not started, in a ring (0x194 bytes). */
class RequestQueue {
public:
    // @ 0x8257BF00 (static initializer)
    RequestQueue()
        : m_lock(CreateSemaphoreA(nullptr, 1, 1, nullptr)),
          m_filledSemaphore(CreateSemaphoreA(nullptr, 0, 1, nullptr)) {}
    /** Waits for the lock and closes it. @ 0x82583800 */
    ~RequestQueue() {
        sysThread_WaitTimeout(m_lock, kForever);
        sysIpcHandle_Close(m_lock);
    }

    const pgStreamerRequest* Push(const pgStreamerRequest& request);        // @ 0x820F8B60
    pgStreamerRequest* Pop();

private:
    static constexpr int kCapacity = 16;

    pgStreamerRequest m_requests[kCapacity];    // +0x000
    int32_t m_last = 0;                         // +0x180  the one put in last
    int32_t m_lastTaken = 0;                    // +0x184  the one taken out last
    int32_t m_count = 0;                        // +0x188
    void* m_lock;                               // +0x18C  a semaphore
    void* m_filledSemaphore;                    // +0x190  free while the queue has requests
} s_queue;                                      // @ 0x82607AA8

/** Null if the queue is full; it holds one less than its size. @ 0x820F8B60 | size: 0xD8 */
const pgStreamerRequest* RequestQueue::Push(const pgStreamerRequest& request) {
    pgStreamerRequest* added = nullptr;
    sysThread_WaitTimeout(m_lock, kForever);
    if (m_count != kCapacity - 1) {
        if (++m_last == kCapacity) {
            m_last = 0;
        }
        added = &m_requests[m_last];
        *added = request;
        if (++m_count == 1) {
            sysIpcReleaseSema(m_filledSemaphore, 1, nullptr);
        }
    }
    sysIpcReleaseSema(m_lock, 1, nullptr);
    return added;
}

/** Waits for a request. It stays in its place until the ring comes around. */
pgStreamerRequest* RequestQueue::Pop() {
    sysThread_WaitTimeout(m_filledSemaphore, kForever);
    sysThread_WaitTimeout(m_lock, kForever);
    if (--m_count != 0) {
        sysIpcReleaseSema(m_filledSemaphore, 1, nullptr);
    }
    if (++m_lastTaken == kCapacity) {
        m_lastTaken = 0;
    }
    pgStreamerRequest* const request = &m_requests[m_lastTaken];
    sysIpcReleaseSema(m_lock, 1, nullptr);
    return request;
}

/** Changes a file's number to its index; false if it is not open. @ 0x820F7F48 | size: 0x64 */
bool GetFileIndex(int32_t* file) {
    if (*file == -1) {
        return false;
    }
    const int32_t id = *file;
    *file &= s_fileCapacity - 1;
    return s_files != nullptr && s_files[*file].m_id == id;
}

/** Changes both counts of pending reads. */
void AddPendingReads(pgStreamerFile* file, int32_t count) {
    __atomic_add_fetch(&file->m_pendingReads, count, __ATOMIC_SEQ_CST);
    __atomic_add_fetch(&s_pendingReads, count, __ATOMIC_SEQ_CST);
}

/**
 * Reads the data of a request in pieces and calls the callback, unless the
 * request was cancelled before the start. @ 0x820F7FB0 | size: 0x2A0
 */
void ProcessRequest(pgStreamerRequest* request) {
    const uint32_t kPieceSize = 0x20000;

    if ((request->m_buffer & kCancelled) != 0) {
        rage_DebugLog("pgStreamer - Found canceled request, will leave current disc");
    }
    auto* out = reinterpret_cast<uint8_t*>(request->m_buffer & ~static_cast<uintptr_t>(3));
    GetFileIndex(&request->m_file);
    pgStreamerFile* const file = &s_files[request->m_file];
    if (g_diskCache != nullptr) {
        g_diskCache->Suspend();
    }

    const uint32_t seekStart = GetTickCount();
    file->m_device->Seek(file->m_handle, request->m_offset, fiDevice::kSeekBegin);
    const uint32_t seekTime = GetTickCount() - seekStart;

    uint32_t rest = request->m_size;
    int32_t bytesRead = 0;
    const uint32_t readStart = GetTickCount();
    while (rest != 0 && request->m_buffer != 0) {
        const uint32_t pieceSize = rest < kPieceSize ? rest : kPieceSize;
        const uint32_t pieceRead = file->m_device->Read(file->m_handle, out, pieceSize);
        bytesRead += pieceRead;
        Sleep(1);
        rest -= pieceRead;
        out += pieceRead;
        if ((request->m_buffer & kCancelled) != 0) {
            request->m_buffer = 0;
        }
        if (pieceRead < pieceSize) {
            break;
        }
    }
    if (request->m_buffer == 0) {
        rage_DebugLog("pgStreamer - Canceled a request while it was in progress");
    } else if (file->m_isCacheable) {
        // The original first writes the data from the cache to memory.
        DiskCache::Copy(file, request);
    }

    s_times.m_seekTime += seekTime;
    s_times.m_readTime += GetTickCount() - readStart;
    ++s_times.m_readCount;
    s_totalBytesRead += bytesRead;
    if (g_diskCache != nullptr) {
        g_diskCache->Resume(true);
    }
    if (request->m_buffer != 0 && (request->m_buffer & kCancelled) == 0) {
        request->m_callback(request->m_userData, reinterpret_cast<void*>(request->m_buffer),
                            request->m_offset, bytesRead);
    }

    CriticalSectionLock lock(s_pendingLock);
    AddPendingReads(file, -1);
}

/** The streaming thread. @ 0x820F8250 | size: 0xB8 */
void RunStreamer(void*) {
    for (;;) {
        pgStreamerRequest* const request = s_queue.Pop();
        if (request->m_callback == nullptr) {
            ExitThread(0);
        }
        ProcessRequest(request);
    }
}

/** Copies a name with an end that is cut off if it is too long. */
void CopyName(char* out, const char* name, int maximumLength) {
    int i = 0;
    for (; i < maximumLength && name[i] != '\0'; ++i) {
        out[i] = name[i];
    }
    out[i] = '\0';
}

/** Releases the semaphore of a pgFileLoad. @ 0x820F8308 | size: 0x10 */
void SignalLoadDone(void* semaphore, void*, int32_t, int32_t) {
    sysIpcReleaseSema(semaphore, 1, nullptr);
}

} // namespace

/** pgStreamer::Init @ 0x820F8A00 | size: 0xFC */
void pgStreamer::Init() {
    s_fileCapacity = kMaxFiles;
    s_files = new pgStreamerFile[kMaxFiles];
    for (int i = 0; i < kMaxFiles; ++i) {
        s_files[i].m_id = i;
        s_files[i].m_handle = fiDevice::kInvalidHandle;
        s_files[i].m_pendingReads = i + 1 != kMaxFiles ? i + 1 : -1;
    }
    s_firstFreeFile = 0;
    if (!g_synchronousOption.IsSet()) {
        rage_RegisterThread(RunStreamer, nullptr, 0x10000, 6, "[RAGE] pgStreamer::Worker", 1, 0);
    }
}

/** pgStreamer::Open @ 0x820F8520 | size: 0x3D8 */
int32_t pgStreamer::Open(const char* name, uint32_t* size, bool isCacheable) {
    if (s_firstFreeFile == -1) {
        rage_DebugLog("pgStreamer::Open - out of handles");
        return -1;
    }
    pgStreamerFile* const file = &s_files[s_firstFreeFile];
    const bool canCache = !s_noDiskCacheOption.IsSet()
                       && (g_diskCache == nullptr || g_diskCache->m_isEnabled);
    file->m_isCacheable = canCache && isCacheable;

    char path[0x80];
    fiDevice* device;
    // The original does not test for a cache here, and would crash without one.
    if (name[0] == '$' && file->m_isCacheable && g_diskCache != nullptr) {
        fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), name, "", 0);
        device = fiDevice::GetDevice(path, true);
        file->m_time = device->GetFileTime(path);
        const int64_t fileSize = device->GetFileSize(path);

        char copyPath[0x80];
        g_diskCache->MakePath(copyPath, name + 1);
        fiDevice* const copyDevice = fiDevice::GetDevice(copyPath, true);
        const uint64_t copyTime = copyDevice->GetFileTime(copyPath);
        const int64_t copySize = copyDevice->GetFileSize(copyPath);
        // The hard disk does not store the lower half of the time exactly.
        if (copyTime >> 32 != 0 && copyTime >> 32 == file->m_time >> 32 && copySize == fileSize) {
            file->m_isCacheable = false;
            device = copyDevice;
            CopyName(path, copyPath, sizeof(path) - 1);
        }
    } else {
        fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), name, "", 0);
        device = fiDevice::GetDevice(path, true);
    }
    if (device == nullptr) {
        rage_DebugLog("pgStreamer::Open - unable to find device");
        return -1;
    }

    file->m_device = device;
    const int32_t handle = device->Open(path, true);
    CopyName(file->m_name, name, sizeof(file->m_name) - 1);
    if (handle == fiDevice::kInvalidHandle) {
        return -1;
    }
    file->m_size = file->m_device->Size(handle);
    file->m_handle = handle;
    if (size != nullptr) {
        *size = file->m_size;
    }
    s_firstFreeFile = file->m_pendingReads;
    file->m_pendingReads = 0;
    return file->m_id;
}

/** pgStreamer::Read @ 0x820F8318 | size: 0x204 */
const pgStreamerRequest* pgStreamer::Read(int32_t file, void* buffer, int32_t offset, uint32_t size,
                                          pgStreamerCallback callback, void* userData) {
    pgStreamerRequest request = { file, reinterpret_cast<uintptr_t>(buffer), offset, size,
                                  callback, userData };
    if (!GetFileIndex(&file)) {
        rage_DebugLog("pgStreamer::Read - invalid handle");
        return nullptr;
    }
    {
        CriticalSectionLock lock(s_pendingLock);
        AddPendingReads(&s_files[file], 1);
    }
    if (g_synchronousOption.IsSet()) {
        ProcessRequest(&request);
        return reinterpret_cast<const pgStreamerRequest*>(static_cast<intptr_t>(-1));
    }

    const pgStreamerRequest* const queued = s_queue.Push(request);
    if (queued == nullptr) {
        rage_DebugLog("pgStreamer::Read - command queue is full");
        // By mistake the original uses the count of all reads as an address
        // here, and takes 1 from what is there.
        CriticalSectionLock lock(s_pendingLock);
        AddPendingReads(&s_files[file], -1);
    }
    return queued;
}

/** pgStreamer::Close @ 0x820F88F8 | size: 0x104 */
bool pgStreamer::Close(int32_t file) {
    if (!GetFileIndex(&file)) {
        rage_DebugLog("pgStreamer::Close - invalid handle");
        return false;
    }
    pgStreamerFile* const closed = &s_files[file];
    if (__atomic_load_n(&closed->m_pendingReads, __ATOMIC_SEQ_CST) != 0) {
        rage_DebugLog("pgStreamer::Close - waiting for pending reads");
        while (__atomic_load_n(&closed->m_pendingReads, __ATOMIC_SEQ_CST) != 0) {
            Sleep(10);
        }
        rage_DebugLog("...pending reads complete.");
    }
    if (closed->m_handle != fiDevice::kInvalidHandle) {
        closed->m_device->Close(closed->m_handle);
    }
    closed->m_handle = fiDevice::kInvalidHandle;
    closed->m_pendingReads = s_firstFreeFile;
    closed->m_id += s_fileCapacity;
    s_firstFreeFile = file;
    return true;
}

/** pgStreamer::Drain @ 0x820F8B00 | size: 0x60 */
void pgStreamer::Drain() {
    if (__atomic_load_n(&s_pendingReads, __ATOMIC_SEQ_CST) != 0) {
        rage_DebugLog("pgStreamer::Drain - waiting for pending operations");
        while (__atomic_load_n(&s_pendingReads, __ATOMIC_SEQ_CST) != 0) {
            Sleep(10);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Whole files
// ─────────────────────────────────────────────────────────────────────────────

/** pgFileLoad_Open @ 0x820F8D18 | size: 0xF8 */
bool pgFileLoad_Open(const char* name, pgFileLoad* load) {
    char fileName[0x100];
    strcpy(fileName, name);
    if (strchr(fileName, '.') == nullptr) {
        strcat(fileName, ".");
        strcat(fileName, g_resourceExtension);
    }
    load->m_request = nullptr;
    load->m_file = pgStreamer::Open(fileName, &load->m_size, false);
    return load->m_file != -1;
}

/** pgFileLoad_Start @ 0x820F8C38 | size: 0xE0 */
void* pgFileLoad_Start(const char* name, pgFileLoad* load, void* buffer) {
    if (!pgFileLoad_Open(name, load)) {
        return nullptr;
    }
    load->m_doneSemaphore = CreateSemaphoreA(nullptr, 0, 1, nullptr);
    load->m_buffer = buffer != nullptr ? buffer : rage_AllocateResourceMemory(load->m_size);
    load->m_request = pgStreamer::Read(load->m_file, load->m_buffer, 0, load->m_size,
                                       SignalLoadDone, load->m_doneSemaphore);
    if (load->m_request != nullptr) {
        return load->m_buffer;
    }

    // The file stays open.
    if (buffer == nullptr) {
        if (load->m_buffer != nullptr) {
            rage_UntrackMemory(load->m_buffer);
            XMemFree(load->m_buffer, kPhysicalMemory);
        }
        load->m_buffer = nullptr;
    }
    sysIpcHandle_Close(load->m_doneSemaphore);
    load->m_doneSemaphore = nullptr;
    return nullptr;
}

/** pgFileLoad_Finish @ 0x820F9178 | size: 0x90 */
bool pgFileLoad_Finish(pgFileLoad* load, bool isWaiting) {
    if (isWaiting) {
        sysThread_WaitTimeout(load->m_doneSemaphore, kForever);
    } else if (sysThread_WaitTimeout(load->m_doneSemaphore, 0) != 0) {
        return false;
    }
    sysIpcHandle_Close(load->m_doneSemaphore);
    load->m_doneSemaphore = nullptr;
    load->m_request = nullptr;
    pgStreamer::Close(load->m_file);
    load->m_file = -1;
    return true;
}
