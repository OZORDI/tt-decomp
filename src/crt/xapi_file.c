/**
 * xapi_file.c - Win32 calls for files and folders
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Part of the console's XAPI library. See xam/xapi.h.
 */

#include "xam/xapi.h"

#include "crt/crt_internal.h"
#include "platform/host_files.h"
#include "xam/kernel_file.h"

#include <stddef.h>
#include <string.h>

void Crt_SetLastNtError(int32_t status);        /* status -> last error @ 0x8242BF10 */

enum {
    kErrorPathNotFound     = 3,
    kErrorAccessDenied     = 5,
    kErrorFileExists       = 80,
    kErrorInvalidParameter = 87,
    kErrorNegativeSeek     = 131,
    kErrorAlreadyExists    = 183
};

enum {
    kAccessDelete         = 0x00010000,
    kAccessSynchronize    = 0x00100000,
    kAccessList           = 0x00000001,     /* a folder's contents */
    kAccessReadAttributes = 0x00000080,
    kAccessSetAttributes  = 0x00000100
};

enum {
    kShareAll = 7,
    kOptionsFolder         = 0x4021,        /* folder, synchronous, backup intent */
    kOptionsAny            = 0x4020
};

/** What the BOOL functions do with the kernel's answer. */
static int32_t ReportStatus(NTSTATUS status)
{
    if (status < 0) {
        Crt_SetLastNtError(status);
        return 0;
    }
    return 1;
}

static OBJECT_ATTRIBUTES GetAttributes(const ANSI_STRING* name)
{
    enum { kIgnoreCase = 0x40 };
    const OBJECT_ATTRIBUTES attributes = { (HANDLE)(intptr_t)-3, name, kIgnoreCase };
    return attributes;
}

static NTSTATUS OpenByName(HANDLE* file, const char* name, uint32_t access,
                           IO_STATUS_BLOCK* ioStatus, uint32_t share, uint32_t options)
{
    ANSI_STRING string;
    RtlInitAnsiString(&string, name);
    const OBJECT_ATTRIBUTES attributes = GetAttributes(&string);
    return NtOpenFile(file, access, &attributes, ioStatus, share, options);
}

/* ── Opening ───────────────────────────────────────────────────────────── */

/** The kernel has a bit for each flag of CreateFile, in another place. */
static uint32_t GetCreateOptions(uint32_t flags)
{
    static const struct { uint32_t m_flag, m_option; } kOptions[] = {
        { 0x80000000u, 0x00000002u },   /* write through */
        { 0x20000000u, 0x00000008u },   /* no buffering */
        { 0x10000000u, 0x00000800u },   /* random access */
        { 0x08000000u, 0x00000004u },   /* sequential scan */
        { 0x04000000u, 0x00001000u },   /* delete on close */
        { 0x02000000u, 0x00004000u },   /* backup semantics: folders too */
    };
    uint32_t options = 0;
    for (size_t i = 0; i < sizeof(kOptions) / sizeof(kOptions[0]); ++i) {
        if ((flags & kOptions[i].m_flag) != 0) {
            options |= kOptions[i].m_option;
        }
    }
    if ((flags & kFileFlagOverlapped) == 0) {
        options |= 0x20;                /* synchronous */
    }
    if ((flags & 0x02000000u) == 0) {
        options |= FILE_NON_DIRECTORY_FILE;
    }
    return options;
}

/** CreateFile @ 0x82567368 | size: 0x1E4 */
void* CreateFile(const char* name, uint32_t access, uint32_t share, void* security,
                 uint32_t disposition, uint32_t flags, void* templateFile)
{
    (void)security; (void)templateFile;

    enum { kFileAttributes = 0x7FA7, kFlagDeleteOnClose = 0x04000000 };
    uint32_t kernelDisposition;
    switch (disposition) {
    case kCreateNew:    kernelDisposition = FILE_CREATE;       break;
    case kCreateAlways: kernelDisposition = FILE_OVERWRITE_IF; break;
    case kOpenExisting: kernelDisposition = FILE_OPEN;         break;
    case kOpenAlways:   kernelDisposition = FILE_OPEN_IF;      break;
    default:
        if (disposition != kTruncateExisting || (access & kGenericWrite) == 0) {
            Crt_SetLastNtError((NTSTATUS)STATUS_INVALID_PARAMETER);
            return INVALID_HANDLE_VALUE;
        }
        kernelDisposition = FILE_OVERWRITE;
        break;
    }

    ANSI_STRING string;
    RtlInitAnsiString(&string, name);
    const int hasSlashAtEnd = string.Length > 1 && name[string.Length - 1] == '\\';
    const OBJECT_ATTRIBUTES attributes = GetAttributes(&string);
    if ((flags & kFlagDeleteOnClose) != 0) {
        access |= kAccessDelete;
    }

    HANDLE file;
    IO_STATUS_BLOCK ioStatus;
    const NTSTATUS status = NtCreateFile(
        &file, access | kAccessSynchronize | kAccessReadAttributes, &attributes, &ioStatus, NULL,
        flags & kFileAttributes, share, kernelDisposition, GetCreateOptions(flags));
    if (status < 0) {
        Crt_SetLastNtError(status);
        if (status == (NTSTATUS)STATUS_OBJECT_NAME_COLLISION) {
            Crt_SetLastError(kErrorFileExists);
        } else if (status == (NTSTATUS)STATUS_FILE_IS_A_DIRECTORY) {
            Crt_SetLastError(hasSlashAtEnd ? kErrorPathNotFound : kErrorAccessDenied);
        }
        return INVALID_HANDLE_VALUE;
    }
    const int existed =
        (disposition == kCreateAlways && ioStatus.Information == FILE_OVERWRITTEN)
        || (disposition == kOpenAlways && ioStatus.Information == FILE_OPENED);
    Crt_SetLastError(existed ? kErrorAlreadyExists : 0);
    return file;
}

/* ── Reading and writing ───────────────────────────────────────────────── */

static LARGE_INTEGER GetOffset(const OVERLAPPED* overlapped)
{
    return (LARGE_INTEGER)((uint64_t)overlapped->OffsetHigh << 32 | overlapped->Offset);
}

/** An event with its lowest bit set keeps completion packets away: no context then. */
static void* GetApcContext(OVERLAPPED* overlapped)
{
    return ((uintptr_t)overlapped->hEvent & 1) != 0 ? NULL : overlapped;
}

/** Waits for a transfer that has not finished yet and returns how it ended. */
static NTSTATUS WaitForTransfer(void* file, NTSTATUS status, const IO_STATUS_BLOCK* ioStatus)
{
    if (status == STATUS_PENDING) {
        status = NtWaitForSingleObjectEx(file, 1, 0, NULL);
        if (status >= 0) {
            status = ioStatus->Status;
        }
    }
    return status;
}

static int IsWarning(NTSTATUS status)
{
    return ((uint32_t)status & 0xC0000000u) == 0x80000000u;
}

/** WriteFile @ 0x82567610 | size: 0x124 */
int32_t WriteFile(void* file, const void* buffer, uint32_t size, uint32_t* bytesWritten,
                  OVERLAPPED* overlapped)
{
    if (bytesWritten != NULL) {
        *bytesWritten = 0;
    }
    if (overlapped != NULL) {
        overlapped->Internal = STATUS_PENDING;
        const LARGE_INTEGER offset = GetOffset(overlapped);
        const NTSTATUS status =
            NtWriteFile(file, overlapped->hEvent, NULL, GetApcContext(overlapped),
                        (IO_STATUS_BLOCK*)overlapped, buffer, size, &offset);
        if (((uint32_t)status & 0xC0000000u) == 0xC0000000u || status == STATUS_PENDING) {
            Crt_SetLastNtError(status);
            return 0;
        }
        if (bytesWritten != NULL) {
            *bytesWritten = overlapped->InternalHigh;
        }
        return 1;
    }

    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = NtWriteFile(file, NULL, NULL, NULL, &ioStatus, buffer, size, NULL);
    status = WaitForTransfer(file, status, &ioStatus);
    if (status >= 0 || IsWarning(status)) {
        *bytesWritten = ioStatus.Information;
    }
    return ReportStatus(status);
}

/** ReadFile @ 0x82567738 | size: 0x164 — reading at the end gives 0 bytes and no error. */
int32_t ReadFile(void* file, void* buffer, uint32_t size, uint32_t* bytesRead,
                 OVERLAPPED* overlapped)
{
    if (bytesRead != NULL) {
        *bytesRead = 0;
    }
    if (overlapped != NULL) {
        overlapped->Internal = STATUS_PENDING;
        const LARGE_INTEGER offset = GetOffset(overlapped);
        const NTSTATUS status =
            NtReadFile(file, overlapped->hEvent, NULL, GetApcContext(overlapped),
                       (IO_STATUS_BLOCK*)overlapped, buffer, size, &offset);
        if (status < 0 || status == STATUS_PENDING) {
            Crt_SetLastNtError(status);
            return 0;
        }
        if (bytesRead != NULL) {
            *bytesRead = overlapped->InternalHigh;
        }
        return 1;
    }

    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = NtReadFile(file, NULL, NULL, NULL, &ioStatus, buffer, size, NULL);
    status = WaitForTransfer(file, status, &ioStatus);
    if (status == (NTSTATUS)STATUS_END_OF_FILE) {
        *bytesRead = 0;
        return 1;
    }
    if (status >= 0 || IsWarning(status)) {
        *bytesRead = ioStatus.Information;
    }
    return ReportStatus(status);
}

/** FlushFileBuffers @ 0x82568170 | size: 0x3C */
int32_t FlushFileBuffers(void* file)
{
    IO_STATUS_BLOCK ioStatus;
    return ReportStatus(NtFlushBuffersFile(file, &ioStatus));
}

/* ── Position, size and times ──────────────────────────────────────────── */

static NTSTATUS QueryNetworkOpen(void* file, FILE_NETWORK_OPEN_INFORMATION* information)
{
    IO_STATUS_BLOCK ioStatus;
    return NtQueryInformationFile(file, &ioStatus, information, 0x38, kFileNetworkOpenInformation);
}

static NTSTATUS QueryPosition(void* file, int64_t* position)
{
    IO_STATUS_BLOCK ioStatus;
    return NtQueryInformationFile(file, &ioStatus, position, sizeof(*position),
                                  kFilePositionInformation);
}

/** SetFilePointer @ 0x825679E0 | size: 0x144 */
uint32_t SetFilePointer(void* file, int32_t distance, int32_t* distanceHigh, uint32_t method)
{
    const uint32_t kFailed = 0xFFFFFFFFu;
    int64_t position = method == kFileBegin ? hostFiles_GetPosition(distance) : distance;
    if (distanceHigh != NULL) {
        position = (int64_t)((uint64_t)(uint32_t)*distanceHigh << 32 | (uint32_t)distance);
    }

    if (method != kFileBegin) {         /* unknown methods count from the current position */
        int64_t start;
        NTSTATUS status;
        if (method == kFileEnd) {
            FILE_NETWORK_OPEN_INFORMATION information;
            status = QueryNetworkOpen(file, &information);
            start = status >= 0 ? information.EndOfFile : 0;
        } else {
            status = QueryPosition(file, &start);
        }
        if (status < 0) {
            Crt_SetLastNtError(status);
            return kFailed;
        }
        position += start;
    }
    if (position < 0) {
        Crt_SetLastError(kErrorNegativeSeek);
        return kFailed;
    }
    if (distanceHigh == NULL && position >> 32 != 0) {
        Crt_SetLastError(kErrorInvalidParameter);
        return kFailed;
    }

    IO_STATUS_BLOCK ioStatus;
    const NTSTATUS status = NtSetInformationFile(file, &ioStatus, &position, sizeof(position),
                                                 kFilePositionInformation);
    if (status < 0) {
        Crt_SetLastNtError(status);
        if (distanceHigh != NULL) {
            *distanceHigh = -1;
        }
        return kFailed;
    }
    if (distanceHigh != NULL) {
        *distanceHigh = (int32_t)(position >> 32);
    }
    if ((uint32_t)position == kFailed) {
        Crt_SetLastError(0);            /* tells this position from a failure */
    }
    return (uint32_t)position;
}

/** SetEndOfFile @ 0x82567B28 | size: 0xA4 — cuts the file at its position. */
int32_t SetEndOfFile(void* file)
{
    IO_STATUS_BLOCK ioStatus;
    int64_t position;
    NTSTATUS status = QueryPosition(file, &position);
    if (status >= 0) {
        const int64_t endOfFile = position;
        status = NtSetInformationFile(file, &ioStatus, &endOfFile, sizeof(endOfFile),
                                      kFileEndOfFileInformation);
    }
    if (status >= 0) {
        const int64_t allocationSize = position;
        status = NtSetInformationFile(file, &ioStatus, &allocationSize, sizeof(allocationSize),
                                      kFileAllocationInformation);
    }
    return ReportStatus(status);
}

/** GetFileSizeEx @ 0x82567D78 | size: 0x5C */
int32_t GetFileSizeEx(void* file, int64_t* size)
{
    FILE_NETWORK_OPEN_INFORMATION information;
    const NTSTATUS status = QueryNetworkOpen(file, &information);
    if (status >= 0) {
        *size = information.EndOfFile;
    }
    return ReportStatus(status);
}

/** GetFileTime @ 0x82567960 | size: 0x7C */
int32_t GetFileTime(void* file, int64_t* creation, int64_t* lastAccess, int64_t* lastWrite)
{
    FILE_NETWORK_OPEN_INFORMATION information;
    const NTSTATUS status = QueryNetworkOpen(file, &information);
    if (status >= 0) {
        if (creation != NULL) {
            *creation = information.CreationTime;
        }
        if (lastAccess != NULL) {
            *lastAccess = information.LastAccessTime;
        }
        if (lastWrite != NULL) {
            *lastWrite = information.LastWriteTime;
        }
    }
    return ReportStatus(status);
}

/** SetFileTime @ 0x82567BD0 | size: 0xAC */
int32_t SetFileTime(void* file, const int64_t* creation, const int64_t* lastAccess,
                    const int64_t* lastWrite)
{
    IO_STATUS_BLOCK ioStatus;
    FILE_BASIC_INFORMATION information = { 0 };
    if (creation != NULL) {
        information.CreationTime = *creation;
    }
    if (lastAccess != NULL) {
        information.LastAccessTime = *lastAccess;
    }
    if (lastWrite != NULL) {
        information.LastWriteTime = *lastWrite;
    }
    return ReportStatus(NtSetInformationFile(file, &ioStatus, &information, 0x28,
                                             kFileBasicInformation));
}

/* ── Files and folders by name ─────────────────────────────────────────── */

/** GetFileAttributes @ 0x82567C80 | size: 0x64 */
uint32_t GetFileAttributes(const char* name)
{
    ANSI_STRING string;
    RtlInitAnsiString(&string, name);
    const OBJECT_ATTRIBUTES attributes = GetAttributes(&string);
    FILE_NETWORK_OPEN_INFORMATION information;
    if (!ReportStatus(NtQueryFullAttributesFile(&attributes, &information))) {
        return 0xFFFFFFFFu;
    }
    return information.FileAttributes;
}

/** Changes an open file, closes it, and returns what became of the change. */
static NTSTATUS SetAndClose(HANDLE file, const void* information, uint32_t size,
                            uint32_t informationClass)
{
    IO_STATUS_BLOCK ioStatus;
    const NTSTATUS status = NtSetInformationFile(file, &ioStatus, information, size,
                                                 informationClass);
    NtClose(file);
    return status;
}

/** SetFileAttributes @ 0x82567EC0 | size: 0xDC */
int32_t SetFileAttributes(const char* name, uint32_t attributes)
{
    enum { kSettableAttributes = 0x3127 };
    HANDLE file;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = OpenByName(&file, name, kAccessSynchronize | kAccessSetAttributes, &ioStatus,
                                 kShareAll, kOptionsAny);
    if (status >= 0) {
        FILE_BASIC_INFORMATION information = { 0 };
        information.FileAttributes = (attributes & kSettableAttributes) | kFileAttributeNormal;
        status = SetAndClose(file, &information, 0x28, kFileBasicInformation);
    }
    return ReportStatus(status);
}

/** DeleteFile @ 0x82567FF8 | size: 0xB4 */
int32_t DeleteFile(const char* name)
{
    HANDLE file;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = OpenByName(&file, name, kAccessDelete, &ioStatus, kShareAll,
                                 0x4000 | FILE_NON_DIRECTORY_FILE);
    if (status >= 0) {
        const uint8_t isDeleted = 1;
        status = SetAndClose(file, &isDeleted, sizeof(isDeleted), kFileDispositionInformation);
    }
    return ReportStatus(status);
}

/** MoveFile @ 0x82567188 | size: 0xD0 — an existing file is not replaced. */
int32_t MoveFile(const char* name, const char* newName)
{
    HANDLE file;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = OpenByName(&file, name, kAccessSynchronize | kAccessDelete, &ioStatus,
                                 kShareAll, kOptionsAny);
    if (status >= 0) {
        FILE_RENAME_INFORMATION information;
        information.ReplaceIfExists = 0;
        information.RootDirectory = (HANDLE)(intptr_t)-3;
        RtlInitAnsiString(&information.FileName, newName);
        status = SetAndClose(file, &information, 0x10, kFileRenameInformation);
    }
    return ReportStatus(status);
}

/** CreateDirectory @ 0x82567CE8 | size: 0x8C */
int32_t CreateDirectory(const char* name, void* security)
{
    (void)security;

    ANSI_STRING string;
    RtlInitAnsiString(&string, name);
    const OBJECT_ATTRIBUTES attributes = GetAttributes(&string);
    HANDLE directory;
    IO_STATUS_BLOCK ioStatus;
    const NTSTATUS status = NtCreateFile(
        &directory, kAccessSynchronize | kAccessList, &attributes, &ioStatus, NULL,
        kFileAttributeNormal, kFileShareRead | kFileShareWrite, FILE_CREATE, kOptionsFolder);
    if (status >= 0) {
        NtClose(directory);
    }
    return ReportStatus(status);
}

/** Deletes an empty folder. @ 0x82568C20 | size: 0x9C */
static NTSTATUS RemoveEmptyFolder(const ANSI_STRING* name)
{
    const OBJECT_ATTRIBUTES attributes = GetAttributes(name);
    HANDLE directory;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = NtOpenFile(&directory, kAccessSynchronize | kAccessDelete, &attributes,
                                 &ioStatus, kShareAll, kOptionsFolder);
    if (status < 0) {
        return status;
    }
    const uint8_t isDeleted = 1;
    status = NtSetInformationFile(directory, &ioStatus, &isDeleted, sizeof(isDeleted),
                                  kFileDispositionInformation);
    NtClose(directory);
    return status < 0 ? status : ioStatus.Status;
}

/** RemoveDirectory @ 0x82567E68 | size: 0x58 */
int32_t RemoveDirectory(const char* name)
{
    ANSI_STRING string;
    RtlInitAnsiString(&string, name);
    return ReportStatus(RemoveEmptyFolder(&string));
}

/* ── Searching ─────────────────────────────────────────────────────────── */

/** An entry with room for its name. */
typedef union DirectoryEntry {
    FILE_DIRECTORY_INFORMATION m_information;
    uint8_t m_bytes[0x148];
} DirectoryEntry;

static void SplitWords(uint32_t (*words)[2], int64_t value)
{
    (*words)[0] = (uint32_t)((uint64_t)value >> 32);
    (*words)[1] = (uint32_t)value;
}

/** @ 0x825690A0 | size: 0xB8 */
static void CopyFindData(const FILE_DIRECTORY_INFORMATION* entry, WIN32_FIND_DATA* data)
{
    data->dwFileAttributes = entry->FileAttributes;
    SplitWords(&data->ftCreationTime, entry->CreationTime);
    SplitWords(&data->ftLastAccessTime, entry->LastAccessTime);
    SplitWords(&data->ftLastWriteTime, entry->LastWriteTime);
    data->nFileSizeHigh = (uint32_t)((uint64_t)entry->EndOfFile >> 32);
    data->nFileSizeLow  = (uint32_t)entry->EndOfFile;
    memcpy(data->cFileName, entry->FileName, entry->FileNameLength);
    data->cFileName[entry->FileNameLength] = '\0';
    data->cAlternateFileName[0] = '\0';
}

/**
 * Opens the folder of a path and reads the first entry that matches its last
 * part. @ 0x82568A68 | size: 0x164
 */
static NTSTATUS OpenSearch(const OBJECT_ATTRIBUTES* attributes, DirectoryEntry* entry,
                           uint32_t entrySize, HANDLE* search)
{
    ANSI_STRING folder = *attributes->ObjectName;
    uint16_t length = folder.Length;
    while (length != 0 && folder.Buffer[length - 1] != '\\') {
        --length;
    }
    ANSI_STRING pattern;
    pattern.Length = pattern.MaximumLength = (uint16_t)(folder.Length - length);
    pattern.Buffer = folder.Buffer + length;
    folder.Length = folder.MaximumLength = length;
    if (length == 0 || pattern.Length == 0) {
        return (NTSTATUS)STATUS_INVALID_PARAMETER;
    }
    if (pattern.Length == 3 && pattern.Buffer[0] == '*' && pattern.Buffer[1] == '.' && pattern.Buffer[2] == '*') {
        pattern.Length = 0;
    }

    const OBJECT_ATTRIBUTES folderAttributes = {
        attributes->RootDirectory, &folder, attributes->Attributes
    };
    HANDLE directory = NULL;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = NtOpenFile(&directory, kAccessSynchronize | kAccessList, &folderAttributes,
                                 &ioStatus, kFileShareRead | kFileShareWrite, kOptionsFolder);
    if (status < 0) {
        return status;
    }
    status = NtQueryDirectoryFile(directory, NULL, NULL, NULL, &ioStatus, &entry->m_information,
                                  entrySize, &pattern, 0);
    if (status < 0) {
        NtClose(directory);
        return status;
    }
    if (search != NULL) {
        *search = directory;
    } else {
        NtClose(directory);
    }
    return ioStatus.Status;
}

/** FindFirstFile @ 0x82567DD8 | size: 0x8C */
void* FindFirstFile(const char* pattern, WIN32_FIND_DATA* data)
{
    ANSI_STRING string;
    RtlInitAnsiString(&string, pattern);
    const OBJECT_ATTRIBUTES attributes = GetAttributes(&string);
    HANDLE search = NULL;
    DirectoryEntry entry;
    if (!ReportStatus(OpenSearch(&attributes, &entry, sizeof(entry), &search))) {
        return INVALID_HANDLE_VALUE;
    }
    CopyFindData(&entry.m_information, data);
    return search;
}

/** FindNextFile @ 0x82567FA0 | size: 0x58 (the query itself at 0x82568BD0) */
int32_t FindNextFile(void* find, WIN32_FIND_DATA* data)
{
    DirectoryEntry entry;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = NtQueryDirectoryFile(find, NULL, NULL, NULL, &ioStatus, &entry.m_information,
                                           sizeof(entry), NULL, 0);
    if (status >= 0) {
        status = ioStatus.Status;
    }
    if (!ReportStatus(status)) {
        return 0;
    }
    CopyFindData(&entry.m_information, data);
    return 1;
}

/** GetDiskFreeSpaceEx @ 0x82567258 | size: 0x10C */
int32_t GetDiskFreeSpaceEx(const char* directory, uint64_t* freeForCaller, uint64_t* total,
                           uint64_t* totalFree)
{
    enum { kSizeInformation = 3, kErrorFileNotFound = 2, kOptionFreeSpaceQuery = 0x00800000 };
    HANDLE file;
    IO_STATUS_BLOCK ioStatus;
    NTSTATUS status = OpenByName(&file, directory, kAccessSynchronize | kAccessList, &ioStatus,
                                 kFileShareRead | kFileShareWrite, kOptionFreeSpaceQuery | 0x21);
    if (status < 0) {
        Crt_SetLastNtError(status);
        if (GetLastError() == kErrorFileNotFound) {
            Crt_SetLastError(kErrorPathNotFound);
        }
        return 0;
    }
    FILE_FS_SIZE_INFORMATION size;
    status = NtQueryVolumeInformationFile(file, &ioStatus, &size, sizeof(size), kSizeInformation);
    NtClose(file);
    if (!ReportStatus(status)) {
        return 0;
    }
    const uint32_t unitSize = size.SectorsPerAllocationUnit * size.BytesPerSector;
    const uint64_t free = (uint64_t)size.AvailableAllocationUnits * unitSize;
    if (freeForCaller != NULL) {
        *freeForCaller = free;
    }
    if (total != NULL) {
        *total = (uint64_t)size.TotalAllocationUnits * unitSize;
    }
    if (totalFree != NULL) {
        *totalFree = free;
    }
    return 1;
}
