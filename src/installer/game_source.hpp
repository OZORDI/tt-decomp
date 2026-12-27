/**
 * game_source.hpp — the files of the game, in a disc image or in a folder
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "installer/byte_source.hpp"

namespace installer {

struct GameFile {
    std::string                m_path;      // as on the disc, with '/': "assets/assets.rpf"
    uint64_t                   m_size;
    std::function<SourcePtr()> m_open;
};

class GameSource {
public:
    /** Opens a disc image, or a folder that has default.xex in it or in a folder below it. Throws if it is neither. */
    static GameSource Open(const std::string& path);

    /** Null if there is no such file. Capital and small letters are the same. */
    const GameFile* Find(const std::string& path) const;
    const std::vector<GameFile>& Files() const { return m_files; }
    /** The disc image, or the folder with default.xex. */
    const std::string& Path() const { return m_path; }

private:
    std::vector<GameFile> m_files;
    std::string m_path;
};

enum class CheckResult {
    kRight,
    kNoGame,            // no disc image and no folder of a game
    kOtherGame,
    kOtherVersion,      // the game, but not the program that this one was made from
    kIncomplete,        // files are missing or too short
};
struct GameCheck {
    CheckResult m_result;
    std::string m_detail;       // for the log
};
/** Compares the program on the disc with the one that this game was made from, and looks whether all files are there. */
GameCheck CheckGame(const GameSource& source);

/** The archives that are converted, as they are called on the disc. */
extern const char* const kArchives[10];
/** The sound banks, which stay as they are. */
extern const char kSoundBanks[];
constexpr int kMovieCount = 69;
/** The movies of the disc. */
std::vector<const GameFile*> FindMovies(const GameSource& source);

}  // namespace installer
