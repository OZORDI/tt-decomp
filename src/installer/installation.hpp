/**
 * installation.hpp — makes the folder with everything that the game reads, out of the files of the disc
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Nothing in the format of the console is written: each file goes from the disc image through
 * memory into its new form. The only files that stay as they are are the sound banks, which the game decodes while it plays.
 *
 *   converted/assets    the archives (asset_store.hpp)
 *   converted/movies    the movies
 *   converted/shaders   the shaders, compiled for this device
 *   converted/mods      what the files in the folder "Mods" change
 *   game                the sound banks
 *   installed.json      what was installed; installing.txt is there while it is not finished
 */
#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "installer/game_source.hpp"

namespace installer {

/** The folders. */
struct InstallPlace {
    std::string m_root;             // has installed.json
    std::string m_game;
    std::string m_archives;         // converted/assets
    std::string m_movies;           // converted/movies/vN
    std::string m_shaders;          // of this device
    std::string m_mods;             // where the player puts files; may be missing

    std::string ModsStore() const { return m_archives + "/../mods"; }
};

/** What the system has to do. */
struct InstallTools {
    /** Returns the reason if it does not work, else "". Called by several threads. */
    std::function<std::string(const std::string& name, const std::string& text, const std::string& folder)> m_compileShader;
    std::function<bool(const std::string& name, const std::string& folder)> m_hasShader;
    std::function<void(const SourcePtr& source, const std::string& path, const std::atomic<bool>* pStop)> m_convertMovie;
    int m_threads = 1;              // for the archives
    int m_shaderThreads = 1;
    int m_movieThreads = 1;
};

enum class InstallState {
    kNothing,
    kUnfinished,        // goes on where it was, with the disc
    kOutdated,          // another version of the program made it: the disc is needed again
    kNeedsShaders,      // everything but the shaders is there; no disc is needed
    kReady,
};
/** Fast: looks at the maps, not at every file. `hasShaders`: the shaders are there in another way. */
InstallState GetInstallState(const InstallPlace& place, bool hasShaders);

enum class InstallStep { kArchives, kSounds, kMovies, kShaders, kFinish, kMods };
struct InstallProgress {
    InstallStep m_step;
    double      m_done;             // of everything, 0 to 1
    size_t      m_count, m_total;   // in this step
};
struct InstallOptions {
    const std::atomic<bool>* m_pStop = nullptr;                     // then Stopped is thrown
    std::function<void(const InstallProgress&)> m_progress;         // called by several threads, one at a time
};

/** What an installation takes at the end, and at most while it is made. */
constexpr uint64_t kInstalledSize = 4'150'000'000;
/** What is there already, of an installation that is not finished. */
uint64_t GetInstalledSize(const InstallPlace& place);

/** Installs, or goes on. Throws Error with the reason; what is finished stays for the next time. */
void Install(const GameSource& source, const InstallPlace& place, const InstallTools& tools, const InstallOptions& options);
/** Compiles the shaders again out of the converted archive. */
void InstallShaders(const InstallPlace& place, const InstallTools& tools, const InstallOptions& options);

/** Runs `work` for each number below `count`. The first error stops the others and is thrown. */
void RunParallel(size_t count, int threads, const std::atomic<bool>* pStop, const std::function<void(size_t)>& work);

/** Compiles the shaders of some files (.fxc) that are not there yet. */
void CompileShaders(const std::vector<Buffer>& effects, const std::string& folder, const InstallTools& tools,
                    const std::atomic<bool>* pStop, const std::function<void(size_t count, size_t total)>& done);

}  // namespace installer
