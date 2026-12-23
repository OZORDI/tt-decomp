/**
 * fiPackfile.cpp — archives (.rpf) as devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiPackfile.hpp"

#include <cstring>

#include "rage/dirty_disc.hpp"
#include "rage/endian.hpp"
#include "rage/fiAssetManager.hpp"
#include "../memory/alternate_allocator.hpp"

extern "C" void rage_DebugLog(const char* format, ...);                         // @ 0x8240E6D0
extern "C" void* sysMemAllocator_Allocate(uint32_t size, uint32_t alignment);   // @ 0x821861A0
extern "C" void sysMemAllocator_Free(void* memory);                             // @ 0x82186228

uint16_t g_packfileOpenFileCount = 16;      // @ 0x825C4814

namespace {

const int32_t kBufferSize = 0x1000;         // of compressed data

bool IsSlash(char character) {
    return character == '/' || character == '\\';
}

/** Compares the first part of a path with a lower-case name. */
int CompareFirstPart(const char* path, const char* name) {
    int a, b;
    do {
        a = static_cast<signed char>(*path++);
        b = static_cast<signed char>(*name++);
        if (a >= 'A' && a <= 'Z') {
            a += 'a' - 'A';
        } else if (IsSlash(static_cast<char>(a))) {
            a = 0;
        }
    } while (a != 0 && b != 0 && a == b);
    return a - b;
}

} // namespace

/** fiPackfile::fiPackfile @ 0x822E3FC8 | size: 0x88. The array of open files grows in 0x822E50A8. */
fiPackfile::fiPackfile() {
    for (uint16_t i = 0; i < g_packfileOpenFileCount; ++i) {
        m_openFiles.Append(1);
    }
}

/** fiPackfile::~fiPackfile @ 0x822E4050 | size: 0xC0 */
fiPackfile::~fiPackfile() {
    sysMemAllocator_Free(m_entries);
    if (m_device != nullptr && m_archive != kInvalidHandle) {
        m_device->Close(m_archive);
    }
}

/** fiPackfile::Load @ 0x822E4110 | size: 0x218 */
bool fiPackfile::Load(const char* name) {
    constexpr uint32_t kMagic = 0x30465052;     // "RPF0"

    char path[0x100];
    fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), name, "", 0);
    m_device = GetDevice(path, true);
    m_archive = m_device->Open(path, true);
    if (m_archive == kInvalidHandle) {
        ShowDirtyDiscError();
        return false;
    }
    m_time = m_device->GetFileTime(path);
    m_mountPathLength = static_cast<int32_t>(fiAssetManager_GetFileName(path) - path);

    uint32_t header[0x800 / sizeof(uint32_t)];
    m_device->Read(m_archive, header, sizeof(header));
    for (int i = 0; i < 4; ++i) {
        header[i] = SwapLittleEndian(header[i]);
    }
    if (header[0] != kMagic) {
        rage_DebugLog("'%s' is not a valid rpf file", name);
        m_device->Close(m_archive);
        m_archive = kInvalidHandle;
        ShowDirtyDiscError();
        return false;
    }

    const uint32_t tableSize = header[1];
    const uint32_t entryCount = header[2];
    void* const table = sysMemAllocator_Allocate(tableSize, 0x80);
    m_device->Read(m_archive, table, static_cast<int32_t>(tableSize));
    m_entries = static_cast<Entry*>(table);
    m_names = static_cast<const char*>(table) + entryCount * sizeof(Entry);

    auto* const words = static_cast<uint32_t*>(table);
    const uint32_t wordCount = entryCount * (sizeof(Entry) / sizeof(uint32_t));
    for (uint32_t i = 0; i < wordCount; ++i) {
        words[i] = SwapLittleEndian(words[i]);
    }
    return true;
}

/** fiPackfile::Mount @ 0x822E4328 | size: 0x9C */
bool fiPackfile::Mount(const char* path) {
    if (!fiDevice::Mount(path, this, true)) {
        return false;
    }
    m_mountPathLength = path != nullptr ? static_cast<int32_t>(strlen(path)) : 0;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Table
// ─────────────────────────────────────────────────────────────────────────────

/**
 * fiPackfile::FindEntry @ 0x822E4908 | size: 0x1A8
 *
 * Searches the folders of the path one after the other. An empty name is the
 * root folder. Returns null if there is no such entry.
 */
const fiPackfile::Entry* fiPackfile::FindEntry(const char* name) const {
    const Entry* entry = m_entries;
    if (IsSlash(*name)) {
        ++name;
    }
    if (name == nullptr || *name == '\0') {
        return entry;
    }

    do {
        uint32_t low = entry->m_offset;
        uint32_t high = low + entry->m_storedSize - 1;
        const char* entryName;
        entry = nullptr;
        while (low <= high) {
            const uint32_t middle = (low + high) >> 1;
            entryName = m_names + m_entries[middle].GetNameOffset();
            const int difference = CompareFirstPart(name, entryName);
            if (difference == 0) {
                entry = &m_entries[middle];
                break;
            }
            if (difference < 0) {
                high = middle - 1;
            } else {
                low = middle + 1;
            }
        }
        if (entry == nullptr) {
            return nullptr;
        }

        name += strlen(entryName);
        if (IsSlash(*name)) {
            ++name;
        }
    } while (entry->IsFolder() && *name != '\0');
    return entry;
}

/** fiPackfile::FillFindData @ 0x822E4648 | size: 0xF8 */
void fiPackfile::FillFindData(fiFindData* data, const Entry& entry) const {
    constexpr uint32_t kReadOnly = 1;

    const char* name = m_names + entry.GetNameOffset();
    char* out = data->m_name;
    for (int i = 0; i < 0xFF && *name != '\0'; ++i) {
        *out++ = *name++;
    }
    *out = '\0';
    data->m_size = entry.m_size;
    data->m_writeTime = m_time;
    data->m_attributes = (entry.IsFolder() ? fiFindData::kDirectory : 0) | kReadOnly;
}

int32_t fiPackfile::FindFreeFile() const {
    for (int32_t i = 0; i < g_packfileOpenFileCount; ++i) {
        if (m_openFiles[i].m_entry == nullptr) {
            return i;
        }
    }
    return -1;
}

fiPackfile::OpenFile* fiPackfile::GetOpenFile(int32_t handle) {
    if (handle < 0 || handle >= g_packfileOpenFileCount
        || m_openFiles[handle].m_entry == nullptr) {
        return nullptr;
    }
    return &m_openFiles[handle];
}

// ─────────────────────────────────────────────────────────────────────────────
// Files
// ─────────────────────────────────────────────────────────────────────────────

/** fiPackfile::Open @ 0x822E4450 | size: 0x20 */
int32_t fiPackfile::Open(const char* name, bool isReadOnly) {
    return isReadOnly ? OpenEntry(name + m_mountPathLength) : kInvalidHandle;
}

/** fiPackfile::OpenRelative @ 0x822E4470 | size: 0x18 */
int32_t fiPackfile::OpenRelative(const char* name, bool isReadOnly) {
    return isReadOnly ? OpenEntry(name) : kInvalidHandle;
}

/** fiPackfile::OpenEntry @ 0x822E4488 | size: 0x1C0 */
int32_t fiPackfile::OpenEntry(const char* name) {
    const Entry* const entry = FindEntry(name);
    if (entry == nullptr || entry->IsFolder()) {
        return kInvalidHandle;
    }
    const int32_t handle = FindFreeFile();
    if (handle == -1) {
        rage_DebugLog("Out of file descriptors");
        return kInvalidHandle;
    }

    OpenFile& file = m_openFiles[handle];
    memset(static_cast<void*>(&file), 0, sizeof(file));
    if (entry->IsCompressed()) {
        // The data has no zlib header.
        AlternateAllocatorScope scope;
        if (inflateInit2(&file.m_inflate, -15) != Z_OK) {
            rage_DebugLog("fiPackfile::Open(%s) - inflateInit failed.", name);
            return kInvalidHandle;
        }
    }
    file.m_entry = entry;
    file.m_position = 0;
    return handle;
}

/** fiPackfile::Close @ 0x822E4AB0 | size: 0x158 */
int32_t fiPackfile::Close(int32_t handle) {
    OpenFile* const file = GetOpenFile(handle);
    if (file == nullptr) {
        return -1;
    }
    if (file->m_entry->IsCompressed()) {
        AlternateAllocatorScope scope;
        inflateEnd(&file->m_inflate);
    }
    file->m_entry = nullptr;
    return 0;
}

/** Part of fiPackfile::Read. A damaged file makes it wait forever. */
int32_t fiPackfile::ReadCompressed(OpenFile& file, void* buffer, int32_t size) {
    z_stream& stream = file.m_inflate;
    uint8_t stored[kBufferSize];

    stream.next_out = static_cast<Bytef*>(buffer);
    stream.avail_out = size;
    while (stream.avail_out != 0) {
        if (stream.avail_in == 0) {
            int32_t storedSize = file.m_entry->m_storedSize - file.m_storedPosition;
            if (storedSize >= kBufferSize) {
                storedSize = kBufferSize;
            }
            m_device->Seek(m_archive, file.m_entry->m_offset + file.m_storedPosition, kSeekBegin);
            stream.avail_in = m_device->Read(m_archive, stored, storedSize);
            stream.next_in = stored;
            file.m_storedPosition += stream.avail_in;
        }

        int result;
        {
            AlternateAllocatorScope scope;
            result = inflate(&stream, Z_SYNC_FLUSH);
        }
        if (result == Z_STREAM_END) {
            break;
        }
        if (result < 0) {
            rage_DebugLog("Fatal disc error");
        }
    }

    // What is left in the buffer is read again next time.
    const int32_t bytesRead = size - static_cast<int32_t>(stream.avail_out);
    file.m_position += bytesRead;
    file.m_storedPosition -= stream.avail_in;
    stream.next_in = nullptr;
    stream.avail_in = 0;
    return bytesRead;
}

/** fiPackfile::Read @ 0x822E4C08 | size: 0x260 */
int32_t fiPackfile::Read(int32_t handle, void* buffer, int32_t size) {
    OpenFile* const file = GetOpenFile(handle);
    if (file == nullptr) {
        return -1;
    }
    const Entry& entry = *file->m_entry;
    if (entry.IsCompressed()) {
        return ReadCompressed(*file, buffer, size);
    }

    m_device->Seek(m_archive, entry.m_offset + file->m_position, kSeekBegin);
    const int32_t rest = entry.m_size - file->m_position;
    const int32_t bytesRead = m_device->Read(m_archive, buffer, size > rest ? rest : size);
    file->m_position += bytesRead;
    return bytesRead;
}

/**
 * fiPackfile::Seek @ 0x822E4EA8 | size: 0x1F8
 *
 * In a compressed file, it reads up to the new position, from the start of the
 * file if it has to go back.
 */
int32_t fiPackfile::Seek(int32_t handle, int32_t offset, int32_t origin) {
    OpenFile* const file = GetOpenFile(handle);
    if (file == nullptr) {
        return -1;
    }
    const Entry& entry = *file->m_entry;
    const bool isCompressed = entry.IsCompressed();
    if (isCompressed && static_cast<uint32_t>(origin) > kSeekEnd) {
        return -1;
    }

    int32_t position = offset;
    if (origin == kSeekEnd) {
        position += entry.m_size;
    } else if (origin == kSeekCurrent) {
        position += file->m_position;
    }
    if (position < 0) {
        position = 0;
    } else if (position > entry.m_size) {
        position = entry.m_size;
    }
    if (!isCompressed) {
        file->m_position = position;
        return position;
    }

    if (position < file->m_position) {
        file->m_position = 0;
        file->m_storedPosition = 0;
        AlternateAllocatorScope scope;
        inflateReset(&file->m_inflate);
    }
    uint8_t skipped[kBufferSize];
    while (position > file->m_position) {
        const int32_t rest = position - file->m_position;
        Read(handle, skipped, rest > kBufferSize ? kBufferSize : rest);
    }
    return position;
}

/** fiPackfile::Size @ 0x822E4E68 | size: 0x40 */
int32_t fiPackfile::Size(int32_t handle) {
    const OpenFile* const file = GetOpenFile(handle);
    return file != nullptr ? file->m_entry->m_size : -1;
}

/** fiPackfile::GetSystemHandle @ 0x822E43C8 | size: 0x88 */
int32_t fiPackfile::GetSystemHandle(int32_t handle) {
    const OpenFile* const file = GetOpenFile(handle);
    if (file == nullptr) {
        return kInvalidHandle;
    }
    m_device->Seek(m_archive, file->m_entry->m_offset, kSeekBegin);
    return m_archive;
}

// ─────────────────────────────────────────────────────────────────────────────
// Searches
// ─────────────────────────────────────────────────────────────────────────────

/** fiPackfile::FindFileBegin @ 0x822E4740 | size: 0xD0 — the name is a folder. */
int32_t fiPackfile::FindFileBegin(const char* name, fiFindData* data) {
    const Entry* const folder = FindEntry(name + m_mountPathLength);
    if (folder == nullptr || !folder->IsFolder() || folder->m_storedSize == 0) {
        return kInvalidHandle;
    }
    const int32_t handle = FindFreeFile();
    if (handle == -1) {
        return kInvalidHandle;
    }
    m_openFiles[handle].m_entry = folder;
    m_openFiles[handle].m_position = 0;
    FillFindData(data, m_entries[folder->m_offset]);
    return kFirstFindHandle + handle;
}

/** fiPackfile::FindFileNext @ 0x822E4810 | size: 0xA8 */
bool fiPackfile::FindFileNext(int32_t handle, fiFindData* data) {
    OpenFile* const search = GetOpenFile(handle - kFirstFindHandle);
    if (search == nullptr || ++search->m_position >= search->m_entry->m_storedSize) {
        return false;
    }
    FillFindData(data, m_entries[search->m_entry->m_offset + search->m_position]);
    return true;
}

/** fiPackfile::FindFileEnd @ 0x822E48B8 | size: 0x50 */
int32_t fiPackfile::FindFileEnd(int32_t handle) {
    OpenFile* const search = GetOpenFile(handle - kFirstFindHandle);
    if (search == nullptr) {
        return -1;
    }
    search->m_entry = nullptr;
    return 0;
}
