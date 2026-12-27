/**
 * installation.cpp — makes the folder with everything that the game reads, out of the files of the disc
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/installation.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <mutex>
#include <set>
#include <thread>

#include "installer/asset_converter.hpp"
#include "installer/class_tables.hpp"
#include "installer/shader_translator.hpp"

namespace installer {

namespace fs = std::filesystem;

namespace {

/** The parts of the whole that the steps take, as measured on an M1 Pro: 7, 2, 23 and 110 seconds. */
constexpr double kEnds[] = {0.06, 0.08, 0.26, 0.99, 1.0};

std::string UnfinishedMark(const InstallPlace& place) {
    return place.m_root + "/installing.txt";
}

bool Exists(const std::string& path) {
    std::error_code error;
    return fs::exists(path, error);
}

/** The name that the game's file layer looks for. */
std::string GetMoviePath(const InstallPlace& place, const GameFile& movie) {
    return place.m_movies + "/" + ToLower(fs::path(movie.m_path).stem().string()) + ".mov";
}

class Reporter {
public:
    explicit Reporter(const InstallOptions& options) : m_options(options) {}

    void Begin(InstallStep step, size_t total) {
        const std::lock_guard<std::mutex> guard(m_lock);
        const int number = static_cast<int>(step);
        m_start = number > 0 ? kEnds[number - 1] : 0.0;
        m_length = kEnds[number] - m_start;
        m_progress = {step, m_start, 0, total};
        Tell();
    }
    /** `part` is what is done of the step, 0 to 1. */
    void Advance(size_t count, double part) {
        const std::lock_guard<std::mutex> guard(m_lock);
        m_progress.m_count = std::max(m_progress.m_count, count);
        m_progress.m_done = std::max(m_progress.m_done, m_start + m_length * std::min(part, 1.0));
        Tell();
    }

private:
    void Tell() {
        if (m_options.m_progress != nullptr) {
            m_options.m_progress(m_progress);
        }
    }

    const InstallOptions& m_options;
    std::mutex m_lock;
    double m_start = 0.0, m_length = 0.0;
    InstallProgress m_progress{};
};

void CheckStop(const InstallOptions& options) {
    if (options.m_pStop != nullptr && options.m_pStop->load()) {
        throw Stopped();
    }
}

void InstallArchives(const GameSource& source, const InstallPlace& place, const InstallTools& tools, const InstallOptions& options,
                     Reporter& reporter) {
    struct Archive {
        const char*              m_pName;
        SourcePtr                m_source;
        std::vector<ArchiveFile> m_files;
    };
    std::vector<Archive> archives;
    uint64_t bytes = 0;
    size_t files = 0;
    for (const char* const pName : kArchives) {
        const SourcePtr archive = source.Find(pName)->m_open();
        archives.push_back({pName, archive, ListArchive(archive, ToLower(pName))});
        for (const ArchiveFile& file : archives.back().m_files) {
            bytes += file.m_stored->Size();
        }
        files += archives.back().m_files.size();
    }
    reporter.Begin(InstallStep::kArchives, files);
    AssetStore store(place.m_archives);
    uint64_t doneBytes = 0;
    size_t doneFiles = 0;
    ConvertOptions convert;
    convert.m_threads = tools.m_threads;
    convert.m_pStop = options.m_pStop;
    convert.m_done = [&](uint64_t size, const std::string&) {
        doneBytes += size;
        reporter.Advance(++doneFiles, static_cast<double>(doneBytes) / static_cast<double>(bytes));
    };
    for (Archive& archive : archives) {
        ConvertFiles(store, archive.m_files, convert);
        BuildParts parts;
        parts.m_find = [&store](const std::string& path) { return store.Find(path); };
        BuildArchive(store, archive.m_source, archive.m_pName, parts);
        archive.m_files.clear();
    }
}

void InstallSounds(const GameSource& source, const InstallPlace& place, const InstallOptions& options, Reporter& reporter) {
    reporter.Begin(InstallStep::kSounds, 1);
    const SourcePtr banks = source.Find(kSoundBanks)->m_open();
    const std::string path = place.m_game + "/" + kSoundBanks, unfinished = path + ".new";
    std::error_code error;
    if (fs::file_size(path, error) != banks->Size() || error) {
        MakeFolders(fs::path(path).parent_path().string());
        std::FILE* const pFile = std::fopen(unfinished.c_str(), "wb");
        if (pFile == nullptr) {
            throw Error(unfinished + " cannot be written: " + std::strerror(errno));
        }
        try {
            Buffer part(8 << 20);
            for (uint64_t at = 0; at < banks->Size(); at += part.Size()) {
                CheckStop(options);
                const auto size = static_cast<size_t>(std::min<uint64_t>(part.Size(), banks->Size() - at));
                banks->Read(at, part.Data(), size);
                if (std::fwrite(part.Data(), 1, size, pFile) != size) {
                    throw Error(unfinished + " cannot be written: " + std::strerror(errno));
                }
                reporter.Advance(0, static_cast<double>(at) / static_cast<double>(banks->Size()));
            }
        } catch (...) {
            std::fclose(pFile);
            fs::remove(unfinished, error);
            throw;
        }
        if (std::fclose(pFile) != 0 || std::rename(unfinished.c_str(), path.c_str()) != 0) {
            throw Error(path + " cannot be written: " + std::strerror(errno));
        }
    }
    reporter.Advance(1, 1.0);
}

void InstallMovies(const GameSource& source, const InstallPlace& place, const InstallTools& tools, const InstallOptions& options,
                   Reporter& reporter) {
    const std::vector<const GameFile*> movies = FindMovies(source);
    reporter.Begin(InstallStep::kMovies, movies.size());
    MakeFolders(place.m_movies);
    uint64_t bytes = 1;
    for (const GameFile* const pMovie : movies) {
        bytes += pMovie->m_size;
    }
    std::atomic<uint64_t> doneBytes{0};
    std::atomic<size_t> count{0};
    RunParallel(movies.size(), tools.m_movieThreads, options.m_pStop, [&](size_t i) {
        const std::string path = GetMoviePath(place, *movies[i]);
        if (!Exists(path)) {
            try {
                tools.m_convertMovie(movies[i]->m_open(), path, options.m_pStop);
            } catch (const Stopped&) {
                throw;
            } catch (const Error& e) {
                throw Error(movies[i]->m_path + ": " + e.what());
            }
        }
        const uint64_t done = doneBytes += movies[i]->m_size;
        reporter.Advance(++count, static_cast<double>(done) / static_cast<double>(bytes));
    });
}

/** The effects in assets.rpf, from the disc or converted: they are the same. */
void InstallEffects(const SourcePtr& archive, const InstallPlace& place, const InstallTools& tools, const InstallOptions& options,
                    Reporter& reporter) {
    std::vector<Buffer> effects;
    for (const ArchiveFile& file : ListArchive(archive, "assets/assets.rpf")) {
        if (EndsWith(file.m_path, ".fxc")) {
            effects.push_back(file.Read());
        }
    }
    CompileShaders(effects, place.m_shaders, tools, options.m_pStop, [&reporter](size_t count, size_t total) {
        if (count == 0) {
            reporter.Begin(InstallStep::kShaders, total);
        } else {
            reporter.Advance(count, static_cast<double>(count) / static_cast<double>(total));
        }
    });
    ReplaceFile(place.m_shaders + "/complete", std::string());
}

/** Reads the index of each archive and looks at the other files. */
void Verify(const GameSource& source, const InstallPlace& place) {
    for (const char* const pName : kArchives) {
        const std::string map = place.m_archives + "/" + ToLower(pName) + ".map";
        const MappedArchive archive = OpenMappedArchive(place.m_archives, map);
        const size_t count = ListArchive(archive.m_source, ToLower(pName)).size();
        const size_t wanted = ListArchive(source.Find(pName)->m_open(), ToLower(pName)).size();
        if (!IsMapCurrent(map) || count != wanted) {
            throw Error(std::string(pName) + " is not complete");
        }
    }
    for (const GameFile* const pMovie : FindMovies(source)) {
        if (!Exists(GetMoviePath(place, *pMovie))) {
            throw Error(pMovie->m_path + " is missing");
        }
    }
}

std::string GetRecord() {
    char text[256];
    std::snprintf(text, sizeof(text), "{\n  \"game\": \"545407DF\",\n  \"converter\": %u,\n  \"layouts\": \"%016llx\"\n}\n", kConverterVersion,
                  static_cast<unsigned long long>(kTablesDigest));
    return text;
}

}  // namespace

void RunParallel(size_t count, int threads, const std::atomic<bool>* pStop, const std::function<void(size_t)>& work) {
    std::atomic<size_t> next{0};
    std::atomic<bool> isOver{false};
    std::mutex lock;
    std::exception_ptr problem;
    const auto run = [&] {
        try {
            for (size_t i; !isOver.load() && (i = next++) < count;) {
                if (pStop != nullptr && pStop->load()) {
                    throw Stopped();
                }
                work(i);
            }
        } catch (...) {
            const std::lock_guard<std::mutex> guard(lock);
            if (problem == nullptr) {
                problem = std::current_exception();
            }
            isOver = true;
        }
    };
    std::vector<std::thread> others;
    for (size_t i = 1; i < static_cast<size_t>(std::max(threads, 1)) && i < count; ++i) {
        others.emplace_back(run);
    }
    run();
    for (std::thread& thread : others) {
        thread.join();
    }
    if (problem != nullptr) {
        std::rethrow_exception(problem);
    }
}

void CompileShaders(const std::vector<Buffer>& effects, const std::string& folder, const InstallTools& tools,
                    const std::atomic<bool>* pStop, const std::function<void(size_t count, size_t total)>& done) {
    std::vector<ConsoleShader> shaders;
    std::set<std::string> names;
    size_t finished = 0;
    for (const Buffer& effect : effects) {
        for (ConsoleShader& shader : FindShaders(effect)) {
            if (names.insert(shader.m_name).second) {
                if (tools.m_hasShader(shader.m_name, folder)) {
                    ++finished;
                } else {
                    shaders.push_back(std::move(shader));
                }
            }
        }
    }
    done(0, names.size());
    if (finished != 0) {
        done(finished, names.size());
    }
    MakeFolders(folder);
    std::atomic<size_t> count{finished};
    RunParallel(shaders.size(), tools.m_shaderThreads, pStop, [&](size_t i) {
        const std::string reason = tools.m_compileShader(shaders[i].m_name, TranslateShader(shaders[i]), folder);
        if (!reason.empty()) {
            throw Error("the shader " + shaders[i].m_name + ": " + reason);
        }
        done(++count, names.size());
    });
}

InstallState GetInstallState(const InstallPlace& place, bool hasShaders) {
    bool isThere = true, isCurrent = true;
    for (const char* const pName : kArchives) {
        const std::string map = place.m_archives + "/" + ToLower(pName) + ".map";
        const bool exists = Exists(map);
        isThere = isThere && exists;
        isCurrent = isCurrent && (!exists || IsMapCurrent(map));
    }
    const bool hasSounds = Exists(place.m_game + "/" + kSoundBanks);
    if (Exists(UnfinishedMark(place))) {
        return InstallState::kUnfinished;
    }
    if (!isCurrent) {
        return InstallState::kOutdated;
    }
    if (!isThere || !hasSounds) {
        return InstallState::kNothing;
    }
    return hasShaders || Exists(place.m_shaders + "/complete") ? InstallState::kReady : InstallState::kNeedsShaders;
}

uint64_t GetInstalledSize(const InstallPlace& place) {
    uint64_t size = 0;
    for (const std::string& folder : {place.m_archives, place.m_movies, place.m_shaders, place.m_game}) {
        std::error_code error;
        for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
            std::error_code ignored;
            if (it->is_regular_file(ignored)) {
                size += it->file_size(ignored);
            }
        }
    }
    return size;
}

void Install(const GameSource& source, const InstallPlace& place, const InstallTools& tools, const InstallOptions& options) {
    ReplaceFile(UnfinishedMark(place), "The game is not completely installed. It goes on at the next start.\n");
    std::error_code error;
    fs::remove(place.m_root + "/installed.json", error);
    Reporter reporter(options);
    InstallArchives(source, place, tools, options, reporter);
    InstallSounds(source, place, options, reporter);
    InstallMovies(source, place, tools, options, reporter);
    InstallEffects(source.Find(kArchives[0])->m_open(), place, tools, options, reporter);
    reporter.Begin(InstallStep::kFinish, 1);
    Verify(source, place);
    ReplaceFile(place.m_root + "/installed.json", GetRecord());
    fs::remove(UnfinishedMark(place), error);
    reporter.Advance(1, 1.0);
}

void InstallShaders(const InstallPlace& place, const InstallTools& tools, const InstallOptions& options) {
    Reporter reporter(options);
    const MappedArchive archive = OpenMappedArchive(place.m_archives, place.m_archives + "/" + kArchives[0] + ".map");
    InstallEffects(archive.m_source, place, tools, options, reporter);
}

}  // namespace installer
