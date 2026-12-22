/**
 * kernel_file.h - the file functions of the Xbox 360 kernel on the host
 * Rockstar Presents Table Tennis
 *
 * Paths start with a drive. The host knows two:
 *
 *   game:   the folder in the environment variable TT_GAME_PATH, else "."
 *   cache:  the folder in TT_CACHE_PATH, else "cache"
 *
 * Case does not matter, and '/' is as good as '\'. All transfers finish before
 * the call returns, also those that ask for an event.
 */

#pragma once

#include "xam/kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

#define STATUS_NO_MORE_FILES         0x80000006
#define STATUS_UNSUCCESSFUL          0xC0000001
#define STATUS_NO_SUCH_FILE          0xC000000F
#define STATUS_INVALID_DEVICE_REQUEST 0xC0000010
#define STATUS_END_OF_FILE           0xC0000011
#define STATUS_ACCESS_DENIED         0xC0000022
#define STATUS_OBJECT_NAME_NOT_FOUND 0xC0000034
#define STATUS_OBJECT_NAME_COLLISION 0xC0000035
#define STATUS_OBJECT_PATH_NOT_FOUND 0xC000003A
#define STATUS_DISK_FULL             0xC000007F
#define STATUS_FILE_IS_A_DIRECTORY   0xC00000BA

typedef struct _OBJECT_ATTRIBUTES {
    HANDLE RootDirectory;           /* +0x00  -3: the name starts with a drive */
    const ANSI_STRING* ObjectName;  /* +0x04 */
    uint32_t Attributes;            /* +0x08  0x40: ignore case */
} OBJECT_ATTRIBUTES;

typedef struct _IO_STATUS_BLOCK {
    NTSTATUS Status;                /* +0x00 */
    uint32_t Information;           /* +0x04  bytes moved, or what an open did */
} IO_STATUS_BLOCK;

/** What NtCreateFile does if the file exists or not, and what it has done. */
enum { FILE_SUPERSEDE, FILE_OPEN, FILE_CREATE, FILE_OPEN_IF, FILE_OVERWRITE, FILE_OVERWRITE_IF };
enum { FILE_SUPERSEDED, FILE_OPENED, FILE_CREATED, FILE_OVERWRITTEN, FILE_EXISTS };

enum {
    FILE_DIRECTORY_FILE     = 0x01,     /* CreateOptions */
    FILE_NON_DIRECTORY_FILE = 0x40
};

enum {
    kFileBasicInformation       = 4,
    kFileRenameInformation      = 10,
    kFileDispositionInformation = 13,   /* uint8_t: delete the file when it is closed */
    kFilePositionInformation    = 14,   /* int64_t */
    kFileAllocationInformation  = 19,   /* int64_t */
    kFileEndOfFileInformation   = 20,   /* int64_t */
    kFileNetworkOpenInformation = 34
};

/** Times count 100 ns since 1601. A time or attributes of 0 mean no change. */
typedef struct _FILE_BASIC_INFORMATION {
    int64_t CreationTime;           /* +0x00 */
    int64_t LastAccessTime;         /* +0x08 */
    int64_t LastWriteTime;          /* +0x10 */
    int64_t ChangeTime;             /* +0x18 */
    uint32_t FileAttributes;        /* +0x20 */
} FILE_BASIC_INFORMATION;

typedef struct _FILE_NETWORK_OPEN_INFORMATION {
    int64_t CreationTime;           /* +0x00 */
    int64_t LastAccessTime;         /* +0x08 */
    int64_t LastWriteTime;          /* +0x10 */
    int64_t ChangeTime;             /* +0x18 */
    int64_t AllocationSize;         /* +0x20 */
    int64_t EndOfFile;              /* +0x28 */
    uint32_t FileAttributes;        /* +0x30 */
} FILE_NETWORK_OPEN_INFORMATION;

typedef struct _FILE_RENAME_INFORMATION {
    uint8_t ReplaceIfExists;        /* +0x00 */
    HANDLE RootDirectory;           /* +0x04 */
    ANSI_STRING FileName;           /* +0x08 */
} FILE_RENAME_INFORMATION;

typedef struct _FILE_DIRECTORY_INFORMATION {
    uint32_t NextEntryOffset;       /* +0x00 */
    uint32_t FileIndex;             /* +0x04 */
    int64_t CreationTime;           /* +0x08 */
    int64_t LastAccessTime;         /* +0x10 */
    int64_t LastWriteTime;          /* +0x18 */
    int64_t ChangeTime;             /* +0x20 */
    int64_t EndOfFile;              /* +0x28 */
    int64_t AllocationSize;         /* +0x30 */
    uint32_t FileAttributes;        /* +0x38 */
    uint32_t FileNameLength;        /* +0x3C */
    char FileName[1];               /* +0x40  not terminated */
} FILE_DIRECTORY_INFORMATION;

NTSTATUS NtCreateFile(HANDLE* FileHandle, uint32_t DesiredAccess,
                      const OBJECT_ATTRIBUTES* ObjectAttributes, IO_STATUS_BLOCK* IoStatusBlock,
                      const LARGE_INTEGER* AllocationSize, uint32_t FileAttributes,
                      uint32_t ShareAccess, uint32_t CreateDisposition,
                      uint32_t CreateOptions);                         /* @ 0x825866FC */
NTSTATUS NtOpenFile(HANDLE* FileHandle, uint32_t DesiredAccess,
                    const OBJECT_ATTRIBUTES* ObjectAttributes, IO_STATUS_BLOCK* IoStatusBlock,
                    uint32_t ShareAccess, uint32_t OpenOptions);       /* @ 0x82585E2C */

/* ByteOffset NULL reads or writes at the position of the file and moves it. */
NTSTATUS NtReadFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                    IO_STATUS_BLOCK* IoStatusBlock, void* Buffer, uint32_t Length,
                    const LARGE_INTEGER* ByteOffset);                  /* @ 0x825866EC */
NTSTATUS NtWriteFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                     IO_STATUS_BLOCK* IoStatusBlock, const void* Buffer, uint32_t Length,
                     const LARGE_INTEGER* ByteOffset);                 /* @ 0x825866DC */
NTSTATUS NtFlushBuffersFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock); /* @ 0x8258670C */

NTSTATUS NtQueryInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                                void* FileInformation, uint32_t Length,
                                uint32_t FileInformationClass);        /* @ 0x8258671C */
NTSTATUS NtSetInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                              const void* FileInformation, uint32_t Length,
                              uint32_t FileInformationClass);          /* @ 0x82585DEC */
NTSTATUS NtQueryFullAttributesFile(const OBJECT_ATTRIBUTES* ObjectAttributes,
                                   FILE_NETWORK_OPEN_INFORMATION* Attributes); /* @ 0x8258672C */
/**
 * Returns one entry for each call. The first call sets the pattern (NULL: all),
 * which may contain '*' and '?'. @ 0x8258673C
 */
NTSTATUS NtQueryDirectoryFile(HANDLE FileHandle, HANDLE Event, void* ApcRoutine, void* ApcContext,
                              IO_STATUS_BLOCK* IoStatusBlock,
                              FILE_DIRECTORY_INFORMATION* FileInformation, uint32_t Length,
                              const ANSI_STRING* FileName, uint32_t RestartScan);

/** Volume information of class 3. */
typedef struct _FILE_FS_SIZE_INFORMATION {
    int64_t TotalAllocationUnits;       /* +0x00 */
    int64_t AvailableAllocationUnits;   /* +0x08 */
    uint32_t SectorsPerAllocationUnit;  /* +0x10 */
    uint32_t BytesPerSector;            /* +0x14 */
} FILE_FS_SIZE_INFORMATION;

/** Knows FILE_FS_SIZE_INFORMATION only. @ 0x82585E1C */
NTSTATUS NtQueryVolumeInformationFile(HANDLE FileHandle, IO_STATUS_BLOCK* IoStatusBlock,
                                      void* FsInformation, uint32_t Length,
                                      uint32_t FsInformationClass);

#ifdef __cplusplus
}
#endif
