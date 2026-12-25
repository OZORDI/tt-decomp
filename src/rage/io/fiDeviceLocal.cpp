/**
 * fiDeviceLocal.cpp — files of the console's own file system
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdio>
#include <cstring>

#include "rage/dirty_disc.hpp"
#include "rage/fiDevice.hpp"
#include "rage/rage_string.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);     // empty in this build @ 0x8240E6D0

namespace {

const int kNameSize = 0x100;

/** Copies a name of up to 0xFF characters with '\' in place of '/', whatever the size is. @ 0x822EA378 | size: 0x50 */
const char* CopySystemName(char* out, int /*size*/, const char* name) {
    int i = 0;
    for (; i < kNameSize - 1 && name[i] != '\0'; ++i) {
        out[i] = name[i] == '/' ? '\\' : name[i];
    }
    out[i] = '\0';
    return out;
}

/** Devices use 32-bit handles, and so does the system. */
int32_t ToDeviceHandle(void* handle) {
    return static_cast<int32_t>(reinterpret_cast<intptr_t>(handle));
}

void* ToSystemHandle(int32_t handle) {
    return reinterpret_cast<void*>(static_cast<intptr_t>(handle));
}

void CopyFindData(const WIN32_FIND_DATA& from, fiFindData* to) {
    CopySystemName(to->m_name, kNameSize, from.cFileName);
    to->m_size = static_cast<int64_t>(static_cast<uint64_t>(from.nFileSizeHigh) << 32
                                      | from.nFileSizeLow);
    to->m_writeTime = static_cast<uint64_t>(from.ftLastWriteTime[0]) << 32 | from.ftLastWriteTime[1];
    to->m_attributes = from.dwFileAttributes;
}

} // namespace

/** fiDeviceLocal::Open @ 0x822EA3C8 | size: 0x68 */
int32_t fiDeviceLocal::Open(const char* name, bool isReadOnly) {
    char systemName[kNameSize];
    CopySystemName(systemName, kNameSize, name);
    return ToDeviceHandle(CreateFile(
        systemName, static_cast<uint32_t>(isReadOnly ? kGenericRead : kGenericRead | kGenericWrite),
        isReadOnly ? kFileShareRead : kFileShareRead | kFileShareWrite, nullptr, kOpenExisting,
        kFileAttributeNormal, nullptr));
}

/** fiDeviceLocal::Create @ 0x822EA430 | size: 0x48 */
int32_t fiDeviceLocal::Create(const char* name) {
    char systemName[kNameSize];
    CopySystemName(systemName, kNameSize, name);
    return ToDeviceHandle(CreateFile(
        systemName, static_cast<uint32_t>(kGenericRead | kGenericWrite), kFileShareRead, nullptr,
        kCreateAlways, kFileAttributeNormal, nullptr));
}

/** fiDeviceLocal::Seek @ 0x822EA478 | size: 0x10 — the origins are the system's. */
int32_t fiDeviceLocal::Seek(int32_t handle, int32_t offset, int32_t origin) {
    return static_cast<int32_t>(SetFilePointer(ToSystemHandle(handle), offset, nullptr,
                                               static_cast<uint32_t>(origin)));
}

/** fiDeviceLocal::Write @ 0x822EA488 | size: 0x48 */
int32_t fiDeviceLocal::Write(int32_t handle, const void* buffer, int32_t size) {
    uint32_t written;
    return WriteFile(ToSystemHandle(handle), buffer, static_cast<uint32_t>(size), &written, nullptr)
        ? static_cast<int32_t>(written) : -1;
}

/** fiDeviceLocal::Read @ 0x822EA4D0 | size: 0x80 */
int32_t fiDeviceLocal::Read(int32_t handle, void* buffer, int32_t size) {
    uint32_t bytesRead;
    while (!ReadFile(ToSystemHandle(handle), buffer, static_cast<uint32_t>(size), &bytesRead,
                     nullptr)) {
        rage_DebugLog("ReadFile returned %d, retrying", GetLastError());
        ShowDirtyDiscError();
    }
    return static_cast<int32_t>(bytesRead);
}

/** fiDeviceLocal::Close, FindFileEnd @ 0x822EA550 | size: 0x38 */
int32_t fiDeviceLocal::Close(int32_t handle) {
    return sysIpcHandle_Close(ToSystemHandle(handle)) ? 0 : -1;
}

int32_t fiDeviceLocal::FindFileEnd(int32_t handle) {
    return sysIpcHandle_Close(ToSystemHandle(handle)) ? 0 : -1;
}

/** fiDeviceLocal::SetEndOfFile @ 0x822EA930 | size: 0x38 */
bool fiDeviceLocal::SetEndOfFile(int32_t handle) {
    return ::SetEndOfFile(ToSystemHandle(handle)) != 0;
}

/** fiDeviceLocal::GetFileSize @ 0x822EA588 | size: 0x90 */
int64_t fiDeviceLocal::GetFileSize(const char* name) {
    char systemName[kNameSize];
    CopySystemName(systemName, kNameSize, name);
    void* const file = CreateFile(systemName, static_cast<uint32_t>(kGenericRead),
                                  kFileShareRead | kFileShareWrite, nullptr, kOpenExisting,
                                  kFileAttributeNormal, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    int64_t size = 0;
    GetFileSizeEx(file, &size);
    sysIpcHandle_Close(file);
    return size;
}

/** fiDeviceLocal::GetFileTime @ 0x822EA618 | size: 0x98 — when the file was last written. */
uint64_t fiDeviceLocal::GetFileTime(const char* name) {
    char systemName[kNameSize];
    CopySystemName(systemName, kNameSize, name);
    void* const file = CreateFile(systemName, static_cast<uint32_t>(kGenericRead),
                                  kFileShareRead | kFileShareWrite, nullptr, kOpenExisting,
                                  kFileAttributeNormal, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    int64_t time = 0;
    ::GetFileTime(file, nullptr, nullptr, &time);
    sysIpcHandle_Close(file);
    return static_cast<uint64_t>(time);
}

/** fiDeviceLocal::SetFileTime @ 0x822EA6B0 | size: 0xA8 */
bool fiDeviceLocal::SetFileTime(const char* name, uint64_t time) {
    char systemName[kNameSize];
    CopySystemName(systemName, kNameSize, name);
    void* const file = CreateFile(systemName, static_cast<uint32_t>(kGenericRead | kGenericWrite),
                                  kFileShareRead | kFileShareWrite, nullptr, kOpenExisting,
                                  kFileAttributeNormal, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    const int64_t systemTime = static_cast<int64_t>(time);
    const bool isSet = ::SetFileTime(file, nullptr, nullptr, &systemTime) != 0;
    sysIpcHandle_Close(file);
    return isSet;
}

/** fiDeviceLocal::GetAttributes @ 0x822EA758 | size: 0x30 */
uint32_t fiDeviceLocal::GetAttributes(const char* name) {
    char systemName[kNameSize];
    return GetFileAttributes(CopySystemName(systemName, kNameSize, name));
}

/** fiDeviceLocal::SetAttributes @ 0x822EA788 | size: 0x50 */
bool fiDeviceLocal::SetAttributes(const char* name, uint32_t attributes) {
    char systemName[kNameSize];
    return SetFileAttributes(CopySystemName(systemName, kNameSize, name), attributes) != 0;
}

/** fiDeviceLocal::Delete @ 0x822EA968 | size: 0x48 */
bool fiDeviceLocal::Delete(const char* name) {
    char systemName[kNameSize];
    return DeleteFile(CopySystemName(systemName, kNameSize, name)) != 0;
}

/** fiDeviceLocal::MakeDirectory @ 0x822EA9B0 | size: 0x48 */
bool fiDeviceLocal::MakeDirectory(const char* name) {
    char systemName[kNameSize];
    return CreateDirectory(CopySystemName(systemName, kNameSize, name), nullptr) != 0;
}

/** fiDeviceLocal::FindFileBegin @ 0x822EA7D8 | size: 0xC0 — lists a folder. */
int32_t fiDeviceLocal::FindFileBegin(const char* name, fiFindData* data) {
    char systemName[kNameSize];
    char pattern[kNameSize];
    WIN32_FIND_DATA found;
    snprintf(pattern, sizeof(pattern), "%s\\*", CopySystemName(systemName, kNameSize, name));
    void* const search = FindFirstFile(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return kInvalidHandle;
    }
    CopyFindData(found, data);
    return ToDeviceHandle(search);
}

/** fiDeviceLocal::FindFileNext @ 0x822EA898 | size: 0x98 */
bool fiDeviceLocal::FindFileNext(int32_t handle, fiFindData* data) {
    WIN32_FIND_DATA found;
    if (!FindNextFile(ToSystemHandle(handle), &found)) {
        return false;
    }
    CopyFindData(found, data);
    return true;
}

// Shared by all levels of UnmakeDirectory.
static fiFindData s_data;           // @ 0x8271ABB0
static char s_path[0x200];          // @ 0x8271A9B0

/**
 * fiDeviceLocal::UnmakeDirectory @ 0x822EA9F8 | size: 0x228
 *
 * Deleting something ends the search, so it starts again each time. The search
 * data and the path are shared by all levels: `name` is the shared path itself
 * in the calls for subfolders, and each level cuts it back to its own length.
 * Entries that start with '.' stay.
 */
bool fiDeviceLocal::UnmakeDirectory(const char* name, bool isRecursive) {
    if (isRecursive) {
        const size_t nameLength = name != nullptr ? strlen(name) : 0;
        int32_t search = FindFileBegin(name, &s_data);
        if (search != kInvalidHandle) {
            bool isDone;
            do {
                if (s_data.m_name[0] == '.') {
                    isDone = !FindFileNext(search, &s_data);
                    continue;
                }
#if defined(__powerpc__)
                // For a subfolder `name` is s_path: this prints over the text that it reads from.
                rage_snprintf(s_path, sizeof(s_path), "%s\\%s", name, s_data.m_name);
#else
                if (name != s_path) {
                    snprintf(s_path, sizeof(s_path), "%s", name);
                }
                snprintf(s_path + nameLength, sizeof(s_path) - nameLength, "\\%s", s_data.m_name);
#endif
                if ((s_data.m_attributes & fiFindData::kDirectory) != 0) {
                    FindFileEnd(search);
                    isDone = !UnmakeDirectory(s_path, true);
                    s_path[nameLength] = '\0';
                    if (!isDone) {
                        search = FindFileBegin(s_path, &s_data);
                    }
                } else {
                    isDone = !Delete(s_path);
                    if (!isDone) {
                        s_path[nameLength] = '\0';
                        FindFileEnd(search);
                        search = FindFileBegin(s_path, &s_data);
                    }
                }
            } while (!isDone);
            FindFileEnd(search);
        }
    }
    return RemoveDirectory(name) != 0;
}
