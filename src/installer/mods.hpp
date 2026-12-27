/**
 * mods.hpp — lays the files in the folder "Mods" over the game
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A player puts files there in the format of the disc: a whole archive, or single files. What
 * differs from the game is converted into a store of its own, so that nothing of the game is changed and taking a file out
 * brings the original back. See docs/apple/INSTALLER.md for the names.
 *
 *   converted/mods/state.txt    which files were there; without it the folder is not finished and is not used
 *   converted/mods/links.txt    files that are read where they are: "PATH OF THE GAME <tab> PATH IN MODS"
 *   converted/mods/movies       movies that were converted
 *   the rest                    as converted/assets, but only the archives that have changes
 */
#pragma once

#include <string>
#include <vector>

#include "installer/installation.hpp"

namespace installer {

/** Fast: compares names, sizes and times. */
bool NeedModsUpdate(const InstallPlace& place);

struct ModsReport {
    size_t                   m_used = 0;        // files
    std::vector<std::string> m_problems;        // a line for each file that is not used
};
/** Makes the store of the mods again. Errors of single files are in the report; the game then has its own ones. */
ModsReport UpdateMods(const InstallPlace& place, const InstallTools& tools, const InstallOptions& options);

/** Makes the folder with a text that explains it, if it is not there. */
void MakeModsFolder(const InstallPlace& place);

}  // namespace installer
