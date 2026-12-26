/**
 * content.c - the console's storage devices, on the host
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The host has one device, a folder: hostFiles_GetSavedDataFolder. A package is a folder in there with the files that
 * the game puts in it, content/USER/TYPE/NAME, and beside it NAME.title with the name that is shown to the player (as
 * the game gave it, UTF-16) and NAME.png with the picture. In the original the XContent functions here jump to the
 * functions of the system library with the same names.
 */

#include "xam/content.h"

#include "content_drives.h"
#include "kernel_object.h"
#include "live/lists.h"
#include "overlapped.h"
#include "platform/host_files.h"
#include "user.h"
#include "xam/input.h"

#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

enum {
    kErrorPathNotFound     = 3,
    kErrorAccessDenied     = 5,
    kErrorInvalidHandle    = 6,
    kErrorNoMoreFiles      = 18,
    kErrorWriteFault       = 29,
    kErrorDiskFull         = 112,
    kErrorInvalidName      = 123,
    kErrorAlreadyExists    = 183
};

enum { kDeviceId = 1 };                 /* the only device */
enum { kPathSize = 1024, kNameSize = 42, kRootSize = 16, kMountCount = 8, kLocalUserCount = 4 };

/* ── Folders ─────────────────────────────────────────────────────────────── */

bool Content_MakeFolders(const char* path)
{
    char folder[kPathSize];
    if ((size_t)snprintf(folder, sizeof(folder), "%s", path) >= sizeof(folder)) {
        return false;
    }
    for (char* end = strchr(folder + 1, '/'); end != NULL; end = strchr(end + 1, '/')) {
        *end = '\0';
        if (mkdir(folder, 0777) != 0 && errno != EEXIST) {
            return false;
        }
        *end = '/';
    }
    return mkdir(folder, 0777) == 0 || errno == EEXIST;
}

/** The folder for one type of content. Users that are no players of this console stand for content that all share. */
static void GetTypeFolder(uint32_t user, uint32_t contentType, char (*folder)[kPathSize])
{
    char owner[24] = "shared";
    if (user < kLocalUserCount) {
        User_GetFolderName(user, &owner);
    }
    snprintf(*folder, sizeof(*folder), "%s/content/%s/%08x", hostFiles_GetSavedDataFolder(), owner, contentType);
}

/** Finds the folder of a package, which need not exist. Returns an error. */
static uint32_t GetPackageFolder(uint32_t user, const XCONTENT_DATA* content, char (*folder)[kPathSize])
{
    if (content == NULL || content->DeviceID != kDeviceId) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    if (user < kLocalUserCount && XamUserGetSigninState(user) == eXUserSigninState_NotSignedIn) {
        return kErrorAccessDenied;
    }
    char name[kNameSize + 1];
    memcpy(name, content->szFileName, kNameSize);
    name[kNameSize] = '\0';
    if (name[0] == '\0' || name[0] == '.' || strpbrk(name, "/\\:") != NULL) {
        return kErrorInvalidName;
    }
    GetTypeFolder(user, content->dwContentType, folder);
    const size_t length = strlen(*folder);
    /* Room for the longest ending of a file beside the package as well. */
    if (length + sizeof("/.title") + strlen(name) > sizeof(*folder)) {
        return kErrorInvalidName;
    }
    snprintf(*folder + length, sizeof(*folder) - length, "/%s", name);
    return ERROR_SUCCESS;
}

static bool IsFolder(const char* path)
{
    struct stat status;
    return stat(path, &status) == 0 && S_ISDIR(status.st_mode);
}

static void GetPathBeside(const char* folder, const char* ending, char (*path)[kPathSize])
{
    snprintf(*path, sizeof(*path), "%s%s", folder, ending);
}

/** Writes a small file beside a package. Returns an error. */
static uint32_t WriteBeside(const char* folder, const char* ending, const void* data, size_t size)
{
    char path[kPathSize];
    GetPathBeside(folder, ending, &path);
    FILE* const file = fopen(path, "wb");
    if (file == NULL) {
        return kErrorAccessDenied;
    }
    const bool isWritten = fwrite(data, 1, size, file) == size;
    return fclose(file) == 0 && isWritten ? ERROR_SUCCESS : kErrorWriteFault;
}

/* ── Devices ─────────────────────────────────────────────────────────────── */

/**
 * Jumps to XamShowDeviceSelectorUI @ 0x8258617C. @ 0x825670D8
 *
 * With a single device there is nothing to choose, so no screen is shown.
 */
uint32_t XShowDeviceSelectorUI(uint32_t user, uint32_t contentType, uint32_t flags, uint64_t size,
                               uint32_t* device, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)contentType;
    (void)flags;
    if (device == NULL || overlapped == NULL) {
        return ERROR_INVALID_PARAMETER;
    }

    struct statvfs status;
    uint32_t error = ERROR_SUCCESS;
    if (!Content_MakeFolders(hostFiles_GetSavedDataFolder()) || statvfs(hostFiles_GetSavedDataFolder(), &status) != 0) {
        fprintf(stderr, "[host] nothing can be saved in the folder \"%s\": %s\n", hostFiles_GetSavedDataFolder(),
                strerror(errno));
        error = ERROR_DEVICE_NOT_CONNECTED;
    } else if ((uint64_t)status.f_bavail * status.f_frsize < size) {
        error = kErrorDiskFull;
    }
    *device = error == ERROR_SUCCESS ? kDeviceId : 0;
    return FinishOverlapped(overlapped, error, 0);
}

/* ── Lists ───────────────────────────────────────────────────────────────── */

typedef struct Enumerator {
    uint32_t m_countPerCall;
    uint32_t m_count;
    uint32_t m_next;
    XCONTENT_DATA* m_packages;
} Enumerator;

static void DestroyEnumerator(void* data)
{
    Enumerator* const enumerator = (Enumerator*)data;
    free(enumerator->m_packages);
    free(enumerator);
}

/** Adds the packages of one folder. Returns false if there is no memory. */
static bool AddPackages(Enumerator* enumerator, uint32_t user, uint32_t contentType)
{
    char folder[kPathSize];
    GetTypeFolder(user, contentType, &folder);
    DIR* const directory = opendir(folder);
    if (directory == NULL) {
        return true;                    /* nothing has been saved yet */
    }
    bool isDone = true;
    for (const struct dirent* entry = readdir(directory); entry != NULL && isDone; entry = readdir(directory)) {
        char path[kPathSize];
        const size_t length = strlen(entry->d_name);
        if (entry->d_name[0] == '.' || length > kNameSize ||
            (size_t)snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name) >= sizeof(path) || !IsFolder(path)) {
            continue;
        }
        XCONTENT_DATA* const packages =
            (XCONTENT_DATA*)realloc(enumerator->m_packages, (enumerator->m_count + 1) * sizeof(XCONTENT_DATA));
        if (packages == NULL) {
            isDone = false;
            break;
        }
        enumerator->m_packages = packages;
        XCONTENT_DATA* const package = &packages[enumerator->m_count++];
        memset(package, 0, sizeof(*package));
        package->DeviceID = kDeviceId;
        package->dwContentType = contentType;
        memcpy(package->szFileName, entry->d_name, length);

        char titlePath[kPathSize];
        GetPathBeside(path, ".title", &titlePath);
        FILE* const title = fopen(titlePath, "rb");
        if (title != NULL) {
            const size_t count = sizeof(package->szDisplayName) / sizeof(package->szDisplayName[0]);
            const size_t read = fread(package->szDisplayName, sizeof(package->szDisplayName[0]), count - 1, title);
            package->szDisplayName[read] = 0;
            fclose(title);
        }
    }
    closedir(directory);
    return isDone;
}

/** Jumps to XamContentCreateEnumerator @ 0x825861EC. @ 0x82567588 */
uint32_t XContentCreateEnumerator(uint32_t user, uint32_t device, uint32_t contentType, uint32_t flags,
                                  uint32_t count, uint32_t* bufferSize, void** enumerator)
{
    enum { kExcludeCommonContent = 0x1000, kErrorNoMemory = 14 };
    enum { kSharedOwner = 0xFE };

    if (count == 0 || enumerator == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (device != 0 && device != kDeviceId) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    if (user < kLocalUserCount && XamUserGetSigninState(user) == eXUserSigninState_NotSignedIn) {
        return ERROR_NO_SUCH_USER;
    }
    Enumerator* const list = (Enumerator*)calloc(1, sizeof(Enumerator));
    if (list == NULL) {
        return kErrorNoMemory;
    }
    list->m_countPerCall = count;
    bool isDone = AddPackages(list, user, contentType);
    if (isDone && user < kLocalUserCount && (flags & kExcludeCommonContent) == 0) {
        isDone = AddPackages(list, kSharedOwner, contentType);
    }
    if (!isDone) {
        DestroyEnumerator(list);
        return kErrorNoMemory;
    }
    if (bufferSize != NULL) {
        *bufferSize = count * (uint32_t)sizeof(XCONTENT_DATA);
    }
    return KernelObject_Open(KERNEL_OBJECT_ENUMERATOR, list, DestroyEnumerator, enumerator) >= 0 ? ERROR_SUCCESS
                                                                                                 : kErrorNoMemory;
}

uint32_t XamEnumerate(void* enumerator, uint32_t flags, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                      void* overlapped);

/** @ 0x825861FC */
uint32_t XamEnumerate(void* enumerator, uint32_t flags, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                      void* overlapped)
{
    (void)flags;
    void* object;
    Enumerator* const list = (Enumerator*)KernelObject_GetData(enumerator, KERNEL_OBJECT_ENUMERATOR, &object);
    uint32_t error = ERROR_SUCCESS;
    if (list == NULL) {
        return LiveList_Enumerate(enumerator, buffer, bufferSize, itemCount, (XOVERLAPPED*)overlapped, &error)
            ? error : kErrorInvalidHandle;
    }

    uint32_t count = 0;
    if (buffer == NULL || bufferSize < list->m_countPerCall * sizeof(XCONTENT_DATA)) {
        error = ERROR_INVALID_PARAMETER;
    } else if (list->m_next == list->m_count) {
        error = kErrorNoMoreFiles;
    } else {
        count = list->m_count - list->m_next;
        if (count > list->m_countPerCall) {
            count = list->m_countPerCall;
        }
        memcpy(buffer, list->m_packages + list->m_next, count * sizeof(XCONTENT_DATA));
        list->m_next += count;
    }
    ObDereferenceObject(object);
    if (itemCount != NULL) {
        *itemCount = count;
    }
    return FinishOverlapped((XOVERLAPPED*)overlapped, error, count);
}

/* ── Drives ──────────────────────────────────────────────────────────────── */

typedef struct Mount {
    char m_root[kRootSize];             /* empty if not used */
    char m_folder[kPathSize];
} Mount;

static pthread_mutex_t s_mountMutex = PTHREAD_MUTEX_INITIALIZER;
static Mount s_mounts[kMountCount];

/** Needs s_mountMutex. An empty name finds a place that is not used. */
static Mount* FindMountLocked(const char* root)
{
    for (int i = 0; i < kMountCount; ++i) {
        if (strcasecmp(s_mounts[i].m_root, root) == 0) {
            return &s_mounts[i];
        }
    }
    return NULL;
}

bool Content_GetFolderOfDrive(const char* path, char* folder, size_t folderSize, size_t* prefixLength)
{
    const char* const colon = strchr(path, ':');
    char root[kRootSize];
    if (colon == NULL || colon == path || (size_t)(colon - path) >= sizeof(root)) {
        return false;
    }
    memcpy(root, path, (size_t)(colon - path));
    root[colon - path] = '\0';

    pthread_mutex_lock(&s_mountMutex);
    const Mount* const mount = FindMountLocked(root);
    if (mount != NULL) {
        snprintf(folder, folderSize, "%s", mount->m_folder);
        *prefixLength = (size_t)(colon - path) + 1;
    }
    pthread_mutex_unlock(&s_mountMutex);
    return mount != NULL;
}

static uint32_t MountFolder(const char* root, const char* folder)
{
    uint32_t error = ERROR_SUCCESS;
    pthread_mutex_lock(&s_mountMutex);
    if (FindMountLocked(root) != NULL) {
        error = kErrorAlreadyExists;
    } else {
        Mount* const mount = FindMountLocked("");
        if (mount == NULL) {
            error = kErrorAccessDenied;
        } else {
            snprintf(mount->m_folder, sizeof(mount->m_folder), "%s", folder);
            snprintf(mount->m_root, sizeof(mount->m_root), "%s", root);
        }
    }
    pthread_mutex_unlock(&s_mountMutex);
    return error;
}

/** Opens or creates the folder of a package. Returns an error. */
static uint32_t OpenPackage(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                            uint32_t* disposition)
{
    enum { kCreateNew = 1, kCreateAlways, kOpenExisting, kOpenAlways, kTruncateExisting, kActionMask = 0xF };
    enum { kCreatedNew = 1, kOpenedExisting = 2 };

    if (root == NULL || root[0] == '\0' || strlen(root) >= kRootSize || strchr(root, ':') != NULL) {
        return kErrorInvalidName;
    }
    char folder[kPathSize];
    uint32_t error = GetPackageFolder(user, content, &folder);
    if (error != ERROR_SUCCESS) {
        return error;
    }

    const bool exists = IsFolder(folder);
    switch (flags & kActionMask) {
    case kCreateNew:
        if (exists) {
            return kErrorAlreadyExists;
        }
        break;
    case kOpenExisting:
        if (!exists) {
            return kErrorPathNotFound;
        }
        break;
    case kOpenAlways:
        break;
    default:                            /* the game never empties a package */
        fprintf(stderr, "[XAM] XamContentCreate: the action %u is not implemented\n", flags & kActionMask);
        return ERROR_INVALID_PARAMETER;
    }
    if (!exists) {
        if (!Content_MakeFolders(folder)) {
            fprintf(stderr, "[host] the folder \"%s\" cannot be made: %s\n", folder, strerror(errno));
            return kErrorAccessDenied;
        }
        size_t length = 0;
        while (length < 127 && content->szDisplayName[length] != 0) {
            ++length;
        }
        error = WriteBeside(folder, ".title", content->szDisplayName, length * sizeof(content->szDisplayName[0]));
        if (error != ERROR_SUCCESS) {
            rmdir(folder);
            return error;
        }
    }
    if (disposition != NULL) {
        *disposition = exists ? kOpenedExisting : kCreatedNew;
    }
    return MountFolder(root, folder);
}

/** XamContentCreate @ 0x825861AC */
uint32_t XamContentCreate(uint32_t user, const char* root, const XCONTENT_DATA* content, uint32_t flags,
                          uint32_t* disposition, uint32_t* licenseMask, XOVERLAPPED* overlapped)
{
    if (licenseMask != NULL) {
        *licenseMask = 0;               /* only bought content has licenses */
    }
    return FinishOverlapped(overlapped, OpenPackage(user, root, content, flags, disposition), 0);
}

/** Jumps to XamContentClose @ 0x825861CC. @ 0x82567578 */
uint32_t XContentClose(const char* root, XOVERLAPPED* overlapped)
{
    uint32_t error = kErrorPathNotFound;
    pthread_mutex_lock(&s_mountMutex);
    Mount* const mount = root != NULL && root[0] != '\0' ? FindMountLocked(root) : NULL;
    if (mount != NULL) {
        mount->m_root[0] = '\0';
        error = ERROR_SUCCESS;
    }
    pthread_mutex_unlock(&s_mountMutex);
    return FinishOverlapped(overlapped, error, 0);
}

/* ── Other operations ────────────────────────────────────────────────────── */

/** Jumps to XamContentSetThumbnail @ 0x825861DC. @ 0x82567580 */
uint32_t XContentSetThumbnail(uint32_t user, const XCONTENT_DATA* content, const void* image,
                              uint32_t imageSize, XOVERLAPPED* overlapped)
{
    char folder[kPathSize];
    uint32_t error = GetPackageFolder(user, content, &folder);
    if (error == ERROR_SUCCESS) {
        error = IsFolder(folder) ? WriteBeside(folder, ".png", image, imageSize) : kErrorPathNotFound;
    }
    return FinishOverlapped(overlapped, error, 0);
}

/** Removes the files of a package and then its folder. The game puts no folders in there. */
static uint32_t DeletePackage(const char* folder)
{
    DIR* const directory = opendir(folder);
    if (directory == NULL) {
        return kErrorPathNotFound;
    }
    for (const struct dirent* entry = readdir(directory); entry != NULL; entry = readdir(directory)) {
        char path[kPathSize];
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0 &&
            (size_t)snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name) < sizeof(path)) {
            unlink(path);
        }
    }
    closedir(directory);
    if (rmdir(folder) != 0) {
        return kErrorAccessDenied;
    }
    char path[kPathSize];
    GetPathBeside(folder, ".title", &path);
    unlink(path);
    GetPathBeside(folder, ".png", &path);
    unlink(path);
    return ERROR_SUCCESS;
}

/** Jumps to XamContentDelete @ 0x825861BC. @ 0x82567570 */
uint32_t XContentDelete(uint32_t user, const XCONTENT_DATA* content, XOVERLAPPED* overlapped)
{
    char folder[kPathSize];
    uint32_t error = GetPackageFolder(user, content, &folder);
    if (error == ERROR_SUCCESS) {
        error = DeletePackage(folder);
    }
    return FinishOverlapped(overlapped, error, 0);
}
