/**
 * asset_store.hpp — where converted files are written
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same files as tools/assets/store.py writes and host_assets.cpp reads: store.bin has the
 * pieces, each one once, and a map for each archive says which pieces it is made of. In place of manifest.json there is
 * store.log, which only grows, so that an installation that was stopped goes on where it was.
 */
#pragma once

#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "installer/sha256.hpp"

namespace installer {

/** A piece of a file or of an archive that is in the store. */
struct StoredPiece {
    uint64_t m_offset;      // in the file
    uint64_t m_size;
    uint64_t m_place;       // in the store
};

struct FileRecord {
    uint64_t                 m_stored = 0;      // bytes in the archive
    uint64_t                 m_size = 0;        // bytes when it is unpacked
    Digest                   m_source{};        // of the original file as it was stored
    std::vector<int32_t>     m_classes;
    std::vector<StoredPiece> m_pieces;
};

/** Digests of the host's layouts by the name of the class. */
using ClassDigests = std::map<std::string, uint64_t>;

/** What store.log says. */
struct StoreContent {
    std::map<Digest, std::pair<uint64_t, uint64_t>> m_pieces;       // place and size
    std::unordered_map<std::string, FileRecord>     m_files;
    uint64_t                                        m_end = 0;
    size_t                                          m_validBytes = 0;    // of the log; 0: it is of no use
};
/** Changes nothing. Empty if there is no log, or if another version has written it. */
StoreContent ReadStoreLog(const std::string& folder);
/** Bytes in store.bin that the log does not confirm: AssetStore drops them. After an interruption these are the last files. More
 *  means that the log is missing, damaged or of another version, and that everything would be converted again. */
uint64_t GetUnconfirmedSize(const std::string& folder);
/** An interruption alone does not leave more than this. */
constexpr uint64_t kMostUnconfirmed = 500'000'000;

/** Added to the place of a piece that is in the store of the mods and not in that of the game. */
constexpr uint64_t kPlaceInMods = uint64_t{1} << 62;

class AssetStore {
public:
    /** Opens or makes the store in a folder. What another version has written, or what was not finished, is dropped.
     *  With `pBase` it is the store of the mods, and pieces of the game's store are not written again. */
    explicit AssetStore(std::string folder, const StoreContent* pBase = nullptr);
    ~AssetStore();
    AssetStore(const AssetStore&) = delete;
    AssetStore& operator=(const AssetStore&) = delete;

    /** Returns the place. A piece that is there already is not written again. */
    uint64_t Put(const Buffer& data, const Digest& digest);
    const FileRecord* Find(const std::string& path) const;
    void Keep(const std::string& path, FileRecord record);
    /** Everything up to here survives an interruption. */
    void Save();
    uint64_t End() const { return m_end; }
    /** Bytes that were written since the last Save(). */
    uint64_t Unsaved() const { return m_end - m_savedEnd; }

    /** Writes the map of an archive. The pieces are sorted; what lies between them is zero. */
    void WriteMap(const std::string& archive, uint64_t size, const std::vector<StoredPiece>& pieces,
                  const ClassDigests& classes) const;
    const std::string& Folder() const { return m_folder; }

private:
    void OpenLog();

    std::string m_folder;
    int m_file = -1;
    std::FILE* m_pLog = nullptr;
    uint64_t m_end = 0, m_savedEnd = 0;
    StoreContent m_content;
    const StoreContent* m_pBase;
    std::string m_waiting;                                          // lines for the log
};

/** An archive that was put together from a map; it can be read like any other. */
struct MappedArchive {
    SourcePtr                m_source;
    std::vector<StoredPiece> m_pieces;      // without those that are zero
    ClassDigests             m_classes;
};
/** Throws if there is none, or if another version has written it. */
MappedArchive OpenMappedArchive(const std::string& folder, const std::string& mapPath);

/** True if this program can use the archive: the layouts of its classes are those that the tables have. */
bool IsMapCurrent(const std::string& mapPath);

/** Writes a file next to the old one, which it then replaces. Makes the folders. */
void ReplaceFile(const std::string& path, const void* pData, size_t size);
void ReplaceFile(const std::string& path, const std::string& text);
void MakeFolders(const std::string& path);

}  // namespace installer
