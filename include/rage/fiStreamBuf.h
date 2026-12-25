/**
 * fiStreamBuf.h — buffered files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __cplusplus
namespace rage { struct fiDevice; }     /* see rage/fiDevice.hpp */
using rage::fiDevice;
#else
typedef struct fiDevice fiDevice;
#endif

/** An open file with its buffer (0x1C bytes). There are twelve. The name is from the debug text of Open. */
typedef struct fiStream {
    fiDevice* m_pDevice;            /* +0x00  null: the stream is not in use */
    int32_t m_handle;               /* +0x04  the device's handle for the file */
    uint8_t* m_pBuffer;             /* +0x08 */
    uint32_t m_basePosition;        /* +0x0C  position in the file where the buffer starts */
    int32_t m_cursor;               /* +0x10 */
    int32_t m_bufferedEnd;          /* +0x14  nonzero: bytes read ahead; zero: the cursor counts bytes to write */
    int32_t m_capacity;             /* +0x18 */
} fiStream;

/* All of these return null on failure. */
/** Opens a file on the device that belongs to its name. */
fiStream* fiStream_Open(const char* name, bool isReadOnly);                       /* @ 0x822E3518 */
/** Makes a new file, or empties an old one. */
fiStream* fiStream_Create(const char* name);                                     /* @ 0x822E3650 */
/** Opens a file for reading on a certain device. */
fiStream* fiStream_OpenOnDevice(const char* name, fiDevice* device);             /* @ 0x822E36F0 */
/** Reads a whole file, closes it and returns a stream on the copy in memory. */
fiStream* fiStream_LoadIntoMemory(fiStream* stream);                          /* @ 0x822E3EB8 */

/** Functions that are asked before a file is opened, or told that one was made. */
typedef bool (*fiStreamOpenCallback)(const char* name, bool isReadOnly);
typedef void (*fiStreamCreateCallback)(const char* name);
extern fiStreamOpenCallback g_fiStreamOpenCallback;         /* @ 0x825F5CF0 */
extern fiStreamCreateCallback g_fiStreamCreateCallback;     /* @ 0x825F5CF4 */

/*
 * Preconditions: stream and device are live objects. Cursor, end,
 * capacity and transfer counts are nonnegative and describe valid storage;
 * cursor <= end <= capacity in read mode, cursor <= capacity in write mode.
 * Caller and backing buffers must not overlap. Device reads/writes may return a
 * short nonnegative count or a negative error, but cannot exceed the request.
 * Close invalidates the device and handle; it does not free caller-owned storage.
 */
int32_t fiStream_Read(fiStream* stream, void* destination, int32_t count);     /* @ 0x822E3828 */
int32_t fiStream_Write(fiStream* stream, const void* source, int32_t count);  /* @ 0x822E39B0 */
int32_t fiStream_Flush(fiStream* stream);                                    /* @ 0x822E3BA8 */
int32_t fiStream_Close(fiStream* stream);                                    /* @ 0x822E3B38 */
/* Single-byte paths. Reads return 0..255 or -1. A buffered write returns a
 * sign-extended byte; the fallback returns 0..255 or -1. Thus a fast 0xFF write
 * can return -1 after a successful store. This preserves the original contract. */
int32_t fiStream_ReadByte(fiStream* stream);                    /* @ 0x822E3308 */
int32_t fiStream_WriteByte(fiStream* stream, int32_t value);     /* @ 0x822E51F0 */

/* Arrays of little-endian numbers; `values` are in the order of this machine.
 * The results count values, not bytes. */
int32_t fiStream_ReadShorts(fiStream* stream, uint16_t* values, int32_t count);         /* @ 0x822E3C68 */
int32_t fiStream_ReadInts(fiStream* stream, uint32_t* values, int32_t count);          /* @ 0x822E3CD8 */
int32_t fiStream_WriteShorts(fiStream* stream, const uint16_t* values, int32_t count);  /* @ 0x822E3D50 */
int32_t fiStream_WriteInts(fiStream* stream, const uint32_t* values, int32_t count);   /* @ 0x822E3DC0 */

/** printf into the file; at most 1024 characters. */
void fiStream_Printf(fiStream* stream, const char* format, ...);             /* @ 0x822E3E40 */

/* Historical Reset name: the original operation seeks to an absolute position. */
int32_t fiStream_Reset(fiStream* stream, int32_t position);                  /* @ 0x822E3AC8 */

#ifdef __cplusplus
}
#endif
