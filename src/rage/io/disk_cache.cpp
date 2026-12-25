/**
 * disk_cache.cpp — copies of disc files on the hard disk
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/disk_cache.hpp"

#include <cstring>

#include "rage/fiDevice.hpp"
#include "rage/pgStreamer.hpp"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0

DiskCache* g_diskCache;     // @ 0x82606608

namespace {

const uint32_t kForever = 0xFFFFFFFF;
const uint32_t kNoThread = 0xFFFFFFFF;
const uint32_t kAllThreadAccess = 0x1F03FF;

/** The names of all copies, oldest first, one in each line. */
const char kListName[] = "cache:\\rockstar.cachelist";
const char kNewListName[] = "cache:\\rockstar.cachelist.new";
const char kDrive[] = "cache:\\";

} // namespace

/** DiskCache::Suspend @ 0x822E8058 | size: 0xF0 */
void DiskCache::Suspend() {
    sysThread_WaitTimeout(m_lock, kForever);
    if (!m_isSuspendDisabled && !m_isSwitchingDisabled) {
        sysThread_WaitTimeout(m_discSemaphore, kForever);
        m_isDiscInUse = true;
        if (m_isRunning && !m_isSuspendDisabled && m_threadId != kNoThread) {
            sysThread_WaitTimeout(m_threadSemaphore, kForever);
            void* const thread = OpenThread(kAllThreadAccess, 0, m_threadId);
            if (thread != nullptr) {
                SuspendThread(thread);
                sysIpcHandle_Close(thread);
            }
            sysIpcReleaseSema(m_threadSemaphore, 1, nullptr);
            m_isRunning = false;
        }
    }
    sysIpcReleaseSema(m_lock, 1, nullptr);
}

/** DiskCache::Resume @ 0x822E8148 | size: 0xF8 */
void DiskCache::Resume(bool isAfterRead) {
    sysThread_WaitTimeout(m_lock, kForever);
    if (!m_isSuspendDisabled && !m_isSwitchingDisabled) {
        if (isAfterRead) {
            m_isDiscInUse = false;
            sysIpcReleaseSema(m_discSemaphore, 1, nullptr);
        } else {
            m_isPaused = false;
        }
        if (!m_isPaused && !m_isRunning && !m_isSuspendDisabled && m_threadId != kNoThread) {
            void* const thread = OpenThread(kAllThreadAccess, 0, m_threadId);
            if (thread != nullptr) {
                ResumeThread(thread);
                sysIpcHandle_Close(thread);
            }
            m_isRunning = true;
        }
    }
    sysIpcReleaseSema(m_lock, 1, nullptr);
}

void DiskCache::MakePath(char* out, const char* name) const {
    strcpy(out, m_folder);
    strcat(out, name);
    for (char* p = out; *p != '\0';) {      // not the first character
        if (*++p == '/') {
            *p = '\\';
        }
    }
}

/** DiskCache::IsSameFile @ 0x822E7F28 | size: 0x12C */
bool DiskCache::IsSameFile(const char* name, const char* copyName) const {
    fiDevice* const device = fiDevice::GetDevice(name, true);
    if (device == nullptr) {
        rage_DebugLog("DISKCACHE: srcDevice = NULL on file %s", name);
        return false;
    }
    fiDevice* const copyDevice = fiDevice::GetDevice(copyName, true);
    if (copyDevice == nullptr) {
        rage_DebugLog("DISKCACHE: dstDevice = NULL on file %s", name);
        return false;
    }
    const auto size = static_cast<uint32_t>(device->GetFileSize(name));
    if (size == 0) {
        rage_DebugLog("DISKCACHE: Filesize of file %s is 0!", name);
        return false;
    }
    // The hard disk does not store the lower half of the time exactly.
    const uint64_t time = device->GetFileTime(name);
    const uint64_t copyTime = copyDevice->GetFileTime(copyName);
    return time >> 32 == copyTime >> 32
        && static_cast<uint32_t>(copyDevice->GetFileSize(copyName)) == size;
}

/** DiskCache::MakeRoom @ 0x822E8240 | size: 0x31C */
bool DiskCache::MakeRoom(const pgStreamerFile& file) {
    constexpr int kBufferSize = 0x800;

    fiDevice* const device = file.m_device;
    uint64_t freeForCaller, total, freeSpace;
    const bool isDriveKnown = GetDiskFreeSpaceEx(kDrive, &freeForCaller, &total, &freeSpace) != 0;
    if (!isDriveKnown) {
        return false;
    }
    while (freeSpace < static_cast<uint32_t>(file.m_size)) {
        const auto listSize = static_cast<int32_t>(device->GetFileSize(kListName));
        const int32_t list = device->Open(kListName, false);
        if (list == fiDevice::kInvalidHandle) {
            return false;
        }

        char name[0x100];
        device->Read(list, name, sizeof(name));
        uint32_t nameLength = 0;
        while (nameLength < sizeof(name) && name[nameLength] != '\n') {
            ++nameLength;
        }
        if (nameLength == sizeof(name)) {
            device->Close(list);
            return false;
        }
        name[nameLength] = '\0';
        device->Delete(name);

        // Copy the rest of the list.
        const int32_t newList = device->Create(kNewListName);
        if (newList != fiDevice::kInvalidHandle) {
            const auto lineLength = static_cast<int32_t>(strlen(name)) + 1;
            int32_t rest = listSize - lineLength;
            device->Seek(list, lineLength, fiDevice::kSeekBegin);
            while (rest != 0) {
                char buffer[kBufferSize];
                device->Read(list, buffer, sizeof(buffer));
                if (rest < kBufferSize) {
                    device->Write(newList, buffer, rest);
                    break;
                }
                device->Write(newList, buffer, sizeof(buffer));
                rest -= kBufferSize;
            }
            device->Close(newList);
        }
        device->Close(list);
        device->Delete(kListName);
        MoveFile(kNewListName, kListName);
        GetDiskFreeSpaceEx(kDrive, &freeForCaller, &total, &freeSpace);
    }
    return true;
}

/**
 * DiskCache::Copy @ 0x822E8560 | size: 0x470
 *
 * Writes as many bytes as the file has, so the request must be for all of it.
 */
void DiskCache::Copy(pgStreamerFile* file, pgStreamerRequest* request) {
    const uint32_t kPieceSize = 0x20000;
    const uintptr_t kCancelled = 1;

    pgStreamerFile copy = *file;
    char path[0x80];
    g_diskCache->MakePath(path, file->m_name + 1);
    copy.m_device = fiDevice::GetDevice(path, true);
    if (!MakeRoom(copy)) {
        return;
    }
    int32_t list = copy.m_device->Open(kListName, false);
    if (list == fiDevice::kInvalidHandle) {
        list = copy.m_device->Create(kListName);
        if (list == fiDevice::kInvalidHandle) {
            return;
        }
    }
    file->m_device->Close(file->m_handle);
    *file = copy;

    fiDevice* const device = file->m_device;
    device->Seek(list, 0, fiDevice::kSeekEnd);
    device->Write(list, path, static_cast<int32_t>(strlen(path)));
    device->Write(list, "\n", 1);
    device->Close(list);

    file->m_handle = device->Create(path);
    if (file->m_handle == fiDevice::kInvalidHandle) {
        return;
    }
    device->Seek(file->m_handle, request->m_offset, fiDevice::kSeekBegin);
    rage_DebugLog("Caching file: %s", path);

    uint32_t rest = file->m_size;
    auto* data = reinterpret_cast<const uint8_t*>(request->m_buffer);
    while (rest != 0 && request->m_buffer != 0) {
        const uint32_t pieceSize = rest < kPieceSize ? rest : kPieceSize;
        const uint32_t written = device->Write(file->m_handle, data, pieceSize);
        Sleep(1);
        rest -= written;
        data += written;
        if ((request->m_buffer & kCancelled) != 0) {
            request->m_buffer = 0;
        }
        if (written < pieceSize) {
            break;
        }
    }
    if (request->m_buffer == 0) {
        rage_DebugLog("pgStreamer - Cancelled a cache request while it was in progress");
    }
    device->Close(file->m_handle);

    if (request->m_buffer != 0 && device->GetFileSize(path) == static_cast<int64_t>(request->m_size)) {
        device->SetFileTime(path, file->m_time);
        size_t length = strlen(path);
        if (length > sizeof(file->m_name) - 1) {
            length = sizeof(file->m_name) - 1;
        }
        memcpy(file->m_name, path, length);
        file->m_name[length] = '\0';
    } else {
        device->Delete(path);
    }
    file->m_handle = device->Open(file->m_name, true);
}
