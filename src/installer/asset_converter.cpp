/**
 * asset_converter.cpp — converts the archives of the game for the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See tools/assets/convert.py. Several threads convert, one writes, in the order of the
 * archive, so that the store does not depend on how fast they are.
 */
#include "installer/asset_converter.hpp"

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <exception>
#include <mutex>
#include <set>
#include <thread>

#include "installer/class_tables.hpp"
#include "installer/resource_writer.hpp"

namespace installer {

namespace {

constexpr uint64_t kLargestArchive = 0xFFFFFFFF;    // the game keeps the places of the files in 32 bits
constexpr uint64_t kSector = 0x800;
constexpr uint64_t kSaveEvery = 64 << 20;

/** The entries of all folders in the order of tools/assets/convert.py: folder by folder, not one inside the other. */
template <typename Use>
void WalkFolders(const RpfArchive& archive, const std::string& path, const Use& use) {
    std::deque<std::pair<uint32_t, std::string>> folders = {{0, path + "/"}};
    while (!folders.empty() && !archive.Entries().empty()) {
        const auto [number, prefix] = folders.front();
        folders.pop_front();
        const RpfArchive::Entry& folder = archive.Entries()[number];
        for (uint32_t i = folder.m_offset; i < folder.m_offset + folder.m_storedSize; ++i) {
            const RpfArchive::Entry& entry = archive.Entries()[i];
            const std::string full = ToLower(prefix + entry.m_name);
            if (entry.m_isFolder) {
                folders.emplace_back(i, full + "/");
            }
            use(number, i, full);
        }
    }
}

struct Result {
    std::vector<FilePiece> m_pieces;
    std::vector<Digest>    m_digests;
    FileRecord             m_record;            // without the pieces
    std::string            m_problem;
};

Result ConvertFile(const ArchiveFile& file, const AssetStore& store, const StoreContent* pBase, std::mutex& lock, bool& isNew) {
    Result result;
    Buffer stored = file.m_stored->ReadAll();
    const size_t storedSize = stored.Size();
    const Digest source = GetDigest(stored.Data(), stored.Size());
    {
        const std::lock_guard<std::mutex> guard(lock);
        const FileRecord* const pOld = store.Find(file.m_path);
        isNew = pOld == nullptr || pOld->m_source != source;
    }
    if (pBase != nullptr) {
        const auto base = pBase->m_files.find(file.m_path);
        isNew = isNew && (base == pBase->m_files.end() || base->second.m_source != source);
    }
    if (!isNew) {
        return result;
    }
    result.m_record.m_source = source;
    if (EndsWith(file.m_path, ".xeck")) {
        const int root = FindRootClass(file.m_path.c_str());
        if (root < 0) {
            throw Error("this kind of file is not known");
        }
        ConvertedFile converted = ConvertResource(storedSize == file.m_size ? std::move(stored) : Unpack(stored, file.m_size), root);
        result.m_record.m_stored = result.m_record.m_size = converted.m_size;
        result.m_record.m_classes = std::move(converted.m_classes);
        result.m_pieces = std::move(converted.m_pieces);
    } else {
        // As it is; the game's code reads it in its own byte order.
        result.m_record.m_stored = storedSize;
        result.m_record.m_size = file.m_size;
        if (stored.Size() != 0) {
            result.m_pieces.push_back({0, std::move(stored)});
        }
    }
    for (const FilePiece& piece : result.m_pieces) {
        result.m_digests.push_back(GetDigest(piece.m_data.Data(), piece.m_data.Size()));
    }
    return result;
}

/** Runs the threads and hands their results out in order. */
class Pipeline {
public:
    Pipeline(AssetStore& store, const std::vector<ArchiveFile>& files, const ConvertOptions& options)
        : m_store(store), m_files(files), m_options(options), m_slots(files.size()) {}

    void Run() {
        const int count = std::max(m_options.m_threads, 1);
        std::vector<std::thread> threads;
        for (int i = 0; i < count; ++i) {
            threads.emplace_back([this] { Work(); });
        }
        std::exception_ptr problem;
        try {
            Write();
        } catch (...) {
            problem = std::current_exception();
        }
        {
            const std::lock_guard<std::mutex> guard(m_lock);
            m_isOver = true;
        }
        m_changed.notify_all();
        for (std::thread& thread : threads) {
            thread.join();
        }
        if (problem != nullptr) {
            std::rethrow_exception(problem);
        }
    }

private:
    struct Slot {
        bool   m_isDone = false;
        bool   m_isNew = false;
        Result m_result;
    };

    bool IsStopped() const { return m_options.m_pStop != nullptr && m_options.m_pStop->load(); }

    void Work() {
        const size_t ahead = static_cast<size_t>(std::max(m_options.m_threads, 1)) + 1;     // results that may wait
        for (;;) {
            size_t number;
            {
                std::unique_lock<std::mutex> guard(m_lock);
                m_changed.wait(guard, [&] { return m_isOver || m_next == m_files.size() || m_next < m_written + ahead; });
                if (m_isOver || m_next == m_files.size()) {
                    return;
                }
                number = m_next++;
            }
            Slot slot;
            try {
                slot.m_result = ConvertFile(m_files[number], m_store, m_options.m_pBase, m_lock, slot.m_isNew);
            } catch (const std::exception& e) {
                slot.m_result.m_problem = e.what();
            }
            slot.m_isDone = true;
            {
                const std::lock_guard<std::mutex> guard(m_lock);
                m_slots[number] = std::move(slot);
            }
            m_changed.notify_all();
        }
    }

    void Write() {
        for (size_t number = 0; number < m_files.size(); ++number) {
            Slot slot;
            {
                std::unique_lock<std::mutex> guard(m_lock);
                m_changed.wait(guard, [&] { return m_slots[number].m_isDone; });
                slot = std::move(m_slots[number]);
                m_written = number + 1;
            }
            m_changed.notify_all();
            const std::string& path = m_files[number].m_path;
            Result& result = slot.m_result;
            if (!result.m_problem.empty()) {
                if (m_options.m_failed == nullptr) {
                    m_store.Save();
                    throw Error(path + ": " + result.m_problem);
                }
                m_options.m_failed(path, result.m_problem);
            } else if (slot.m_isNew) {
                for (size_t i = 0; i < result.m_pieces.size(); ++i) {
                    const FilePiece& piece = result.m_pieces[i];
                    result.m_record.m_pieces.push_back({piece.m_offset, piece.m_data.Size(), m_store.Put(piece.m_data, result.m_digests[i])});
                }
                const std::lock_guard<std::mutex> guard(m_lock);
                m_store.Keep(path, std::move(result.m_record));
            }
            if (m_store.Unsaved() > kSaveEvery) {
                m_store.Save();
            }
            if (m_options.m_done != nullptr) {
                m_options.m_done(m_files[number].m_stored->Size(), path);
            }
            if (IsStopped()) {
                m_store.Save();
                throw Stopped();
            }
        }
        m_store.Save();
    }

    AssetStore& m_store;
    const std::vector<ArchiveFile>& m_files;
    const ConvertOptions& m_options;
    std::vector<Slot> m_slots;
    std::mutex m_lock;              // also guards the list of files in the store
    std::condition_variable m_changed;
    size_t m_next = 0, m_written = 0;
    bool m_isOver = false;
};

struct Built {
    FileRecord       m_record;
    std::set<int32_t> m_classes;
};

Built Build(AssetStore& store, const RpfArchive& archive, const std::string& path, const BuildParts& parts) {
    struct Entry {
        uint32_t m_words[4];
    };
    struct File {
        size_t     m_entry;
        FileRecord m_record;
    };
    Built built;
    std::vector<Entry> index;
    std::vector<File> files;
    std::vector<uint32_t> newNumber(archive.Entries().size());
    if (!archive.Entries().empty()) {
        index.push_back({{archive.Entries()[0].m_word, 0, 0, 0}});
    }
    WalkFolders(archive, path, [&](uint32_t folder, uint32_t number, const std::string& full) {
        const RpfArchive::Entry& entry = archive.Entries()[number];
        Entry& parent = index[newNumber[folder]];
        if (parent.m_words[2] == 0) {
            parent.m_words[1] = static_cast<uint32_t>(index.size());
        }
        uint32_t* const pCount = &parent.m_words[2];
        if (entry.m_isFolder) {
            ++*pCount;
            newNumber[number] = static_cast<uint32_t>(index.size());
            index.push_back({{entry.m_word, 0, 0, 0}});
            return;
        }
        FileRecord record;
        if (EndsWith(full, ".rpf")) {
            SourcePtr source = parts.m_openArchive != nullptr ? parts.m_openArchive(full) : nullptr;
            Built inner = Build(store, RpfArchive(source != nullptr ? source : archive.OpenArchive(entry), full), full, parts);
            record = std::move(inner.m_record);
            built.m_classes.insert(inner.m_classes.begin(), inner.m_classes.end());
        } else {
            const FileRecord* const pRecord = parts.m_find(full);
            if (pRecord == nullptr) {
                return;
            }
            record = *pRecord;
            built.m_classes.insert(record.m_classes.begin(), record.m_classes.end());
        }
        ++*pCount;
        index.push_back({{entry.m_word, 0, static_cast<uint32_t>(record.m_stored), static_cast<uint32_t>(record.m_size)}});
        files.push_back({index.size() - 1, std::move(record)});
    });
    const std::string& names = archive.Names();
    const uint64_t indexSize = index.size() * sizeof(Entry) + names.size();
    uint64_t end = (RpfArchive::kHeaderSize + indexSize + kSector - 1) / kSector * kSector;
    built.m_record.m_pieces.push_back({0, RpfArchive::kHeaderSize + indexSize, 0});
    for (const File& file : files) {
        index[file.m_entry].m_words[1] = static_cast<uint32_t>(end);
        for (const StoredPiece& piece : file.m_record.m_pieces) {
            built.m_record.m_pieces.push_back({end + piece.m_offset, piece.m_size, piece.m_place});
        }
        end = (end + file.m_record.m_stored + kSector - 1) / kSector * kSector;
        if (end > kLargestArchive) {
            throw Error(path + " would be larger than the game can read");
        }
    }
    Buffer head(static_cast<size_t>(RpfArchive::kHeaderSize + indexSize));
    std::memcpy(head.Data(), "RPF0", 4);
    WriteLittle32(head.Data() + 4, static_cast<uint32_t>(indexSize));
    WriteLittle32(head.Data() + 8, static_cast<uint32_t>(index.size()));
    uint8_t* pAt = head.Data() + RpfArchive::kHeaderSize;
    for (size_t i = 0; i < index.size(); ++i) {
        Entry& entry = index[i];
        if (entry.m_words[0] >> 24 == 0x80 || i == 0) {
            entry.m_words[3] = entry.m_words[2];
            if (entry.m_words[2] == 0) {
                entry.m_words[1] = static_cast<uint32_t>(index.size());
            }
        }
        for (const uint32_t word : entry.m_words) {
            WriteLittle32(pAt, word);
            pAt += 4;
        }
    }
    std::memcpy(pAt, names.data(), names.size());
    built.m_record.m_pieces[0].m_place = store.Put(head, GetDigest(head.Data(), head.Size()));
    built.m_record.m_stored = built.m_record.m_size = end;
    return built;
}

}  // namespace

Buffer ArchiveFile::Read() const {
    Buffer data = m_stored->ReadAll();
    return data.Size() == m_size ? std::move(data) : Unpack(data, m_size);
}

std::vector<ArchiveFile> ListArchive(const SourcePtr& source, const std::string& path) {
    std::vector<ArchiveFile> files;
    const auto archive = std::make_shared<const RpfArchive>(source, path);
    WalkFolders(*archive, path, [&](uint32_t, uint32_t number, const std::string& full) {
        const RpfArchive::Entry& entry = archive->Entries()[number];
        if (entry.m_isFolder) {
            return;
        }
        if (EndsWith(full, ".rpf")) {
            std::vector<ArchiveFile> inner = ListArchive(archive->OpenArchive(entry), full);
            std::move(inner.begin(), inner.end(), std::back_inserter(files));
        } else {
            files.push_back({full, archive->OpenStored(entry), entry.m_size});
        }
    });
    return files;
}

void ConvertFiles(AssetStore& store, const std::vector<ArchiveFile>& files, const ConvertOptions& options) {
    Pipeline(store, files, options).Run();
}

void BuildArchive(AssetStore& store, const SourcePtr& source, const std::string& name, const BuildParts& parts) {
    const Built built = Build(store, RpfArchive(source, name), name, parts);
    ClassDigests classes = parts.m_classes;
    for (const int32_t number : built.m_classes) {
        classes[kClasses[number].m_pName] = kClasses[number].m_hostDigest;
    }
    store.Save();           // the pieces must be there before the map
    store.WriteMap(name, built.m_record.m_size, built.m_record.m_pieces, classes);
}

}  // namespace installer
