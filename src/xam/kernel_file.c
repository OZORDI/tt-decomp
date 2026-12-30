/**
 * kernel_file.c - the kernel's file functions on top of the host's files
 * Rockstar Presents Table Tennis
 *
 * Nothing here is decompiled, see xam/kernel_file.h.
 */

#include "xam/kernel_file.h"
#include "content_drives.h"
#include "kernel_object.h"
#include "platform/host_assets.h"
#include "platform/host_files.h"
#include "platform/stand_in_objects.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

enum { kMaxPath = 1024, kMaxPattern = 256 };

enum {
    kAttributeReadOnly  = 0x01,
    kAttributeDirectory = 0x10,
    kAttributeNormal    = 0x80
};

/* The bits of DesiredAccess that let a caller write. */
static const uint32_t kWriteAccess = 0x40000000u | 0x10000000u | 0x02000000u | 0x6u;

typedef struct HostFile {
    int m_descriptor;               /* -1 for a folder */
    hostAsset* m_pAsset;            /* a converted archive; it has no descriptor */
    int64_t m_assetPosition;
    DIR* m_pDirectory;              /* opened by the first NtQueryDirectoryFile */
    bool m_isDirectory;
    bool m_deleteOnClose;
    bool m_isReadOnly;              /* it is on the disc: nothing about it can be changed */
    char m_pattern[kMaxPattern];    /* empty: all names */
    char m_path[kMaxPath];
} HostFile;

/* ── Paths ───────────────────────────────────────────────────────────────── */

static NTSTATUS StatusFromErrno(void)
{
    switch (errno) {
    case ENOENT:    return (NTSTATUS)STATUS_OBJECT_NAME_NOT_FOUND;
    case ENOTDIR:   return (NTSTATUS)STATUS_OBJECT_PATH_NOT_FOUND;
    case EEXIST:
    case ENOTEMPTY: return (NTSTATUS)STATUS_OBJECT_NAME_COLLISION;
    case EISDIR:    return (NTSTATUS)STATUS_FILE_IS_A_DIRECTORY;
    case EACCES:
    case EPERM:
    case EROFS:     return (NTSTATUS)STATUS_ACCESS_DENIED;
    case ENOSPC:    return (NTSTATUS)STATUS_DISK_FULL;
    case ENOMEM:    return (NTSTATUS)STATUS_NO_MEMORY;
    default:        return (NTSTATUS)STATUS_UNSUCCESSFUL;
    }
}

/** Replaces the last name of `path` by the one on the disk that differs only in case. */
static void FixCase(char* path, char* name)
{
    if (access(path, F_OK) == 0) {
        return;
    }
    char folder[kMaxPath];
    snprintf(folder, sizeof(folder), "%.*s", (int)(name - path), path);
    DIR* const directory = opendir(folder);
    if (directory == NULL) {
        return;
    }
    for (const struct dirent* entry; (entry = readdir(directory)) != NULL;) {
        if (strcasecmp(entry->d_name, name) == 0) {
            memcpy(name, entry->d_name, strlen(name));
            break;
        }
    }
    closedir(directory);
}

/** Tries the converted archives for a path of GetHostPath. The game sees a file with the time of the map and its own size. */
static hostAssetResult OpenAsset(const char* path, hostAsset** asset)
{
    const char* const root = hostFiles_GetGameFolder();
    const size_t length = strlen(root);
    *asset = NULL;
    if (strncmp(path, root, length) != 0 || path[length] != '/') {
        return HOST_ASSET_ORIGINAL;
    }
    const hostAssetResult result = hostAsset_Open(path + length + 1, asset);
    const char* const extension = strrchr(path, '.');
    if (result == HOST_ASSET_REFUSED && extension != NULL && strcasecmp(extension, ".rpf") == 0 && access(path, F_OK) == 0) {
        _Exit(2);       /* the reason is in the log; without its archive the game would only complain about the disc */
    }
    return result;
}

static int StatAsset(const hostAsset* asset, struct stat* status)
{
    const int result = stat(hostAsset_GetPath(asset), status);
    status->st_size = hostAsset_GetSize(asset);
    return result;
}

/** Adds the rest of a console path to the folder of its drive. Changes `rest`. */
static NTSTATUS AppendParts(char (*path)[kMaxPath], char* rest)
{
    size_t length = strlen(*path);
    char* state;
    for (char* part = strtok_r(rest, "/\\", &state); part != NULL; part = strtok_r(NULL, "/\\", &state)) {
        /* A name must not lead out of the drive. */
        if (length + strlen(part) + 2 > sizeof(*path) || strcmp(part, "..") == 0) {
            return (NTSTATUS)STATUS_OBJECT_PATH_NOT_FOUND;
        }
        if (strcmp(part, ".") == 0) {
            continue;
        }
        char* const end = *path + length;
        length += (size_t)snprintf(end, sizeof(*path) - length, "/%s", part);
        FixCase(*path, end + 1);
    }
    return STATUS_SUCCESS;
}

/** Turns a console path into a host path. The files of the game are read-only, as on the disc: the folder can be the user's
 *  only copy. */
static NTSTATUS GetHostPath(const ANSI_STRING* name, char (*path)[kMaxPath], bool* isReadOnly)
{
    static const struct {
        const char* m_prefix;
        const char* (*m_getFolder)(void);
    } kDrives[] = {
        { "game:",    hostFiles_GetGameFolder },
        { "D:",       hostFiles_GetGameFolder },        /* the disc */
        { "T:\\pong", hostFiles_GetGameFolder },        /* the folder on the hard disk of a development kit */
        { "cache:",   hostFiles_GetCacheFolder },
    };

    char text[kMaxPath];
    snprintf(text, sizeof(text), "%.*s", (int)name->Length, name->Buffer);
    size_t prefixLength = 0;
    if (Content_GetFolderOfDrive(text, *path, sizeof(*path), &prefixLength)) {
        *isReadOnly = false;
        return AppendParts(path, text + prefixLength);
    }
    for (size_t i = 0; i < sizeof(kDrives) / sizeof(kDrives[0]); ++i) {
        prefixLength = strlen(kDrives[i].m_prefix);
        if (strncasecmp(text, kDrives[i].m_prefix, prefixLength) != 0) {
            continue;
        }
        const char* const root = kDrives[i].m_getFolder();
        *isReadOnly = kDrives[i].m_getFolder == hostFiles_GetGameFolder;
        if (strcmp(kDrives[i].m_prefix, "cache:") == 0) {
            mkdir(root, 0777);      /* on the console this partition always exists */
        }
        snprintf(*path, sizeof(*path), "%s", root);
        return AppendParts(path, text + prefixLength);
    }
    return (NTSTATUS)STATUS_OBJECT_PATH_NOT_FOUND;
}

/* ── Attributes and times ────────────────────────────────────────────────── */

static const int64_t kUnixEpoch = 116444736000000000;   /* 1970 in units of 100 ns since 1601 */

static int64_t FileTimeFromUnix(time_t seconds)
{
    return (int64_t)seconds * 10000000 + kUnixEpoch;
}

static void FillInformation(const struct stat* status, FILE_NETWORK_OPEN_INFORMATION* information)
{
    const bool isDirectory = S_ISDIR(status->st_mode);

    information->CreationTime   = FileTimeFromUnix(status->st_ctime);
    information->LastAccessTime = FileTimeFromUnix(status->st_atime);
    information->LastWriteTime  = FileTimeFromUnix(status->st_mtime);
    information->ChangeTime     = FileTimeFromUnix(status->st_mtime);
    information->EndOfFile      = isDirectory ? 0 : (int64_t)status->st_size;
    information->AllocationSize = isDirectory ? 0 : (int64_t)status->st_blocks * 512;
    information->FileAttributes = isDirectory ? kAttributeDirectory : 0;
    if ((status->st_mode & S_IWUSR) == 0) {
        information->FileAttributes |= kAttributeReadOnly;
    }
    if (information->FileAttributes == 0) {
        information->FileAttributes = kAttributeNormal;
    }
}

NTSTATUS NtQueryFullAttributesFile(const OBJECT_ATTRIBUTES* ObjectAttributes,
                                   FILE_NETWORK_OPEN_INFORMATION* Attributes)
{
    char path[kMaxPath];
    struct stat status;
    bool isReadOnly;
    const NTSTATUS result = GetHostPath(ObjectAttributes->ObjectName, &path, &isReadOnly);
    if (result < 0) {
        return result;
    }
    hostAsset* asset = NULL;
    const hostAssetResult assetResult = isReadOnly ? OpenAsset(path, &asset) : HOST_ASSET_ORIGINAL;
    if (assetResult == HOST_ASSET_REFUSED) {
        return (NTSTATUS)STATUS_OBJECT_NAME_NOT_FOUND;
    }
    const int statResult = asset != NULL ? StatAsset(asset, &status) : stat(path, &status);
    const int error = errno;
    if (asset != NULL) {
        hostAsset_Close(asset);
    }
    if (statResult != 0) {
        errno = error;
        return StatusFromErrno();
    }
    FillInformation(&status, Attributes);
    return STATUS_SUCCESS;
}

/* ── Opening ─────────────────────────────────────────────────────────────── */

static void DestroyFile(void* pointer)
{
    HostFile* const file = (HostFile*)pointer;

    if (file->m_pDirectory != NULL) {
        closedir(file->m_pDirectory);
    }
    if (file->m_descriptor >= 0) {
        close(file->m_descriptor);
    }
    if (file->m_pAsset != NULL) {
        hostAsset_Close(file->m_pAsset);
    }
    if (file->m_deleteOnClose) {
        remove(file->m_path);
    }
    free(file);
}

/** Opens or creates what file->m_path names. Returns what it did in *information. */
static NTSTATUS OpenPath(HostFile* file, uint32_t access, uint32_t disposition, uint32_t options,
                         uint32_t* information)
{
    struct stat status;
    const bool isOnlyRead = disposition == FILE_OPEN && (access & kWriteAccess) == 0 && (options & FILE_DIRECTORY_FILE) == 0;
    if (file->m_isReadOnly && isOnlyRead) {
        switch (OpenAsset(file->m_path, &file->m_pAsset)) {
        case HOST_ASSET_OPENED:   *information = FILE_OPENED; return STATUS_SUCCESS;
        case HOST_ASSET_REFUSED:  return (NTSTATUS)STATUS_OBJECT_NAME_NOT_FOUND;
        case HOST_ASSET_ORIGINAL: break;
        }
    }
    const bool exists = stat(file->m_path, &status) == 0;

    if (!exists && (disposition == FILE_OPEN || disposition == FILE_OVERWRITE)) {
        return StatusFromErrno();
    }
    if (exists && disposition == FILE_CREATE) {
        *information = FILE_EXISTS;
        return (NTSTATUS)STATUS_OBJECT_NAME_COLLISION;
    }

    const bool isEmptied = disposition != FILE_OPEN && disposition != FILE_OPEN_IF
                        && disposition != FILE_CREATE;
    if (file->m_isReadOnly && (!exists || isEmptied || (access & kWriteAccess) != 0)) {
        return (NTSTATUS)STATUS_ACCESS_DENIED;
    }

    file->m_isDirectory = exists ? S_ISDIR(status.st_mode) : (options & FILE_DIRECTORY_FILE) != 0;
    if (file->m_isDirectory) {
        if ((options & FILE_NON_DIRECTORY_FILE) != 0) {
            return (NTSTATUS)STATUS_FILE_IS_A_DIRECTORY;
        }
        if (!exists && mkdir(file->m_path, 0777) != 0) {
            return StatusFromErrno();
        }
        *information = exists ? FILE_OPENED : FILE_CREATED;
        return STATUS_SUCCESS;
    }
    if ((options & FILE_DIRECTORY_FILE) != 0) {
        return (NTSTATUS)STATUS_OBJECT_PATH_NOT_FOUND;
    }

    int flags = (access & kWriteAccess) != 0 || isEmptied ? O_RDWR : O_RDONLY;
    flags |= exists ? 0 : O_CREAT;
    flags |= isEmptied ? O_TRUNC : 0;
    file->m_descriptor = open(file->m_path, flags, 0666);
    if (file->m_descriptor < 0) {
        return StatusFromErrno();
    }
    if (flags == O_RDONLY) {
        file->m_descriptor = hostStandIn_Open(file->m_descriptor);
        if (file->m_descriptor < 0) {
            return (NTSTATUS)STATUS_OBJECT_PATH_NOT_FOUND;
        }
    }
    *information = !exists ? FILE_CREATED
                 : !isEmptied ? FILE_OPENED
                 : disposition == FILE_SUPERSEDE ? FILE_SUPERSEDED : FILE_OVERWRITTEN;
    return STATUS_SUCCESS;
}

NTSTATUS NtCreateFile(HANDLE* FileHandle, uint32_t DesiredAccess,
                      const OBJECT_ATTRIBUTES* ObjectAttributes, IO_STATUS_BLOCK* IoStatusBlock,
                      const LARGE_INTEGER* AllocationSize, uint32_t FileAttributes,
                      uint32_t ShareAccess, uint32_t CreateDisposition, uint32_t CreateOptions)
{
    (void)AllocationSize; (void)FileAttributes; (void)ShareAccess;

    HostFile* const file = (HostFile*)calloc(1, sizeof(HostFile));
    if (file == NULL) {
        return (NTSTATUS)STATUS_NO_MEMORY;
    }
    file->m_descriptor = -1;
    IoStatusBlock->Information = 0;
    NTSTATUS result = GetHostPath(ObjectAttributes->ObjectName, &file->m_path, &file->m_isReadOnly);
    if (result >= 0) {
        result = OpenPath(file, DesiredAccess, CreateDisposition, CreateOptions,
                          &IoStatusBlock->Information);
    }
    if (getenv("TT_LOG_FILES") != NULL) {
        fprintf(stderr, "[host] open %.*s: %s\n", (int)ObjectAttributes->ObjectName->Length,
                ObjectAttributes->ObjectName->Buffer, result >= 0 ? "yes" : "no");
    }
    if (result >= 0) {
        result = KernelObject_Open(KERNEL_OBJECT_FILE, file, DestroyFile, FileHandle);
    } else {
        DestroyFile(file);
    }
    IoStatusBlock->Status = result;
    return result;
}

NTSTATUS NtOpenFile(HANDLE* FileHandle, uint32_t DesiredAccess,
                    const OBJECT_ATTRIBUTES* ObjectAttributes, IO_STATUS_BLOCK* IoStatusBlock,
                    uint32_t ShareAccess, uint32_t OpenOptions)
{
    return NtCreateFile(FileHandle, DesiredAccess, ObjectAttributes, IoStatusBlock, NULL, 0,
                        ShareAccess, FILE_OPEN, OpenOptions);
}

/* ── Reading and writing ─────────────────────────────────────────────────── */

/** Stores the result of a transfer, wakes who waits for it and lets the file go. */
static NTSTATUS Finish(void* object, IO_STATUS_BLOCK* ioStatus, HANDLE event, NTSTATUS status,
                       uint32_t information)
{
    ioStatus->Status = status;
    ioStatus->Information = information;
    if (event != NULL) {
        NtSetEvent(event, NULL);
    }
    ObDereferenceObject(object);
    return status;
}

/** Moves up to `length` bytes in one direction. Returns -1 on failure. */
static int64_t Transfer(int descriptor, void* readTo, const void* writeFrom, uint32_t length,
                        const LARGE_INTEGER* offset)
{
    uint32_t done = 0;

    while (done < length) {
        const size_t rest = length - done;
        ssize_t count;
        if (readTo != NULL) {
            count = offset != NULL ? pread(descriptor, (char*)readTo + done, rest, *offset + done)
                                   : read(descriptor, (char*)readTo + done, rest);
        } else {
            const char* const from = (const char*)writeFrom + done;
            count = offset != NULL ? pwrite(descriptor, from, rest, *offset + done)
                                   : write(descriptor, from, rest);
        }
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return -1;
        }
        if (count == 0) {
            break;
        }
        done += (uint32_t)count;
    }
    return done;
}

static NTSTATUS TransferFile(HANDLE handle, HANDLE event, IO_STATUS_BLOCK* ioStatus, void* readTo,
                             const void* writeFrom, uint32_t length, const LARGE_INTEGER* offset)
{
    void* object;
    HostFile* const file = (HostFile*)KernelObject_GetData(handle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    if (file->m_isDirectory || (file->m_pAsset != NULL && readTo == NULL)) {
        return Finish(object, ioStatus, event, (NTSTATUS)STATUS_INVALID_DEVICE_REQUEST, 0);
    }
    int64_t count;
    if (file->m_pAsset != NULL) {
        const int64_t position = offset != NULL ? *offset : file->m_assetPosition;
        count = hostAsset_Read(file->m_pAsset, readTo, length, position);
        if (offset == NULL && count > 0) {
            file->m_assetPosition = position + count;
        }
    } else {
        count = Transfer(file->m_descriptor, readTo, writeFrom, length, offset);
    }
    if (count < 0) {
        const NTSTATUS status = StatusFromErrno();
        fprintf(stderr, "[XAM] %u bytes of a file cannot be %s: %x\n", length, readTo != NULL ? "read" : "written",
                (unsigned)status);
        return Finish(object, ioStatus, event, status, 0);
    }
    const bool isAtEnd = readTo != NULL && count == 0 && length != 0;
    return Finish(object, ioStatus, event, isAtEnd ? (NTSTATUS)STATUS_END_OF_FILE : STATUS_SUCCESS,
                  (uint32_t)count);
}

NTSTATUS NtReadFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                    IO_STATUS_BLOCK* IoStatusBlock, void* Buffer, uint32_t Length,
                    const LARGE_INTEGER* ByteOffset)
{
    (void)ApcRoutine; (void)ApcContext;
    return TransferFile(FileHandle, Event, IoStatusBlock, Buffer, NULL, Length, ByteOffset);
}

NTSTATUS NtWriteFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                     IO_STATUS_BLOCK* IoStatusBlock, const void* Buffer, uint32_t Length,
                     const LARGE_INTEGER* ByteOffset)
{
    (void)ApcRoutine; (void)ApcContext;
    return TransferFile(FileHandle, Event, IoStatusBlock, NULL, Buffer, Length, ByteOffset);
}

bool hostFiles_GetPathOfHandle(uint32_t handle, char* path, uint32_t size)
{
    void* object;
    const HostFile* const file = (const HostFile*)KernelObject_GetData((HANDLE)(uintptr_t)handle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return false;
    }
    snprintf(path, size, "%s", file->m_pAsset != NULL ? hostAsset_GetPath(file->m_pAsset) : file->m_path);
    ObDereferenceObject(object);
    return true;
}

NTSTATUS NtFlushBuffersFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock)
{
    void* object;
    const HostFile* const file = (const HostFile*)KernelObject_GetData(FileHandle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    const bool isFlushed = file->m_isDirectory || fsync(file->m_descriptor) == 0;
    return Finish(object, IoStatusBlock, NULL, isFlushed ? STATUS_SUCCESS : StatusFromErrno(), 0);
}

/* ── Information ─────────────────────────────────────────────────────────── */

NTSTATUS NtQueryInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                                void* FileInformation, uint32_t Length,
                                uint32_t FileInformationClass)
{
    void* object;
    const HostFile* const file = (const HostFile*)KernelObject_GetData(FileHandle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }

    NTSTATUS status = STATUS_SUCCESS;
    struct stat attributes;
    switch (FileInformationClass) {
    case kFileNetworkOpenInformation:
        /* The size of a stand-in object is not that of the file with the name. */
        if ((file->m_pAsset != NULL ? StatAsset(file->m_pAsset, &attributes)
             : file->m_descriptor >= 0 ? fstat(file->m_descriptor, &attributes)
                                       : stat(file->m_path, &attributes)) == 0) {
            FillInformation(&attributes, (FILE_NETWORK_OPEN_INFORMATION*)FileInformation);
        } else {
            status = StatusFromErrno();
        }
        break;
    case kFilePositionInformation:
        *(int64_t*)FileInformation =
            file->m_isDirectory ? 0 : file->m_pAsset != NULL ? file->m_assetPosition
                                : (int64_t)lseek(file->m_descriptor, 0, SEEK_CUR);
        break;
    default:
        status = (NTSTATUS)STATUS_INVALID_PARAMETER;
        break;
    }
    return Finish(object, IoStatusBlock, NULL, status, status >= 0 ? Length : 0);
}

static NTSTATUS SetBasicInformation(const HostFile* file, const FILE_BASIC_INFORMATION* information)
{
    struct stat status;
    if (stat(file->m_path, &status) != 0) {
        return StatusFromErrno();
    }
    if (information->LastWriteTime != 0 || information->LastAccessTime != 0) {
        const int64_t written = information->LastWriteTime != 0
            ? information->LastWriteTime : FileTimeFromUnix(status.st_mtime);
        const int64_t accessed = information->LastAccessTime != 0
            ? information->LastAccessTime : FileTimeFromUnix(status.st_atime);
        const struct timespec times[2] = {
            { .tv_sec = (time_t)((accessed - kUnixEpoch) / 10000000),
              .tv_nsec = (long)((accessed - kUnixEpoch) % 10000000 * 100) },
            { .tv_sec = (time_t)((written - kUnixEpoch) / 10000000),
              .tv_nsec = (long)((written - kUnixEpoch) % 10000000 * 100) },
        };
        if (utimensat(AT_FDCWD, file->m_path, times, 0) != 0) {
            return StatusFromErrno();
        }
    }
    if (information->FileAttributes != 0 && !file->m_isDirectory) {
        const bool isReadOnly = (information->FileAttributes & kAttributeReadOnly) != 0;
        const mode_t mode = isReadOnly ? status.st_mode & ~(mode_t)(S_IWUSR | S_IWGRP | S_IWOTH)
                                       : status.st_mode | S_IWUSR;
        if (chmod(file->m_path, mode & 07777) != 0) {
            return StatusFromErrno();
        }
    }
    return STATUS_SUCCESS;
}

static NTSTATUS RenameFile(HostFile* file, const FILE_RENAME_INFORMATION* information)
{
    char path[kMaxPath];
    bool isReadOnly;
    const NTSTATUS status = GetHostPath(&information->FileName, &path, &isReadOnly);
    if (status < 0) {
        return status;
    }
    if (isReadOnly) {
        return (NTSTATUS)STATUS_ACCESS_DENIED;
    }
    if (!information->ReplaceIfExists && access(path, F_OK) == 0) {
        return (NTSTATUS)STATUS_OBJECT_NAME_COLLISION;
    }
    if (rename(file->m_path, path) != 0) {
        return StatusFromErrno();
    }
    strcpy(file->m_path, path);
    return STATUS_SUCCESS;
}

/** A folder that is not empty cannot be deleted; the caller learns that at once. */
static NTSTATUS SetDeleteOnClose(HostFile* file, bool isDeleted)
{
    if (isDeleted && file->m_isDirectory) {
        DIR* const directory = opendir(file->m_path);
        if (directory == NULL) {
            return StatusFromErrno();
        }
        int count = 0;
        for (const struct dirent* entry; (entry = readdir(directory)) != NULL;) {
            count += strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0;
        }
        closedir(directory);
        if (count != 0) {
            return (NTSTATUS)0xC0000101;    /* STATUS_DIRECTORY_NOT_EMPTY */
        }
    }
    file->m_deleteOnClose = isDeleted;
    return STATUS_SUCCESS;
}

NTSTATUS NtSetInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                              const void* FileInformation, uint32_t Length,
                              uint32_t FileInformationClass)
{
    (void)Length;

    void* object;
    HostFile* const file = (HostFile*)KernelObject_GetData(FileHandle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }

    if (file->m_isReadOnly && FileInformationClass != kFilePositionInformation) {
        return Finish(object, IoStatusBlock, NULL, (NTSTATUS)STATUS_ACCESS_DENIED, 0);
    }

    NTSTATUS status = STATUS_SUCCESS;
    switch (FileInformationClass) {
    case kFileBasicInformation:
        status = SetBasicInformation(file, (const FILE_BASIC_INFORMATION*)FileInformation);
        break;
    case kFileRenameInformation:
        status = RenameFile(file, (const FILE_RENAME_INFORMATION*)FileInformation);
        break;
    case kFileDispositionInformation:
        status = SetDeleteOnClose(file, *(const uint8_t*)FileInformation != 0);
        break;
    case kFilePositionInformation:
        if (file->m_pAsset != NULL && *(const int64_t*)FileInformation >= 0) {
            file->m_assetPosition = *(const int64_t*)FileInformation;
        } else if (file->m_isDirectory || file->m_pAsset != NULL
            || lseek(file->m_descriptor, (off_t)*(const int64_t*)FileInformation, SEEK_SET) < 0) {
            status = (NTSTATUS)STATUS_INVALID_PARAMETER;
        }
        break;
    case kFileEndOfFileInformation:
        if (file->m_isDirectory
            || ftruncate(file->m_descriptor, (off_t)*(const int64_t*)FileInformation) != 0) {
            status = file->m_isDirectory ? (NTSTATUS)STATUS_INVALID_PARAMETER : StatusFromErrno();
        }
        break;
    case kFileAllocationInformation:
        break;      /* the host decides how much it allocates */
    default:
        status = (NTSTATUS)STATUS_INVALID_PARAMETER;
        break;
    }
    return Finish(object, IoStatusBlock, NULL, status, 0);
}

/* ── Folders ─────────────────────────────────────────────────────────────── */

static bool MatchesPattern(const char* pattern, const char* name)
{
    for (; *pattern != '\0'; ++pattern, ++name) {
        if (*pattern == '*') {
            for (;; ++name) {
                if (MatchesPattern(pattern + 1, name)) {
                    return true;
                }
                if (*name == '\0') {
                    return false;
                }
            }
        }
        const char pair[2][2] = { { *pattern, '\0' }, { *name, '\0' } };
        if (*name == '\0' || (*pattern != '?' && strcasecmp(pair[0], pair[1]) != 0)) {
            return false;
        }
    }
    return *name == '\0';
}

/** Finds the next entry that matches and that has not vanished in the meantime. */
static const struct dirent* NextEntry(const HostFile* file, struct stat* status)
{
    for (const struct dirent* entry; (entry = readdir(file->m_pDirectory)) != NULL;) {
        char path[kMaxPath + 256];
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0
            || (file->m_pattern[0] != '\0' && !MatchesPattern(file->m_pattern, entry->d_name))) {
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s", file->m_path, entry->d_name);
        if (stat(path, status) == 0) {
            return entry;
        }
    }
    return NULL;
}

NTSTATUS NtQueryDirectoryFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                              IO_STATUS_BLOCK* IoStatusBlock,
                              FILE_DIRECTORY_INFORMATION* FileInformation, uint32_t Length,
                              const ANSI_STRING* FileName, uint32_t RestartScan)
{
    (void)ApcRoutine; (void)ApcContext;

    enum { kNameOffset = 0x40 };
    void* object;
    HostFile* const file = (HostFile*)KernelObject_GetData(FileHandle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    if (!file->m_isDirectory || Length <= kNameOffset) {
        return Finish(object, IoStatusBlock, Event, (NTSTATUS)STATUS_INVALID_PARAMETER, 0);
    }

    const bool isFirst = file->m_pDirectory == NULL;
    if (isFirst) {
        file->m_pDirectory = opendir(file->m_path);
        if (file->m_pDirectory == NULL) {
            return Finish(object, IoStatusBlock, Event, StatusFromErrno(), 0);
        }
        if (FileName != NULL) {
            snprintf(file->m_pattern, sizeof(file->m_pattern), "%.*s", (int)FileName->Length,
                     FileName->Buffer);
        }
    } else if (RestartScan != 0) {
        rewinddir(file->m_pDirectory);
    }

    struct stat status;
    const struct dirent* const entry = NextEntry(file, &status);
    if (entry == NULL) {
        return Finish(object, IoStatusBlock, Event,
                      (NTSTATUS)(isFirst ? STATUS_NO_SUCH_FILE : STATUS_NO_MORE_FILES), 0);
    }

    FILE_NETWORK_OPEN_INFORMATION information;
    FillInformation(&status, &information);
    uint32_t nameLength = (uint32_t)strlen(entry->d_name);
    if (nameLength > Length - kNameOffset) {
        nameLength = Length - kNameOffset;
    }
    FileInformation->NextEntryOffset = 0;
    FileInformation->FileIndex       = 0;
    FileInformation->CreationTime    = information.CreationTime;
    FileInformation->LastAccessTime  = information.LastAccessTime;
    FileInformation->LastWriteTime   = information.LastWriteTime;
    FileInformation->ChangeTime      = information.ChangeTime;
    FileInformation->EndOfFile       = information.EndOfFile;
    FileInformation->AllocationSize  = information.AllocationSize;
    FileInformation->FileAttributes  = information.FileAttributes;
    FileInformation->FileNameLength  = nameLength;
    memcpy(FileInformation->FileName, entry->d_name, nameLength);
    return Finish(object, IoStatusBlock, Event, STATUS_SUCCESS, kNameOffset + nameLength);
}

NTSTATUS NtQueryVolumeInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                                      void* FsInformation, uint32_t Length,
                                      uint32_t FsInformationClass)
{
    enum { kSizeInformation = 3, kSectorSize = 512 };
    void* object;
    const HostFile* const file = (const HostFile*)KernelObject_GetData(FileHandle, KERNEL_OBJECT_FILE, &object);
    if (file == NULL) {
        return (NTSTATUS)STATUS_INVALID_HANDLE;
    }
    struct statvfs volume;
    if (FsInformationClass != kSizeInformation) {
        return Finish(object, IoStatusBlock, NULL, (NTSTATUS)STATUS_INVALID_PARAMETER, 0);
    }
    if (statvfs(file->m_path, &volume) != 0) {
        return Finish(object, IoStatusBlock, NULL, StatusFromErrno(), 0);
    }
    FILE_FS_SIZE_INFORMATION* const information = (FILE_FS_SIZE_INFORMATION*)FsInformation;
    information->TotalAllocationUnits     = (int64_t)volume.f_blocks;
    information->AvailableAllocationUnits = (int64_t)volume.f_bavail;
    information->SectorsPerAllocationUnit = (uint32_t)(volume.f_frsize / kSectorSize);
    information->BytesPerSector           = kSectorSize;
    return Finish(object, IoStatusBlock, NULL, STATUS_SUCCESS, Length);
}
