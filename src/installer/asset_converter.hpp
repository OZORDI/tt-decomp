/**
 * asset_converter.hpp — converts the archives of the game for the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same as tools/assets/convert.py.
 */
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "installer/asset_store.hpp"
#include "installer/rpf_archive.hpp"

namespace installer {

/** The user has stopped the work, or the program goes to the background. */
class Stopped : public Error {
public:
    Stopped() : Error("stopped") {}
};

struct ArchiveFile {
    std::string m_path;         // in small letters: "assets/resource/props/props.rpf/paddle_uk.rpf/paddle_uk.xeck"
    SourcePtr   m_stored;       // packed if it has another size than m_size
    uint32_t    m_size;

    Buffer Read() const;
};
/** All files of an archive and of those in it. `path` is that of the archive. */
std::vector<ArchiveFile> ListArchive(const SourcePtr& source, const std::string& path);

struct ConvertOptions {
    int m_threads = 1;                                          // each needs up to 200 MB
    const std::atomic<bool>* m_pStop = nullptr;
    const StoreContent* m_pBase = nullptr;                      // files that are the same there are left out
    std::function<void(uint64_t bytes, const std::string& path)> m_done;     // bytes of the original
    /** Called for a file that cannot be converted; without it the first one ends the work. */
    std::function<void(const std::string& path, const std::string& reason)> m_failed;
};
/** Converts files that the store does not have yet from the same original, and keeps them there. */
void ConvertFiles(AssetStore& store, const std::vector<ArchiveFile>& files, const ConvertOptions& options);

/** Where the parts of an archive come from. */
struct BuildParts {
    /** Gives the converted file, or null if the archive is to have none. */
    std::function<const FileRecord*(const std::string& path)> m_find;
    /** Gives another archive in place of one in the archive, or null. May be missing. */
    std::function<SourcePtr(const std::string& path)> m_openArchive;
    /** Classes with the digests of their layouts that the files have besides those in their records. */
    ClassDigests m_classes;
};
/** Puts an archive together, with a new index, and writes its map. `name` has the path as it is on the disc. */
void BuildArchive(AssetStore& store, const SourcePtr& source, const std::string& name, const BuildParts& parts);

}  // namespace installer
