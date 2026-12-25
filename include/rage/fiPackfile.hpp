/**
 * fiPackfile.hpp — archives (.rpf) as devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <zlib.h>

#include "rage/fiDevice.hpp"

namespace rage {

/**
 * fiPackfile — the files in an archive, read-only (vtable @ 0x8205A4D4)
 *
 * An archive starts with four little-endian words: 'RPF0', the size of the
 * table, the number of entries and an unused word. The table is at 0x800: the
 * entries, root folder first, and then their names. The files of a folder are
 * next to each other and sorted by name.
 */
struct fiPackfile : fiDevice {
    fiPackfile();                                                               // @ 0x822E3FC8
    ~fiPackfile() override;                                                     // [0]  @ 0x822E4050

    /** Names must start with the path that the archive is mounted on. */
    int32_t Open(const char* name, bool isReadOnly) override;                   // [1]  @ 0x822E4450
    int32_t Create(const char*) override { return kInvalidHandle; }             // [2]
    int32_t Read(int32_t handle, void* buffer, int32_t size) override;          // [3]  @ 0x822E4C08
    int32_t Write(int32_t, const void*, int32_t) override { return -1; }        // [4]
    int32_t Seek(int32_t handle, int32_t offset, int32_t origin) override;      // [5]  @ 0x822E4EA8
    int32_t Close(int32_t handle) override;                                     // [6]  @ 0x822E4AB0
    int32_t Size(int32_t handle) override;                                      // [7]  @ 0x822E4E68
    /** All files have the time of the archive. */
    uint64_t GetFileTime(const char*) override { return m_time; }               // [13] @ 0x822E50A0
    bool SetFileTime(const char*, uint64_t) override { return false; }          // [14]
    int32_t FindFileBegin(const char* name, fiFindData* data) override;         // [15] @ 0x822E4740
    bool FindFileNext(int32_t handle, fiFindData* data) override;               // [16] @ 0x822E4810
    int32_t FindFileEnd(int32_t handle) override;                               // [17] @ 0x822E48B8
    /** The archive's own handle, moved to the start of the file. */
    int32_t GetSystemHandle(int32_t handle) override;                           // [21] @ 0x822E43C8
    /** Open for a name without the path that the archive is mounted on. */
    virtual int32_t OpenRelative(const char* name, bool isReadOnly);            // [23] @ 0x822E4470

    /** Opens an archive and reads its table. @ 0x822E4110 */
    bool Load(const char* name);
    /** Makes the archive the device for a folder. @ 0x822E4328 */
    bool Mount(const char* path);

private:
    /** A file or folder (0x10 bytes). */
    struct Entry {
        uint32_t m_nameAndType;     // +0x00  top bit: folder; the rest: position of the name
        int32_t m_offset;           // +0x04  in the archive; for a folder, the first entry
        int32_t m_storedSize;       // +0x08  for a folder, the number of entries
        int32_t m_size;             // +0x0C

        bool IsFolder() const { return m_nameAndType >> 31 != 0; }
        uint32_t GetNameOffset() const { return m_nameAndType & 0x7FFFFFFF; }
        bool IsCompressed() const { return m_storedSize != m_size; }
    };

    /** An open file or a search (0x44 bytes). */
    struct OpenFile {
        const Entry* m_entry = nullptr;     // +0x00  null: not in use
        int32_t m_position;                 // +0x04  for a search, the entry of the folder
        int32_t m_storedPosition;           // +0x08  how much of a compressed file has been read
        z_stream m_inflate;                 // +0x0C
    };

    static constexpr int32_t kFirstFindHandle = 1000;

    int32_t OpenEntry(const char* name);                                        // @ 0x822E4488
    const Entry* FindEntry(const char* name) const;                             // @ 0x822E4908
    void FillFindData(fiFindData* data, const Entry& entry) const;              // @ 0x822E4648
    int32_t ReadCompressed(OpenFile& file, void* buffer, int32_t size);
    /** The number of a file that is not in use, or -1. */
    int32_t FindFreeFile() const;
    /** The open file for a handle, or null. */
    OpenFile* GetOpenFile(int32_t handle);

    const char* m_names = nullptr;          // +0x04
    Entry* m_entries = nullptr;             // +0x08
    int32_t m_archive = kInvalidHandle;     // +0x0C  handle of the archive
    uint64_t m_time = 0;                    // +0x10
    fiDevice* m_device = nullptr;           // +0x18  that has the archive
    int32_t m_mountPathLength;              // +0x1C
    atArray<OpenFile> m_openFiles;          // +0x20
};

}  // namespace rage

using rage::fiPackfile;

/** How many files an archive can have open; later archives use a new value. */
extern uint16_t g_packfileOpenFileCount;    // @ 0x825C4814
