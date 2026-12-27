/**
 * game_source.cpp — the files of the game, in a disc image or in a folder
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "installer/game_source.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>

#include "installer/disc_image.hpp"
#include "installer/rpf_archive.hpp"
#include "installer/sha256.hpp"

namespace installer {

namespace fs = std::filesystem;

const char* const kArchives[10] = {
    "assets/assets.rpf",
    "assets/resource/ambients/ambients.rpf",
    "assets/resource/characters/characters.rpf",
    "assets/resource/charlowres/charlowres.rpf",
    "assets/resource/crowd/crowd.rpf",
    "assets/resource/flash/flash.rpf",
    "assets/resource/level/level.rpf",
    "assets/resource/portraits/portraits.rpf",
    "assets/resource/props/props.rpf",
    "assets/resource/table/table.rpf",
};
const char kSoundBanks[] = "assets/audio/X360Banks/X360Banks.rpf";

namespace {

constexpr char kProgram[] = "default.xex";
constexpr char kProgramDigest[] = "04a98280c688ae4208ae20e2983dbe2aa094b943d935509035efe1931a7679b8";
constexpr uint32_t kTitle = 0x545407DF;
constexpr int kDeepest = 8;

/** The folder with the program: this one, or one up to two folders further down. */
fs::path FindGameFolder(const fs::path& folder, int depth) {
    std::error_code error;
    std::vector<fs::path> inner;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (ToLower(it->path().filename().string()) == kProgram) {
            return folder;
        }
        std::error_code ignored;
        if (it->is_directory(ignored)) {
            inner.push_back(it->path());
        }
    }
    std::sort(inner.begin(), inner.end());
    for (size_t i = 0; depth > 0 && i < inner.size(); ++i) {
        const fs::path found = FindGameFolder(inner[i], depth - 1);
        if (!found.empty()) {
            return found;
        }
    }
    return {};
}

void ListFolder(const fs::path& folder, const std::string& prefix, int depth, std::vector<GameFile>& files) {
    std::error_code error;
    for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::string path = it->path().string(), name = prefix + it->path().filename().string();
        std::error_code ignored;
        if (it->is_directory(ignored)) {
            if (depth > 0) {
                ListFolder(it->path(), name + "/", depth - 1, files);
            }
        } else if (it->is_regular_file(ignored)) {
            files.push_back({name, it->file_size(ignored), [path] { return OpenFile(path); }});
        }
    }
}

/** The number of the title in a program of the console (XEX2), 0 if there is none. */
uint32_t FindTitle(const Buffer& program) {
    constexpr uint32_t kExecutionInfo = 0x40006;
    if (program.Size() < 0x18 || std::memcmp(program.Data(), "XEX2", 4) != 0) {
        return 0;
    }
    const uint32_t count = ReadBig32(program.Data() + 0x14);
    for (uint32_t i = 0; i < count && 0x18 + 8 * size_t{i} + 8 <= program.Size(); ++i) {
        const uint8_t* const p = program.Data() + 0x18 + 8 * size_t{i};
        const uint64_t place = ReadBig32(p + 4);
        if (ReadBig32(p) == kExecutionInfo && place + 16 <= program.Size()) {
            return ReadBig32(program.Data() + place + 12);
        }
    }
    return 0;
}

}  // namespace

GameSource GameSource::Open(const std::string& path) {
    GameSource source;
    std::error_code error;
    if (fs::is_directory(path, error)) {
        const fs::path folder = FindGameFolder(path, 2);
        if (!folder.empty()) {
            source.m_path = folder.string();
            ListFolder(folder, "", kDeepest, source.m_files);
        }
        return source;
    }
    const SourcePtr image = OpenFile(path);
    if (!IsDiscImage(*image)) {
        return source;
    }
    source.m_path = path;
    for (const DiscFile& file : ListDiscImage(*image)) {
        source.m_files.push_back({file.m_path, file.m_size, [image, file] { return MakePart(image, file.m_offset, file.m_size); }});
    }
    return source;
}

const GameFile* GameSource::Find(const std::string& path) const {
    const std::string wanted = ToLower(path);
    for (const GameFile& file : m_files) {
        if (file.m_path.size() == wanted.size() && ToLower(file.m_path) == wanted) {
            return &file;
        }
    }
    return nullptr;
}

std::vector<const GameFile*> FindMovies(const GameSource& source) {
    std::vector<const GameFile*> movies;
    for (const GameFile& file : source.Files()) {
        const std::string path = ToLower(file.m_path);
        if (path.compare(0, 7, "movies/") == 0 && EndsWith(path, ".bik")) {
            movies.push_back(&file);
        }
    }
    std::sort(movies.begin(), movies.end(), [](const GameFile* a, const GameFile* b) { return a->m_path < b->m_path; });
    return movies;
}

GameCheck CheckGame(const GameSource& source) {
    const GameFile* const pProgram = source.Find(kProgram);
    if (pProgram == nullptr) {
        return {CheckResult::kNoGame, "there is no default.xex"};
    }
    try {
        const Buffer program = pProgram->m_open()->ReadAll();
        if (ToHex(GetDigest(program.Data(), program.Size())) != kProgramDigest) {
            const uint32_t title = FindTitle(program);
            char text[64];
            std::snprintf(text, sizeof(text), "default.xex is of the title %08X", title);
            return {title == kTitle ? CheckResult::kOtherVersion : CheckResult::kOtherGame, text};
        }
        const auto isArchive = [&source](const char* path) {
            const GameFile* const pFile = source.Find(path);
            if (pFile != nullptr) {
                RpfArchive(pFile->m_open(), path);          // throws if it is damaged
            }
            return pFile != nullptr;
        };
        for (const char* const pArchive : kArchives) {
            if (!isArchive(pArchive)) {
                return {CheckResult::kIncomplete, std::string(pArchive) + " is missing"};
            }
        }
        if (!isArchive(kSoundBanks)) {
            return {CheckResult::kIncomplete, std::string(kSoundBanks) + " is missing"};
        }
        const std::vector<const GameFile*> movies = FindMovies(source);
        if (movies.size() < static_cast<size_t>(kMovieCount)) {
            return {CheckResult::kIncomplete, "only " + std::to_string(movies.size()) + " movies are there"};
        }
        for (const GameFile& file : source.Files()) {
            file.m_open();          // a file behind the end of a disc image that was cut off
        }
    } catch (const Error& e) {
        return {CheckResult::kIncomplete, e.what()};
    }
    return {CheckResult::kRight, ""};
}

}  // namespace installer
