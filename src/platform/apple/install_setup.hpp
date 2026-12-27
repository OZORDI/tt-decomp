/**
 * install_setup.hpp — what the installer (src/installer) needs of Apple's systems
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#include "installer/installation.hpp"

/** The folders of this app. m_root is empty if this start uses other files and nothing is to be installed. */
installer::InstallPlace installSetup_GetPlace();
/** The compiler for the shaders and the converter for the movies, with as many threads as this device can use. */
installer::InstallTools installSetup_GetTools();
/** What the player still has to do before the game can start. */
installer::InstallState installSetup_GetState(const installer::InstallPlace& place);
/** Bytes that are free for this app. */
uint64_t installSetup_GetFreeSpace(const installer::InstallPlace& place);
/** Makes the folders and leaves them out of the backups, because the disc has it all. */
void installSetup_PrepareFolders(const installer::InstallPlace& place);
