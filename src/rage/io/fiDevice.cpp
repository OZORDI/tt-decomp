/**
 * fiDevice.cpp — device defaults, mounted paths and the memory device
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiDevice.hpp"
#include "rage/endian.hpp"

#include <cstdlib>
#include <cstring>

#include "../memory/alternate_allocator.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // empty in this build @ 0x8240E6D0

fiDeviceLocal  g_deviceLocal;       // @ 0x825D0070
fiDeviceMemory g_deviceMemory;      // @ 0x825D0074

// ─────────────────────────────────────────────────────────────────────────────
// Defaults
// ─────────────────────────────────────────────────────────────────────────────

/** fiDevice::Size @ 0x822E1A10 | size: 0x80 */
int32_t fiDevice::Size(int32_t handle) {
    const int32_t position = Seek(handle, 0, kSeekCurrent);
    const int32_t size = Seek(handle, 0, kSeekEnd);
    Seek(handle, position, kSeekBegin);
    return size;
}

/** fiDevice::GetFileSize @ 0x822E1988 | size: 0x88 */
int64_t fiDevice::GetFileSize(const char* name) {
    const int32_t handle = Open(name, true);
    if (handle == kInvalidHandle) {
        return 0;
    }
    const int32_t size = Seek(handle, 0, kSeekEnd);
    Close(handle);
    return size;
}

/** fiDevice::ReadResourceHeader @ 0x822E1A90 | size: 0xB8 */
bool fiDevice::ReadResourceHeader(const char* name, uint32_t (&header)[8]) {
    constexpr uint32_t kMagic = 0x63737272;     // "csrr"

    const int32_t handle = Open(name, true);
    if (handle == kInvalidHandle) {
        return false;
    }
    const bool isResource = Read(handle, header, sizeof(header)) == sizeof(header)
                         && SwapBigEndian(header[0]) == kMagic;
    Close(handle);
    return isResource;
}

// ─────────────────────────────────────────────────────────────────────────────
// Mounted paths
// ─────────────────────────────────────────────────────────────────────────────

int g_maxMounts = 16;                           // @ 0x825C4820

namespace {

atArray<fiMount> s_mounts;                      // @ 0x8262F368

fiDevice* s_defaultDevice = &g_deviceLocal;     // @ 0x825C481C
bool s_isDefaultReadOnly;                       // @ 0x826065EA  set when "default" is mounted

int NormalizePathCharacter(int character) {
    if (character >= 'A' && character <= 'Z') {
        character += 'a' - 'A';
    }
    return character == '\\' ? '/' : character;
}

/**
 * Compares up to `length` characters; case and the kind of slash do not matter.
 * Returns 0 if they are equal. @ 0x822E1218 | size: 0x88
 */
int ComparePaths(const char* a, const char* b, uint32_t length) {
    int first = 0;
    int second = 0;
    while (length != 0) {
        first = NormalizePathCharacter(static_cast<uint8_t>(*a++));
        second = NormalizePathCharacter(static_cast<uint8_t>(*b++));
        if (--length == 0 || first == 0 || first != second) {
            break;
        }
    }
    return first - second;
}

/** The array of the mounted paths gets its memory. @ 0x822E2198 | size: 0xF8 */
void CreateMounts() {
    s_mounts.Create(static_cast<uint16_t>(g_maxMounts));
}

/** The index of the first mount whose path starts with `path`, or -1. */
int FindMount(const char* path) {
    const uint32_t length = path != nullptr ? static_cast<uint32_t>(strlen(path)) : 0;
    for (int i = 0; i < s_mounts.GetCount(); ++i) {
        if (ComparePaths(s_mounts[i].m_path, path, length) == 0) {
            return i;
        }
    }
    return -1;
}

} // namespace

/** fiDevice::GetDevice @ 0x822E12A0 | size: 0x248 */
fiDevice* fiDevice::GetDevice(const char* name, bool isReadOnly) {
    if (strncmp(name, "memory:", 7) == 0) {
        return &g_deviceMemory;
    }
    if (strncmp(name, "tcpip:", 6) == 0) {
        return &g_deviceTcpIp;
    }
    if (strncmp(name, "cache:", 6) == 0 || strncmp(name, "game:", 5) == 0) {
        return &g_deviceLocal;
    }

    int longest = 0;
    int found = -1;
    for (int i = 0; i < s_mounts.GetCount(); ++i) {
        const fiMount& mount = s_mounts[i];
        if (ComparePaths(mount.m_path, name, mount.m_pathLength) == 0
            && mount.m_pathLength > longest) {
            longest = mount.m_pathLength;
            found = i;
        }
    }
    if (found == -1) {
        fiDevice* const device = s_defaultDevice;
        if (device == nullptr) {
            rage_DebugLog("fiDevice::GetDevice - Filename '%s' not in mount list, no default device", name);
        }
        return isReadOnly || !s_isDefaultReadOnly ? device : nullptr;
    }

    fiDevice* device = nullptr;
    if (s_mounts[found].m_devices.GetCount() == 1) {
        device = s_mounts[found].m_devices[0];
    } else {
        for (int i = s_mounts[found].m_devices.GetCount() - 1; i >= 0; --i) {
            const int32_t handle = s_mounts[found].m_devices[i]->Open(name, true);
            if (handle != kInvalidHandle) {
                s_mounts[found].m_devices[i]->Close(handle);
                device = s_mounts[found].m_devices[i];
                break;
            }
        }
    }
    return isReadOnly || s_mounts[found].m_isReadOnly == 0 ? device : nullptr;
}

/**
 * fiDevice::Mount @ 0x822E14E8 | size: 0x2C8
 *
 * The array of devices grows in 0x822E20C0.
 */
bool fiDevice::Mount(const char* path, fiDevice* device, bool /*unused*/) {
    if (strcmp(path, "default") == 0) {
        if (s_defaultDevice != nullptr) {
            return false;
        }
        s_defaultDevice = device;
        s_isDefaultReadOnly = true;
        return true;
    }
    if (path[0] == '\0' || strchr("/\\", path[strlen(path) - 1]) == nullptr) {
        rage_DebugLog("fiDevice::Mount - mount name must end in a slash");
        return false;
    }
    fiMount unused;   // the original makes one here and does nothing with it
    if (strlen(path) > fiMount::kMaxPathLength) {
        rage_DebugLog("fiDevice::Mount - mount name too long");
        return false;
    }

    if (s_mounts.GetCapacity() == 0) {
        CreateMounts();
    }
    const int found = FindMount(path);
    if (found == -1 && s_mounts.GetCount() == s_mounts.GetCapacity()) {
        return false;
    }
    fiMount& mount = found != -1 ? s_mounts[found] : s_mounts.Append();
    strcpy(mount.m_path, path);
    mount.m_pathLength = static_cast<uint16_t>(strlen(path));
    mount.m_isReadOnly = 1;
    mount.m_devices.Append(1) = device;
    return true;
}

/** fiDevice::Unmount @ 0x822E17B0 | size: 0x1D8 */
bool fiDevice::Unmount(const char* path) {
    if (strcmp(path, "default") == 0) {
        if (s_defaultDevice == nullptr) {
            return false;
        }
        s_defaultDevice = nullptr;
        return true;
    }

    const int found = FindMount(path);
    if (found == -1) {
        return false;
    }
    s_mounts[found].m_devices.Clear();
    for (int i = found; i < s_mounts.GetCount() - 1; ++i) {
        s_mounts[i] = s_mounts[i + 1];
    }
    s_mounts.Resize(static_cast<uint16_t>(s_mounts.GetCount() - 1));
    if (s_mounts.GetCount() == 0) {
        s_mounts.Reset();                       // the destructors are in 0x822E2290
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Memory device
// ─────────────────────────────────────────────────────────────────────────────

namespace {

struct MemoryFile {
    uint8_t* m_data;        // +0x00  null: free entry
    int32_t m_size;         // +0x04
    int32_t m_position;     // +0x08
    bool m_isOwned;         // +0x0C  freed when the file is closed
};

const int kMaxMemoryFiles = 16;
MemoryFile s_memoryFiles[kMaxMemoryFiles];      // @ 0x825F5BF0

MemoryFile* GetMemoryFile(int32_t handle) {
    return handle >= 0 && handle < kMaxMemoryFiles && s_memoryFiles[handle].m_data != nullptr
        ? &s_memoryFiles[handle] : nullptr;
}

/** Reads digits up to the first other character. @ 0x822E1B50 | size: 0xB0 */
uintptr_t ParseHex(const char* text) {
    uintptr_t value = 0;
    for (;; ++text) {
        const char character = *text;
        if (character >= '0' && character <= '9') {
            value = value * 16 + static_cast<uintptr_t>(character - '0');
        } else if (character >= 'a' && character <= 'f') {
            value = value * 16 + static_cast<uintptr_t>(character - 'a' + 10);
        } else if (character >= 'A' && character <= 'F') {
            value = value * 16 + static_cast<uintptr_t>(character - 'A' + 10);
        } else {
            return value;
        }
    }
}

/** Opens the block whose address starts at `address`, a part of `name`. */
int32_t OpenMemoryFile(const char* name, const char* address) {
    const uintptr_t data = ParseHex(address);
    const char* comma = strchr(name, ',');
    if (comma == nullptr) {
        return fiDevice::kInvalidHandle;
    }
    const int32_t size = atoi(comma + 1);
    comma = strchr(comma + 1, ',');
    if (comma == nullptr) {
        return fiDevice::kInvalidHandle;
    }
    const bool isOwned = atoi(comma + 1) != 0;

    for (int32_t i = 0; i < kMaxMemoryFiles; ++i) {
        MemoryFile& file = s_memoryFiles[i];
        if (file.m_data == nullptr) {
            file.m_data = reinterpret_cast<uint8_t*>(data);
            file.m_size = size;
            file.m_position = 0;
            file.m_isOwned = isOwned;
            return i;
        }
    }
    return fiDevice::kInvalidHandle;
}

} // namespace

/** fiDeviceMemory::Open @ 0x822E1C00 | size: 0x108 — the address may start with "0x". */
int32_t fiDeviceMemory::Open(const char* name, bool isReadOnly) {
    if (!isReadOnly || strncmp(name, "memory:", 7) != 0) {
        return kInvalidHandle;
    }
    return OpenMemoryFile(name, name[9] == 'x' ? name + 10 : name + 8);
}

/** fiDeviceMemory::Create @ 0x822E1D08 | size: 0xF0 */
int32_t fiDeviceMemory::Create(const char* name) {
    if (strncmp(name, "memory:", 7) != 0) {
        return kInvalidHandle;
    }
    return OpenMemoryFile(name, name + 8);
}

/** fiDeviceMemory::Read @ 0x822E1DF8 | size: 0xA0 */
int32_t fiDeviceMemory::Read(int32_t handle, void* buffer, int32_t size) {
    MemoryFile* const file = GetMemoryFile(handle);
    if (file == nullptr) {
        return -1;
    }
    const int32_t available = file->m_size - file->m_position;
    if (size > available) {
        size = available;
    }
    memcpy(buffer, file->m_data + file->m_position, static_cast<uint32_t>(size));
    file->m_position += size;
    return size;
}

/** fiDeviceMemory::Write @ 0x822E1E98 | size: 0xA8 */
int32_t fiDeviceMemory::Write(int32_t handle, const void* buffer, int32_t size) {
    MemoryFile* const file = GetMemoryFile(handle);
    if (file == nullptr) {
        return -1;
    }
    const int32_t available = file->m_size - file->m_position;
    const bool isTooLong = size > available;
    if (isTooLong) {
        size = available;
    }
    memcpy(file->m_data + file->m_position, buffer, static_cast<uint32_t>(size));
    file->m_position += size;
    return isTooLong ? 0 : size;
}

/** fiDeviceMemory::Close @ 0x822E1F40 | size: 0xE0 */
int32_t fiDeviceMemory::Close(int32_t handle) {
    MemoryFile* const file = GetMemoryFile(handle);
    if (file == nullptr) {
        return -1;
    }
    if (file->m_isOwned) {
        AlternateAllocatorScope scope;
        delete[] file->m_data;
    }
    file->m_data = nullptr;
    return 0;
}

/** fiDeviceMemory::Seek @ 0x822E2020 | size: 0xA0 — the position stays inside the block. */
int32_t fiDeviceMemory::Seek(int32_t handle, int32_t offset, int32_t origin) {
    MemoryFile* const file = GetMemoryFile(handle);
    if (file == nullptr) {
        return -1;
    }
    if (origin == kSeekEnd) {
        file->m_position = file->m_size + offset;
    } else if (origin == kSeekBegin) {
        file->m_position = offset;
    } else {
        file->m_position += offset;
    }
    if (file->m_position < 0) {
        file->m_position = 0;
    } else if (file->m_position > file->m_size) {
        file->m_position = file->m_size;
    }
    return file->m_position;
}
