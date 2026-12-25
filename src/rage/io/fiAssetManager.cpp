/**
 * fiAssetManager.cpp — the folders that relative file names are looked up in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiAssetManager.hpp"

#include <cstdio>
#include <cstring>

#include "rage/sys_param.hpp"

extern "C" {
int _stricmp(const char* first, const char* second);        // @ 0x82433A40
extern "C" void rage_DebugLog(const char* format, ...);                // empty in this build @ 0x8240E6D0
}

namespace {

sysParam s_pathParam("path");                               // @ 0x825D0688
sysParam s_checkNameLength("everybodytothelimit");          // @ 0x825D069C

bool IsSlash(char character) {
    return character == '/' || character == '\\';
}

/** True if a path does not start with a slash and names no drive. */
bool IsRelative(const char* path) {
    return path == nullptr || (!IsSlash(path[0]) && strchr(path, ':') == nullptr);
}

/** Copies up to `size - 1` characters and ends the string. */
void CopyBounded(char* out, const char* text, int size) {
    int i = 0;
    for (; i < size - 1 && text[i] != '\0'; ++i) {
        out[i] = text[i];
    }
    out[i] = '\0';
}

/** Appends as much as fits into `size` bytes. @ 0x820F0888 | size: 0x7C */
void AppendBounded(char* out, const char* text, int size) {
    const int length = static_cast<int>(strlen(out));
    CopyBounded(out + length, text, size - length);
}

/** Copies a folder name; all slashes become '/', and one is added at the end. @ 0x822E2628 */
void CopyFolder(char (&out)[fiAssetManager::kPathSize], int /*outSize*/, const char* folder) {
    CopyBounded(out, folder, sizeof(out));
    if (out[0] == '\0') {
        return;
    }
    const size_t length = strlen(out);
    for (char* character = out; *character != '\0'; ++character) {
        if (*character == '\\') {
            *character = '/';
        }
    }
    if (out[length - 1] != '/') {
        out[length] = '/';
        // A name of 0x7F characters puts this one behind the array, as in the original.
        (&out[0])[length + 1] = '\0';
    }
}

/**
 * Removes the first "name/../" of a path. Returns false if the first '.' does
 * not belong to one. @ 0x822E2A20 | size: 0x12C
 */
bool RemoveParentStep(char* path) {
    char* const dot = strchr(path, '.');
    if (dot == nullptr || dot <= path || !IsSlash(dot[-1]) || dot[1] != '.' || !IsSlash(dot[2])) {
        return false;
    }
    char* start = dot;
    while (start > path + 2 && !IsSlash(start[-2])) {
        --start;
    }
    // From here "/../" would leave the slash of the folder before it.
    const char* const rest = dot + 2;
    memmove(start - 2, rest, strlen(rest) + 1);
    return true;
}

/**
 * Appends the name and, unless the name has it, the extension. Then all slashes
 * become '/', and double ones single except at the start, which may be a
 * network name. @ 0x822E2830 | size: 0x1EC
 */
void AppendName(fiAssetManager* /*manager*/, char* out, int outSize, const char* name, const char* extension) {
    if (outSize > 0) {
        AppendBounded(out, name, outSize);
    } else {
        out[0] = '\0';
    }
    if (extension != nullptr && extension[0] != '\0') {
        const char* const dot = strrchr(name, '.');
        if (dot == nullptr || _stricmp(dot + 1, extension) != 0) {
            if (outSize > 0) {
                AppendBounded(out, ".", outSize);
                AppendBounded(out, extension, outSize);
            } else {
                out[0] = '\0';
            }
        }
    }

    char* to = out;
    for (const char* from = out; *from != '\0'; ++from) {
        *to = *from == '\\' ? '/' : *from;
        if (to < out + 2 || to[0] != '/' || to[-1] != '/') {
            ++to;
        }
    }
    *to = '\0';

    constexpr int kMaxFileName = 0x2A;
    char* const slash = strrchr(out, '/');
    if (slash != nullptr && static_cast<int>(strlen(slash + 1)) > kMaxFileName) {
        rage_DebugLog("Filename '%s' is too long!", out);
        if (s_checkNameLength.IsSet()) {
            strcpy(slash, "FilenameTooLong");
        }
    }
}

} // namespace

/** fiAssetManager_SetRoots @ 0x822E26E8 | size: 0x148 */
void fiAssetManager_SetRoots(fiAssetManager* manager, const char* paths) {
    manager->m_rootCount = 0;
    if (s_pathParam.IsSet()) {
        paths = s_pathParam.GetValue();
    }
    char text[0x100];
    CopyBounded(text, paths, sizeof(text));

    const char* path = strtok(text, ";");
    while (path != nullptr) {
        CopyFolder(manager->m_roots[manager->m_rootCount], fiAssetManager::kPathSize, path);
        if (++manager->m_rootCount == fiAssetManager::kMaxRoots) {
            break;
        }
        path = strtok(nullptr, ";");
    }
    if (manager->m_rootCount == 0) {
        manager->m_roots[0][0] = '\0';
        manager->m_rootCount = 1;
    }
}

/** fiAssetManager_BuildPath @ 0x822E2B50 | size: 0x1DC */
void fiAssetManager_BuildPath(fiAssetManager* manager, char* out, int outSize,
                              const char* name, const char* extension, int root) {
    if (IsRelative(name)) {
        CopyBounded(out, manager->m_roots[root], outSize);
        if (name[0] == '$') {
            name += 2;
        } else if (manager->m_folderDepth != 0) {
            const char* const folder = manager->m_folders[manager->m_folderDepth - 1];
            if (!IsRelative(folder)) {
                CopyBounded(out, folder, outSize);
            } else if (outSize > 0) {
                AppendBounded(out, folder, outSize);
            } else {
                out[0] = '\0';
            }
        }
    } else {
        out[0] = '\0';
    }
    while (RemoveParentStep(out)) {
    }
    AppendName(manager, out, outSize, name, extension);
}

/** fiAssetManager_GetFolder @ 0x822E2D30 | size: 0x12C */
void fiAssetManager_GetFolder(const fiAssetManager* manager, char* out, int /*outSize*/) {
    constexpr int kOutSize = 0x1FF;

    CopyBounded(out, manager->m_roots[0], kOutSize);
    if (manager->m_folderDepth != 0) {
        const char* const folder = manager->m_folders[manager->m_folderDepth - 1];
        if (folder[0] != '\0' && !IsRelative(folder)) {
            CopyBounded(out, folder, kOutSize);
        } else {
            AppendBounded(out, folder, kOutSize);
        }
    }
    while (RemoveParentStep(out)) {
    }
}

/** fiAssetManager_PushFolder @ 0x822E2E60 | size: 0x1E0 */
void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder) {
    char path[0x100];

    if (folder[0] == '$') {
        folder += 2;
    } else if (IsRelative(folder)) {
        const char* const current =
            manager->m_folderDepth != 0 ? manager->m_folders[manager->m_folderDepth - 1] : "";
        CopyBounded(path, current, sizeof(path));
        AppendBounded(path, folder, sizeof(path));
        folder = path;
    }
    CopyFolder(manager->m_folders[manager->m_folderDepth], fiAssetManager::kPathSize, folder);
    ++manager->m_folderDepth;
}

/** fiStreamBuf_OpenAll @ 0x822E3040 | size: 0x78 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(fiAssetManager* manager, const char* name,
                                            const char* extension, int /*unused*/, bool isReadOnly) {
    fiStreamBuf* stream = nullptr;
    if (manager->m_rootCount == 0 || !IsRelative(name)) {
        char path[0x100];
        fiAssetManager_BuildPath(manager, path, sizeof(path), name, extension, 0);
        return fiStream_Open(path, isReadOnly);
    }
    for (int i = 0; i < manager->m_rootCount && stream == nullptr; ++i) {
        char path[0x100];
        fiAssetManager_BuildPath(manager, path, sizeof(path), name, extension, i);
        stream = fiStream_Open(path, isReadOnly);
    }
    return stream;
}

/** fiAssetManager_Create @ 0x822E30B8 | size: 0x5C */
fiStreamBuf* fiAssetManager_Create(fiAssetManager* manager, const char* name,
                                   const char* extension) {
    char path[0x100];
    fiAssetManager_BuildPath(manager, path, sizeof(path), name, extension, 0);
    rage_DebugLog("Creating '%s'...", path);
    return fiStream_Create(path);
}

/** fiAssetManager_Exists @ 0x822E3118 | size: 0x54 */
bool fiAssetManager_Exists(fiAssetManager* manager, const char* name, const char* extension) {
    fiStreamBuf* const stream = fiStreamBuf_OpenAll(manager, name, extension, 1, true);
    if (stream == nullptr) {
        return false;
    }
    fiStreamBuf_Close(stream);
    return true;
}

/** fiAssetManager_GetFileName @ 0x822E3170 | size: 0x6C */
const char* fiAssetManager_GetFileName(const char* path) {
    if (path == nullptr) {
        return nullptr;
    }
    const char* name = path + strlen(path);
    while (name > path && !IsSlash(name[-1])) {
        --name;
    }
    return name;
}

/** fiAssetManager_RemoveFileName @ 0x822E31E0 | size: 0x124 */
void fiAssetManager_RemoveFileName(char* out, int /*outSize*/, const char* path) {
    if (out != path) {
        CopyBounded(out, path, 0x100);
    }
    if (out == nullptr) {
        return;
    }
    for (size_t i = strlen(out); i != 0; --i) {
        if (IsSlash(out[i - 1])) {
            out[i - 1] = '\0';
            return;
        }
    }
}
