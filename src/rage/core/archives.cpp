/**
 * archives.cpp — the game's archives
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/archives.hpp"

#include <cstdio>
#include <cstring>

#include "rage/disk_cache.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiPackfile.hpp"
#include "rage/sys_param.hpp"

extern "C" void rage_DebugLog(const char* format, ...);                     // @ 0x8240E6D0
extern "C" int _stricmp(const char* a, const char* b);                      // @ 0x82433A40

atArray<Archive> g_archives;        // @ 0x82619BA8
const char* g_archiveRoot;          // @ 0x826064EC

namespace {

const char kSourceFolder[] = "game:\\assets";
const char kCopyFolder[] = "cache:\\assets";    // @ 0x8204DAA4

/** The folder is "" for the root. */
const struct {
    const char* m_folder;
    const char* m_archive;
} kArchives[] = {                               // @ 0x825D1D40, ended by nulls
    { "",                       "assets.rpf" },
    { "resource\\ambients",     "ambients.rpf" },
    { "resource\\characters",   "characters.rpf" },
    { "resource\\charlowres",   "charlowres.rpf" },
    { "resource\\crowd",        "crowd.rpf" },
    { "resource\\flash",        "flash.rpf" },
    { "resource\\level",        "level.rpf" },
    { "resource\\portraits",    "portraits.rpf" },
    { "resource\\props",        "props.rpf" },
    { "resource\\table",        "table.rpf" },
    { "audio\\X360Banks",       "X360Banks.rpf" },
};

typedef char Path[0x100];

/** Puts names together with backslashes; `folder` may be "". */
void MakePath(Path& out, const char* root, const char* folder, const char* name) {
    if (folder[0] != '\0') {
        snprintf(out, sizeof(out), "%s\\%s\\%s", root, folder, name);
    } else {
        snprintf(out, sizeof(out), "%s\\%s", root, name);
    }
}

void MakeMountPath(Path& out, const char* folder) {
    if (folder[0] != '\0') {
        snprintf(out, sizeof(out), "%s\\%s\\", g_archiveRoot, folder);
    } else {
        snprintf(out, sizeof(out), "%s\\", g_archiveRoot);
    }
}

/** Adds an archive to the list. The original's loop has this twice. @ 0x82222638 is the append. */
Archive& AddArchive(const char* name) {
    Archive& archive = g_archives.Append(1);
    archive.m_packfile = new fiPackfile;
    strcpy(archive.m_name, name);
    archive.m_isCopy = false;
    return archive;
}

void LoadAndMount(Archive& archive, const char* path, const Path& mountPath) {
    if (!archive.m_packfile->Load(path)) {
        rage_DebugLog("Cannot load archive '%s'", path);
    }
    if (!archive.m_packfile->Mount(mountPath)) {
        rage_DebugLog("Cannot mount archive '%s' at '%s'", path, mountPath);
    }
}

} // namespace

/** CreateArchiveFolders @ 0x82221ED0 | size: 0x18C */
void CreateArchiveFolders() {
    fiDevice* const device = fiDevice::GetDevice(kCopyFolder, true);
    device->MakeDirectory(kCopyFolder);

    for (const auto& entry : kArchives) {
        if (entry.m_folder[0] == '\0') {
            continue;
        }
        // One folder after the other, because each must exist before the next.
        Path path, partial;
        snprintf(path, sizeof(path), "%s\\%s", kCopyFolder, entry.m_folder);
        snprintf(partial, sizeof(partial), "%s\\", kCopyFolder);
        for (size_t i = strlen(partial);; ++i) {
            for (; path[i] != '\\' && path[i] != '\0'; ++i) {
                partial[i] = path[i];
            }
            partial[i] = '\0';
            device->MakeDirectory(partial);
            partial[i] = '\\';
            if (path[i] == '\0') {
                break;
            }
        }
    }
}

/**
 * MountArchives @ 0x82222060 | size: 0x5D8
 *
 * An archive with a file "contents.txt" has more archives next to it, whose
 * names are in that file. Those are the ones that may have copies.
 */
void MountArchives(const char* mainArchive) {
    if (!IsStartedFromDisc()) {
        return;
    }
    if (g_diskCache != nullptr) {
        strncpy(g_diskCache->m_folder, kCopyFolder, sizeof(g_diskCache->m_folder) - 1);
        g_diskCache->m_folder[sizeof(g_diskCache->m_folder) - 1] = '\0';
    }

    for (const auto& entry : kArchives) {
        Path source, copy, mountPath;
        if (entry.m_folder[0] == '\0' && _stricmp(entry.m_archive, "assets.rpf") == 0) {
            snprintf(source, sizeof(source), "%s", mainArchive);
            copy[0] = '\0';     // not set in the original
        } else {
            MakePath(source, kSourceFolder, entry.m_folder, entry.m_archive);
            MakePath(copy, kCopyFolder, entry.m_folder, entry.m_archive);
        }
        rage_DebugLog("mounting rpf: %s\n  cache path: %s", source, copy);

        Archive& archive = AddArchive(entry.m_archive);
        MakeMountPath(mountPath, entry.m_folder);
        LoadAndMount(archive, source, mountPath);

        Path contentsPath;
        snprintf(contentsPath, sizeof(contentsPath), "%s\\contents.txt", mountPath);
        fiStreamBuf* const contents = fiStream_OpenOnDevice(contentsPath, archive.m_packfile);
        if (contents == nullptr) {
            continue;
        }
        rage::fiAsciiTokenizer tokenizer;
        tokenizer.m_lineNumber = 1;
        tokenizer.m_pStream = contents;
        tokenizer.m_currentChar = ' ';
        tokenizer.m_lineState = rage::fiAsciiTokenizer::kLineStart;
        Path name;
        while (tokenizer.GetToken(name, sizeof(name)) != 0) {
            // Without a copy, the archive is a file in the ones mounted so far.
            MakePath(source, g_archiveRoot, entry.m_folder, name);
            MakePath(copy, kCopyFolder, entry.m_folder, name);
            Archive& added = AddArchive(name);
            if (g_diskCache != nullptr && g_diskCache->IsSameFile(source, copy)) {
                strcpy(source, copy);
                added.m_isCopy = true;
            }
            MakeMountPath(mountPath, entry.m_folder);
            LoadAndMount(added, source, mountPath);
        }
        fiStreamBuf_Close(contents);
    }
    if (g_diskCache != nullptr) {
        g_diskCache->Resume(false);
    }
}
