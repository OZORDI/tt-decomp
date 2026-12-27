/**
 * mods.cpp — lays the files in the folder "Mods" over the game
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/mods.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

#include "installer/asset_converter.hpp"
#include "installer/class_tables.hpp"

namespace installer {

namespace fs = std::filesystem;

namespace {

constexpr char kReadme[] =
    "Put changed files of the game in here. They must have the format of the Xbox 360 disc; the game converts them at its next\n"
    "start. Take them out again and the original is back.\n"
    "\n"
    "A whole archive            table.rpf, characters.rpf, char_austria.rpf, X360Banks.rpf, ...\n"
    "A single file              paddle_uk.xeck, or any other name that is in the archives only once\n"
    "A file of an archive       in folders with the names of the disc:\n"
    "                           assets/resource/props/props.rpf/paddle_uk.rpf/paddle_uk.xeck\n"
    "A movie                    attract_movie.bik, or attract_movie.mov with HEVC\n"
    "\n"
    "A converted file must not be larger than the largest one of its kind in the game.\n"
    "If a file cannot be used, problems.txt in this folder says why.\n";

struct ModFile {
    std::string m_name;         // in the folder
    std::string m_key;          // the same in small letters
    uint64_t    m_size;
    int64_t     m_time;
};

int64_t ToNumber(fs::file_time_type time) {
    return static_cast<int64_t>(time.time_since_epoch().count());
}

bool IsOurs(const std::string& name) {
    const std::string last = ToLower(fs::path(name).filename().string());
    return last.empty() || last[0] == '.' || last == "readme.txt" || last == "problems.txt";
}

std::vector<ModFile> ListMods(const InstallPlace& place) {
    std::vector<ModFile> files;
    std::error_code error;
    for (fs::recursive_directory_iterator it(place.m_mods, fs::directory_options::follow_directory_symlink, error), end; !error && it != end;
         it.increment(error)) {
        std::error_code ignored;
        const std::string name = it->path().lexically_relative(place.m_mods).generic_string();
        if (it.depth() > 12 || !it->is_regular_file(ignored) || IsOurs(name)) {
            continue;
        }
        files.push_back({name, ToLower(name), it->file_size(ignored), ToNumber(it->last_write_time(ignored))});
    }
    std::sort(files.begin(), files.end(), [](const ModFile& a, const ModFile& b) { return a.m_name < b.m_name; });
    return files;
}

/** Changes when a file changes, and when the game was installed again. */
std::string DescribeState(const InstallPlace& place, const std::vector<ModFile>& files) {
    std::string text = std::to_string(kConverterVersion) + " " + std::to_string(kTablesDigest) + "\n";
    std::error_code error;
    text += std::to_string(ToNumber(fs::last_write_time(place.m_archives + "/" + kArchives[0] + ".map", error))) + "\n";
    for (const ModFile& file : files) {
        text += std::to_string(file.m_size) + " " + std::to_string(file.m_time) + " " + file.m_name + "\n";
    }
    return text;
}

/** A file or an archive in one of the converted archives. */
struct BaseFile {
    int      m_archive;         // in kArchives
    uint64_t m_offset;          // from the start of the archive on the disc
    uint32_t m_stored, m_size;
    bool     m_isArchive;
};

/** A file of the mods, and how long the path of the archive or file is that the player has put there. */
struct Change {
    ArchiveFile m_file;
    size_t      m_targetLength;
};

class Overlay {
public:
    Overlay(const InstallPlace& place, const InstallTools& tools, const InstallOptions& options)
        : m_place(place), m_tools(tools), m_options(options), m_content(ReadStoreLog(place.m_archives)) {}

    ModsReport Run(const std::vector<ModFile>& files) {
        for (int i = 0; i < static_cast<int>(std::size(kArchives)); ++i) {
            const std::string name = ToLower(kArchives[i]);
            m_base.push_back(OpenMappedArchive(m_place.m_archives, m_place.m_archives + "/" + name + ".map"));
            m_files[name] = {i, 0, 0, 0, true};
            AddBase(i, RpfArchive(m_base.back().m_source, name), name, 0);
        }
        for (const ModFile& file : files) {
            try {
                Use(file);
            } catch (const Stopped&) {
                throw;
            } catch (const Error& e) {
                Refuse(file.m_name, e.what());
            }
        }
        AssetStore store(m_place.ModsStore(), &m_content);
        Convert(store);
        for (const int number : m_changed) {
            BuildParts parts;
            parts.m_find = [this, &store](const std::string& path) { return Find(store, path); };
            parts.m_openArchive = [this](const std::string& path) {
                const auto found = m_archives.find(path);
                return found != m_archives.end() ? found->second : nullptr;
            };
            parts.m_classes = m_base[static_cast<size_t>(number)].m_classes;
            const std::string name = kArchives[number];
            const SourcePtr whole = parts.m_openArchive(ToLower(name));
            BuildArchive(store, whole != nullptr ? whole : m_base[static_cast<size_t>(number)].m_source, name, parts);
        }
        std::string links;
        for (const auto& [path, name] : m_links) {
            links += path + "\t" + name + "\n";
        }
        ReplaceFile(m_place.ModsStore() + "/links.txt", links);
        return m_report;
    }

private:
    void Refuse(const std::string& name, const std::string& reason) { m_report.m_problems.push_back(name + ": " + reason); }

    void AddBase(int number, const RpfArchive& archive, const std::string& path, uint64_t start) {
        const auto add = [&](const auto& self, uint32_t folder, const std::string& prefix) -> void {
            const RpfArchive::Entry& parent = archive.Entries()[folder];
            for (uint32_t i = parent.m_offset; i < parent.m_offset + parent.m_storedSize; ++i) {
                const RpfArchive::Entry& entry = archive.Entries()[i];
                const std::string full = ToLower(prefix + entry.m_name);
                if (entry.m_isFolder) {
                    self(self, i, full + "/");
                    continue;
                }
                const bool isArchive = EndsWith(full, ".rpf");
                m_files[full] = {number, start + entry.m_offset, entry.m_storedSize, entry.m_size, isArchive};
                if (isArchive) {
                    AddBase(number, RpfArchive(archive.OpenArchive(entry), full), full, start + entry.m_offset);
                } else if (const int root = EndsWith(full, ".xeck") ? FindRootClass(full.c_str()) : -1; root >= 0) {
                    m_largest[root] = std::max(m_largest[root], entry.m_size);
                }
            }
        };
        if (!archive.Entries().empty()) {
            add(add, 0, path + "/");
        }
    }

    /** The file of the game that a file in the folder stands for. */
    std::string FindTarget(const std::string& key) const {
        if (m_files.count(key) != 0) {
            return key;
        }
        std::string found;
        for (const auto& [path, file] : m_files) {
            if (path.size() > key.size() && path[path.size() - key.size() - 1] == '/' && EndsWith(path, key.c_str())) {
                if (!found.empty()) {
                    throw Error("several files of the game are called like this, for example " + found + " and " + path
                                + "; put it into folders with these names");
                }
                found = path;
            }
        }
        if (found.empty()) {
            throw Error("the game has no file with this name");
        }
        return found;
    }

    void Use(const ModFile& file) {
        const std::string last = fs::path(file.m_key).filename().string(), path = m_place.m_mods + "/" + file.m_name;
        if (EndsWith(last, ".bik") || EndsWith(last, ".mov")) {
            UseMovie(file, last, path);
            return;
        }
        if (last == ToLower(fs::path(kSoundBanks).filename().string())) {
            RpfArchive(OpenFile(path), file.m_name);
            m_links[ToLower(kSoundBanks)] = file.m_name;
            ++m_report.m_used;
            return;
        }
        const std::string target = FindTarget(file.m_key);
        const SourcePtr source = OpenFile(path);
        if (m_files.at(target).m_isArchive) {
            const std::vector<ArchiveFile> inner = ListArchive(source, target);
            m_archives[target] = source;
            for (const ArchiveFile& inside : inner) {
                m_convert.push_back({inside, target.size()});
            }
        } else {
            if (source->Size() > 0xFFFFFFFFu) {
                throw Error("it is too large");
            }
            m_convert.push_back({{target, source, static_cast<uint32_t>(source->Size())}, target.size()});
        }
        m_names[target] = file.m_name;
        m_changed.insert(m_files.at(target).m_archive);
        ++m_report.m_used;
    }

    void UseMovie(const ModFile& file, const std::string& last, const std::string& path) {
        const std::string stem = last.substr(0, last.size() - 4);
        if (!fs::exists(m_place.m_movies + "/" + stem + ".mov")) {
            throw Error("the game has no movie with this name");
        }
        const std::string game = "movies/" + stem + ".bik";
        if (EndsWith(last, ".mov")) {
            m_links[game] = file.m_name;
        } else {
            MakeFolders(m_place.ModsStore() + "/movies");
            m_tools.m_convertMovie(OpenFile(path), m_place.ModsStore() + "/movies/" + stem + ".mov", m_options.m_pStop);
        }
        ++m_report.m_used;
    }

    /** The name in the folder of the mods from which a file of the game comes. */
    std::string GetModName(const std::string& path) const {
        for (std::string part = path; !part.empty(); part.resize(part.rfind('/') == std::string::npos ? 0 : part.rfind('/'))) {
            const auto found = m_names.find(part);
            if (found != m_names.end()) {
                return part == path ? found->second : found->second + " (" + path.substr(part.size() + 1) + ")";
            }
        }
        return path;
    }

    void Convert(AssetStore& store) {
        // Of two with the same path, the one that was put there more exactly: a single file before a whole archive.
        std::stable_sort(m_convert.begin(), m_convert.end(), [](const Change& a, const Change& b) {
            return a.m_file.m_path != b.m_file.m_path ? a.m_file.m_path < b.m_file.m_path : a.m_targetLength > b.m_targetLength;
        });
        std::vector<ArchiveFile> files;
        for (const Change& change : m_convert) {
            if (files.empty() || files.back().m_path != change.m_file.m_path) {
                files.push_back(change.m_file);
            }
        }
        size_t count = 0;
        ConvertOptions convert;
        convert.m_threads = m_tools.m_threads;
        convert.m_pStop = m_options.m_pStop;
        convert.m_pBase = &m_content;
        convert.m_failed = [this](const std::string& path, const std::string& reason) {
            Refuse(GetModName(path), reason);
            m_refused.insert(path);
        };
        convert.m_done = [&](uint64_t, const std::string&) {
            if (m_options.m_progress != nullptr) {
                ++count;
                m_options.m_progress({InstallStep::kMods, static_cast<double>(count) / static_cast<double>(files.size() + 1), count, files.size()});
            }
        };
        ConvertFiles(store, files, convert);
        std::vector<Buffer> effects;
        for (const ArchiveFile& file : files) {
            const FileRecord* const pRecord = store.Find(file.m_path);
            if (pRecord == nullptr || m_refused.count(file.m_path) != 0) {
                continue;
            }
            if (EndsWith(file.m_path, ".fxc")) {
                effects.push_back(file.Read());
            }
            // The game reads a file into memory that was made for the largest one of its kind.
            const int root = EndsWith(file.m_path, ".xeck") ? FindRootClass(file.m_path.c_str()) : -1;
            if (root >= 0 && kClasses[root].m_sizeRule != kAnySize && pRecord->m_size > m_largest[root]) {
                Refuse(GetModName(file.m_path), "it has " + std::to_string(pRecord->m_size) + " bytes when it is converted, and the game has room for "
                                                    + std::to_string(m_largest[root]));
                m_refused.insert(file.m_path);
            }
        }
        if (!effects.empty()) {
            CompileShaders(effects, m_place.m_shaders, m_tools, m_options.m_pStop, [this](size_t done, size_t total) {
                if (m_options.m_progress != nullptr) {
                    m_options.m_progress({InstallStep::kMods, static_cast<double>(done) / static_cast<double>(total + 1), done, total});
                }
            });
        }
    }

    /** The converted file for an archive that is put together: from the mods, or the one of the game. */
    const FileRecord* Find(const AssetStore& store, const std::string& path) {
        if (m_refused.count(path) == 0) {
            if (const FileRecord* const pRecord = store.Find(path)) {
                return pRecord;
            }
        }
        const auto found = m_files.find(path);
        if (found == m_files.end()) {
            return nullptr;             // a new file in an archive that could not be converted
        }
        const BaseFile& file = found->second;
        FileRecord& record = m_slices[path];
        record = {};
        record.m_stored = file.m_stored;
        record.m_size = file.m_size;
        const std::vector<StoredPiece>& pieces = m_base[static_cast<size_t>(file.m_archive)].m_pieces;
        auto piece = std::lower_bound(pieces.begin(), pieces.end(), file.m_offset,
                                      [](const StoredPiece& p, uint64_t offset) { return p.m_offset < offset; });
        for (; piece != pieces.end() && piece->m_offset < file.m_offset + file.m_stored; ++piece) {
            record.m_pieces.push_back({piece->m_offset - file.m_offset, piece->m_size, piece->m_place});
        }
        return &record;
    }

    const InstallPlace& m_place;
    const InstallTools& m_tools;
    const InstallOptions& m_options;
    const StoreContent m_content;                           // of the game
    std::vector<MappedArchive> m_base;
    std::map<std::string, BaseFile> m_files;                // of the game
    std::map<int, uint32_t> m_largest;                      // by the class of the first object
    std::map<std::string, SourcePtr> m_archives;            // whole archives of the mods, by their path in the game
    std::vector<Change> m_convert;
    std::set<std::string> m_refused;
    std::map<std::string, std::string> m_names, m_links;
    std::map<std::string, FileRecord> m_slices;
    std::set<int> m_changed;
    ModsReport m_report;
};

}  // namespace

void MakeModsFolder(const InstallPlace& place) {
    if (!fs::exists(place.m_mods + "/README.txt")) {
        ReplaceFile(place.m_mods + "/README.txt", kReadme);
    }
}

bool NeedModsUpdate(const InstallPlace& place) {
    const std::vector<ModFile> files = ListMods(place);
    const std::string path = place.ModsStore() + "/state.txt";
    if (!fs::exists(path)) {
        return !files.empty() || fs::exists(place.ModsStore());
    }
    const Buffer old = OpenFile(path)->ReadAll();
    return std::string(reinterpret_cast<const char*>(old.Data()), old.Size()) != DescribeState(place, files);
}

ModsReport UpdateMods(const InstallPlace& place, const InstallTools& tools, const InstallOptions& options) {
    std::error_code error;
    fs::remove(place.ModsStore() + "/state.txt", error);
    fs::remove_all(place.ModsStore(), error);
    fs::remove(place.m_mods + "/problems.txt", error);
    const std::vector<ModFile> files = ListMods(place);
    if (files.empty()) {
        return {};
    }
    const std::string state = DescribeState(place, files);
    MakeFolders(place.ModsStore());
    const ModsReport report = Overlay(place, tools, options).Run(files);
    if (!report.m_problems.empty()) {
        std::string text;
        for (const std::string& problem : report.m_problems) {
            text += problem + "\n";
        }
        ReplaceFile(place.m_mods + "/problems.txt", text);
    }
    ReplaceFile(place.ModsStore() + "/state.txt", state);
    return report;
}

}  // namespace installer
