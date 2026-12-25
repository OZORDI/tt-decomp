/**
 * archives.hpp — the game's archives
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/at_array.hpp"

namespace rage {
struct fiPackfile;
}
using rage::fiPackfile;

/** An archive that has been mounted (0x28 bytes). */
struct Archive {
    fiPackfile* m_packfile;     // +0x00
    char m_name[0x20];          // +0x04
    bool m_isCopy;              // +0x24  opened on the hard disk
    char m_reservedAfterIsCopy[3];  // +0x25  never set, but copied along when the array grows
};

extern atArray<Archive> g_archives;     // @ 0x82619BA8
/** Folder that the archives are mounted on, when the program runs from a disc. */
extern const char* g_archiveRoot;       // @ 0x826064EC

/** Makes the folders on the hard disk that copies of archives go to. @ 0x82221ED0 */
void CreateArchiveFolders();
/** Mounts all archives. The first one, "assets.rpf", is given by its file name. @ 0x82222060 */
void MountArchives(const char* mainArchive);
