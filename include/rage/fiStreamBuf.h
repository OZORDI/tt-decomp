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

typedef struct fiDevice fiDevice;       /* a C++ class, see rage/fiDevice.hpp */

/** An open file with its buffer (0x1C bytes). There are twelve. */
typedef struct fiStreamBuf {
    fiDevice* m_pDevice;            /* +0x00  null: the stream is not in use */
    int32_t m_handle;               /* +0x04  the device's handle for the file */
    uint8_t* m_pBuffer;             /* +0x08 */
    uint32_t m_basePosition;        /* +0x0C  position in the file where the buffer starts */
    int32_t m_cursor;               /* +0x10 */
    int32_t m_bufferedEnd;          /* +0x14  nonzero: bytes read ahead; zero: the cursor counts bytes to write */
    int32_t m_capacity;             /* +0x18 */
} fiStreamBuf;

/* All of these return null on failure. */
/** Opens a file on the device that belongs to its name. */
fiStreamBuf* fiStream_Open(const char* name, bool isReadOnly);                       /* @ 0x822E3518 */
/** Makes a new file, or empties an old one. */
fiStreamBuf* fiStream_Create(const char* name);                                     /* @ 0x822E3650 */
/** Opens a file for reading on a certain device. */
fiStreamBuf* fiStream_OpenOnDevice(const char* name, fiDevice* device);             /* @ 0x822E36F0 */
/** Reads a whole file, closes it and returns a stream on the copy in memory. */
fiStreamBuf* fiStream_LoadIntoMemory(fiStreamBuf* stream);                          /* @ 0x822E3EB8 */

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
int32_t fiStreamBuf_Read(fiStreamBuf* stream, void* destination, int32_t count);     /* @ 0x822E3828 */
int32_t fiStreamBuf_Write(fiStreamBuf* stream, const void* source, int32_t count);  /* @ 0x822E39B0 */
int32_t fiStreamBuf_Flush(fiStreamBuf* stream);                                    /* @ 0x822E3BA8 */
int32_t fiStreamBuf_Close(fiStreamBuf* stream);                                    /* @ 0x822E3B38 */

/* Single-byte paths. Reads return 0..255 or -1. A buffered write returns a
 * sign-extended byte; the fallback returns 0..255 or -1. Thus a fast 0xFF write
 * can return -1 after a successful store. This preserves the original contract. */
int32_t fiStreamBuf_ReadByte(fiStreamBuf* stream);                    /* @ 0x822E3308 */
int32_t fiStreamBuf_WriteByte(fiStreamBuf* stream, int32_t value);     /* @ 0x822E51F0 */

/* Arrays of little-endian numbers; `values` are in the order of this machine.
 * The results count values, not bytes. */
int32_t fiStreamBuf_ReadShorts(fiStreamBuf* stream, uint16_t* values, int32_t count);         /* @ 0x822E3C68 */
int32_t fiStreamBuf_ReadInts(fiStreamBuf* stream, uint32_t* values, int32_t count);          /* @ 0x822E3CD8 */
int32_t fiStreamBuf_WriteShorts(fiStreamBuf* stream, const uint16_t* values, int32_t count);  /* @ 0x822E3D50 */
int32_t fiStreamBuf_WriteInts(fiStreamBuf* stream, const uint32_t* values, int32_t count);   /* @ 0x822E3DC0 */

/** printf into the file; at most 1024 characters. */
void fiStreamBuf_Printf(fiStreamBuf* stream, const char* format, ...);             /* @ 0x822E3E40 */

/* Existing parser names are forwarding interfaces, not extra implementations. */
int32_t fiAsciiTokenizer_51F0(void* stream, int32_t value);
void fiAsciiTokenizer_WriteChar(void* stream, int32_t value);

/* Historical Reset name: the original operation seeks to an absolute position. */
int32_t fiStreamBuf_Reset(fiStreamBuf* stream, int32_t position);                  /* @ 0x822E3AC8 */

/* Existing void-returning callers retain their ABI; count must fit a nonnegative int32_t. */
void fiStreamBuf_Read_stub(void* stream, void* destination, uint32_t count);
void fiStreamBuf_Close_stub(void* stream);

#ifdef __cplusplus
}
#endif
