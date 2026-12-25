/**
 * fiStream.cpp — opening buffered files, and numbers in files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdio>
#include <cstring>

#include "../memory/alternate_allocator.hpp"
#include "rage/critical_section.hpp"
#include "rage/debug_log.h"
#include "rage/endian.hpp"
#include "rage/fiDevice.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/sys_param.hpp"

fiStreamOpenCallback g_fiStreamOpenCallback;        // @ 0x825F5CF0
fiStreamCreateCallback g_fiStreamCreateCallback;    // @ 0x825F5CF4
fiStreamBuf* g_fiStreamLog;                         // @ 0x825F5CF8  nothing sets it

namespace {

const int kStreamCount = 12;
const int kBufferSize = 0x1000;

fiStreamBuf s_streams[kStreamCount];                // @ 0x825F5D00
uint8_t s_buffers[kStreamCount][kBufferSize];       // @ 0x825F5E50
int32_t s_lastStreamUsed = -1;                      // @ 0x825C4818  the highest index so far

sysParam s_missingFilesAreFatal("missingfilesarefatal");    // @ 0x825D06B0

/** @ 0x822E3378 | size: 0x148 */
fiStreamBuf* AllocateStream(const char* /*name*/, int32_t handle, fiDevice* device) {
    static CriticalSection s_section;               // @ 0x8271B210
    CriticalSectionLock lock(s_section);

    for (int i = 0; i < kStreamCount; ++i) {
        fiStreamBuf& stream = s_streams[i];
        if (stream.m_pDevice == nullptr) {
            stream.m_pDevice = device;
            stream.m_handle = handle;
            stream.m_pBuffer = s_buffers[i];
            stream.m_basePosition = 0;
            stream.m_cursor = 0;
            stream.m_bufferedEnd = 0;
            stream.m_capacity = kBufferSize;
            if (i > s_lastStreamUsed) {
                s_lastStreamUsed = i;
            }
            return &stream;
        }
    }
    rage_DebugLog("Out of file handles.");
    return nullptr;
}

/** @ 0x822E34C0 | size: 0x58 — always returns null. */
fiStreamBuf* ReportMissingFile(const char* name) {
    if (s_missingFilesAreFatal.IsSet()) {
        rage_DebugLog("Missing filename: %s", name);
    }
    return nullptr;
}

/** Notes an opened file in the log. The original calls the empty function also without a log. */
void LogOpen(const char* name, bool isReadOnly, int32_t handle) {
    if (g_fiStreamLog != nullptr) {
        rage_DebugLog("fiStream::Open(%s,%d) %s", name, isReadOnly,
                      handle != fiDevice::kInvalidHandle ? "ok" : "failed");
    }
}

/** True if the callback does not want an opened file, which is closed then. */
bool IsRefused(const char* name, bool isReadOnly, fiDevice* device, int32_t handle) {
    if (handle == fiDevice::kInvalidHandle || g_fiStreamOpenCallback == nullptr
        || g_fiStreamOpenCallback(name, isReadOnly)) {
        return false;
    }
    device->Close(handle);
    return true;
}

} // namespace

/** fiStream_Open @ 0x822E3518 | size: 0x138 */
extern "C" fiStreamBuf* fiStream_Open(const char* name, bool isReadOnly) {
    fiDevice* const device = fiDevice::GetDevice(name, isReadOnly);
    if (device == nullptr) {
        return ReportMissingFile(name);
    }
    const int32_t handle = device->Open(name, isReadOnly);
    LogOpen(name, isReadOnly, handle);
    if (IsRefused(name, isReadOnly, device, handle) || handle == fiDevice::kInvalidHandle) {
        return ReportMissingFile(name);
    }
    return AllocateStream(name, handle, device);
}

/** fiStream_Create @ 0x822E3650 | size: 0xA0 */
extern "C" fiStreamBuf* fiStream_Create(const char* name) {
    fiDevice* const device = fiDevice::GetDevice(name, false);
    if (device == nullptr) {
        return nullptr;
    }
    const int32_t handle = device->Create(name);
    if (g_fiStreamCreateCallback != nullptr) {
        g_fiStreamCreateCallback(name);
    }
    return handle != fiDevice::kInvalidHandle ? AllocateStream(name, handle, device) : nullptr;
}

/** fiStream_OpenOnDevice @ 0x822E36F0 | size: 0x138 */
extern "C" fiStreamBuf* fiStream_OpenOnDevice(const char* name, fiDevice* device) {
    const int32_t handle = device->Open(name, true);
    LogOpen(name, true, handle);
    if (IsRefused(name, true, device, handle)) {
        return ReportMissingFile(name);
    }
    return handle != fiDevice::kInvalidHandle ? AllocateStream(name, handle, device) : nullptr;
}

/** fiStream_LoadIntoMemory @ 0x822E3EB8 | size: 0x110 */
extern "C" fiStreamBuf* fiStream_LoadIntoMemory(fiStreamBuf* stream) {
    if (stream == nullptr) {
        return nullptr;
    }
    const int32_t size = stream->m_pDevice->Size(stream->m_handle);
    uint8_t* data;
    {
        AlternateAllocatorScope scope;
        data = new uint8_t[static_cast<uint32_t>(size)];
    }
    fiStreamBuf_Read(stream, data, size);

    char name[0x100];
    snprintf(name, sizeof(name), "memory:$%p,%d,%d:%s", static_cast<void*>(data), size, 1,
             "unavailable");
    fiStreamBuf_Close(stream);
    return fiStream_OpenOnDevice(name, &g_deviceMemory);
}

// ─────────────────────────────────────────────────────────────────────────────
// Little-endian numbers
// ─────────────────────────────────────────────────────────────────────────────

namespace {

template <class T> int32_t ReadValues(fiStreamBuf* stream, T* values, int32_t count) {
    const int32_t valueSize = sizeof(T);
    const int32_t bytesRead = fiStreamBuf_Read(stream, values, count * valueSize);
    const int32_t valuesRead = bytesRead >> (valueSize / 2);        // -1 stays -1
    for (int32_t i = 0; i < valuesRead; ++i) {
        values[i] = SwapLittleEndian(values[i]);
    }
    return valuesRead;
}

template <class T> int32_t WriteValues(fiStreamBuf* stream, const T* values, int32_t count) {
    const int32_t valueSize = sizeof(T);
    int32_t written = 0;
    for (int32_t i = 0; i < count; ++i) {
        const T value = SwapLittleEndian(values[i]);
        written += fiStreamBuf_Write(stream, &value, valueSize) >> (valueSize / 2);
    }
    return written;
}

} // namespace

/** fiStreamBuf_ReadShorts @ 0x822E3C68 | size: 0x6C */
extern "C" int32_t fiStreamBuf_ReadShorts(fiStreamBuf* stream, uint16_t* values, int32_t count) {
    return ReadValues(stream, values, count);
}

/** fiStreamBuf_ReadInts @ 0x822E3CD8 | size: 0x78 */
extern "C" int32_t fiStreamBuf_ReadInts(fiStreamBuf* stream, uint32_t* values, int32_t count) {
    return ReadValues(stream, values, count);
}

/** fiStreamBuf_WriteShorts @ 0x822E3D50 | size: 0x70 */
extern "C" int32_t fiStreamBuf_WriteShorts(fiStreamBuf* stream, const uint16_t* values,
                                           int32_t count) {
    return WriteValues(stream, values, count);
}

/** fiStreamBuf_WriteInts @ 0x822E3DC0 | size: 0x80 */
extern "C" int32_t fiStreamBuf_WriteInts(fiStreamBuf* stream, const uint32_t* values,
                                          int32_t count) {
    return WriteValues(stream, values, count);
}
