/**
 * fiStreamBuf.h — Shared native buffered-file interface.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These are HOST objects, not PPC32 memory overlays. Original stream fields are
 * device address +0x00, handle +0x04, buffer address +0x08, base position +0x0C,
 * cursor +0x10, buffered end +0x14, capacity +0x18 (0x1C bytes in the guest).
 * Native pointers have the host width. A guest device/vtable must be translated
 * by an adapter before it can be used here; this interface performs no mapping.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fiStreamDevice fiStreamDevice;
typedef struct fiStreamBuf fiStreamBuf;

/** Native dispatch for the device operations observed in the stream routines. */
typedef struct fiStreamDeviceDispatch {
    void (*m_reservedLifecycle[3])(void);
    int32_t (*m_read)(fiStreamDevice* device, uint32_t handle, void* destination, int32_t count);
    int32_t (*m_write)(fiStreamDevice* device, uint32_t handle, const void* source, int32_t count);
    int32_t (*m_seek)(fiStreamDevice* device, uint32_t handle, int32_t offset, int32_t origin);
    void (*m_close)(fiStreamDevice* device, uint32_t handle);
    int32_t (*m_getSize)(fiStreamDevice* device, uint32_t handle);
    int32_t (*m_flush)(fiStreamDevice* device, uint32_t handle);
    void (*m_reservedSlots9To12[4])(void);
    int64_t (*m_getFileTime)(fiStreamDevice* device, const char* path);
} fiStreamDeviceDispatch;

struct fiStreamDevice {
    const fiStreamDeviceDispatch* m_pDispatch;
};

struct fiStreamBuf {
    fiStreamDevice* m_pDevice;
    uint32_t m_handle;             /* Device handle, not open-mode flags. */
    uint8_t* m_pBuffer;
    uint32_t m_basePosition;       /* Original 32-bit position word; wraps on addition. */
    int32_t m_cursor;
    int32_t m_bufferedEnd;         /* Nonzero: read window; zero: cursor counts pending writes. */
    int32_t m_capacity;
};

/*
 * Preconditions: stream/device/dispatch are live native objects. Cursor, end,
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
/* Little-endian values, swapped after reading. Return the number of complete values. */
int32_t fiStreamBuf_ReadShorts(fiStreamBuf* stream, uint16_t* values, int32_t count);  /* @ 0x822E3C68 */
int32_t fiStreamBuf_ReadInts(fiStreamBuf* stream, uint32_t* values, int32_t count);    /* @ 0x822E3CD8 */

/* Single-byte paths. Reads return 0..255 or -1. A buffered write returns a
 * sign-extended byte; the fallback returns 0..255 or -1. Thus a fast 0xFF write
 * can return -1 after a successful store. This preserves the original contract. */
int32_t fiStreamBuf_ReadByte(fiStreamBuf* stream);                    /* @ 0x822E3308 */
int32_t fiStreamBuf_WriteByte(fiStreamBuf* stream, int32_t value);     /* @ 0x822E51F0 */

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
