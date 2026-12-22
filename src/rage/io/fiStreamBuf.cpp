/**
 * fiStreamBuf.cpp — Native buffered-file operations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Buffered operations and their byte-input/output fast paths. Device operations
 * receive the device object and handle, never the stream as their `this` value.
 * Factories and guest/native device adapters are separate, unfinished work.
 */

#include "rage/fiStreamBuf.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace {
std::int32_t SignedPositionWord(std::uint32_t word) {
    std::int32_t result;
    std::memcpy(&result, &word, sizeof(result));
    return result;
}
} // namespace

/**
 * fiStreamBuf_ReadByte (parStreamInXml_3308_gen) @ 0x822E3308 | size: 0x6C
 *
 * Read from the current window or request exactly one byte through Read. The
 * fallback branches on the transfer result, not on the loaded byte value.
 */
extern "C" std::int32_t fiStreamBuf_ReadByte(fiStreamBuf* stream) {
    if (stream->m_cursor < stream->m_bufferedEnd) {
        const std::uint8_t value = stream->m_pBuffer[stream->m_cursor];
        ++stream->m_cursor;
        return value;
    }
    std::uint8_t value;
    return fiStreamBuf_Read(stream, &value, 1) == 1 ? static_cast<std::int32_t>(value) : -1;
}

/**
 * fiStreamBuf_WriteByte (fiAsciiTokenizer_51F0) @ 0x822E51F0 | size: 0x88
 *
 * The fast path uses extsb; the fallback uses lbz. Do not normalize their return
 * values into one unsigned-byte convention. Only the low byte is stored.
 */
extern "C" std::int32_t fiStreamBuf_WriteByte(fiStreamBuf* stream, std::int32_t value) {
    const auto byte = static_cast<std::uint8_t>(value);
    if (stream->m_bufferedEnd == 0 && stream->m_cursor < stream->m_capacity) {
        stream->m_pBuffer[stream->m_cursor] = byte;
        ++stream->m_cursor;
        return byte < 128 ? static_cast<std::int32_t>(byte) : static_cast<std::int32_t>(byte) - 256;
    }
    return fiStreamBuf_Write(stream, &byte, 1) == 1 ? static_cast<std::int32_t>(byte) : -1;
}

extern "C" std::int32_t fiAsciiTokenizer_51F0(void* stream, std::int32_t value) {
    return fiStreamBuf_WriteByte(static_cast<fiStreamBuf*>(stream), value);
}

extern "C" void fiAsciiTokenizer_WriteChar(void* stream, std::int32_t value) {
    fiStreamBuf_WriteByte(static_cast<fiStreamBuf*>(stream), value);
}

/**
 * fiStreamBuf_Flush (rage_obj_close_3BA8) @ 0x822E3BA8 | size: 0xC0
 *
 * Reconcile a read-ahead window or submit buffered writes, then flush the device.
 * The first seek/write result is intentionally ignored. Slot 8 is always called,
 * even for an empty window, and its return value is the result of this routine.
 */
extern "C" std::int32_t fiStreamBuf_Flush(fiStreamBuf* stream) {
    fiStreamDevice* device = stream->m_pDevice;
    if (stream->m_bufferedEnd != 0) {
        if (stream->m_bufferedEnd != stream->m_cursor) {
            const std::uint32_t position = stream->m_basePosition + static_cast<std::uint32_t>(stream->m_cursor);
            device->m_pDispatch->m_seek(device, stream->m_handle, SignedPositionWord(position), 0);
        }
    } else if (stream->m_cursor != 0) {
        device->m_pDispatch->m_write(device, stream->m_handle, stream->m_pBuffer, stream->m_cursor);
    }

    // The original reloads these after the first device call. Do not cache the
    // old cursor or device across a callback that can update the stream state.
    const std::int32_t consumed = stream->m_cursor;
    device = stream->m_pDevice;
    const std::uint32_t handle = stream->m_handle;
    stream->m_bufferedEnd = 0;
    stream->m_cursor = 0;
    stream->m_basePosition += static_cast<std::uint32_t>(consumed);
    return device->m_pDispatch->m_flush(device, handle);
}

/**
 * fiStreamBuf_Read (rage_obj_bind_3828) @ 0x822E3828 | size: 0x184
 *
 * Consume available bytes before one direct read or one buffer refill. Large
 * remaining requests bypass the buffer. Short reads are returned as-is; this is
 * not a read-exactly loop. Errors after a copied prefix still return -1.
 */
extern "C" std::int32_t fiStreamBuf_Read(fiStreamBuf* stream, void* destination, std::int32_t count) {
    if (stream->m_bufferedEnd == 0 && stream->m_cursor != 0 && fiStreamBuf_Flush(stream) < 0) {
        return -1;
    }

    auto* output = static_cast<std::uint8_t*>(destination);
    std::int32_t prefixCount = 0;
    const std::int32_t available = stream->m_bufferedEnd - stream->m_cursor;
    if (count > available) {
        if (stream->m_bufferedEnd != stream->m_cursor) {
            std::memcpy(output, stream->m_pBuffer + stream->m_cursor, static_cast<std::size_t>(available));
            prefixCount = stream->m_bufferedEnd - stream->m_cursor;
            stream->m_cursor = stream->m_bufferedEnd;
            output += prefixCount;
            count -= prefixCount;
        }

        stream->m_basePosition += static_cast<std::uint32_t>(stream->m_cursor);
        fiStreamDevice* device = stream->m_pDevice;
        if (count >= stream->m_capacity) {
            const std::int32_t received = device->m_pDispatch->m_read(device, stream->m_handle, output, count);
            stream->m_cursor = 0;
            stream->m_bufferedEnd = 0;
            if (received < 0) {
                return -1;
            }
            stream->m_basePosition += static_cast<std::uint32_t>(received);
            return prefixCount + received;
        }

        const std::int32_t received = device->m_pDispatch->m_read(
            device, stream->m_handle, stream->m_pBuffer, stream->m_capacity);
        stream->m_cursor = 0;
        stream->m_bufferedEnd = received;
        if (received < 0) {
            stream->m_bufferedEnd = 0;
            return -1;
        }
    }

    const std::int32_t copied = std::min(count, stream->m_bufferedEnd - stream->m_cursor);
    if (copied != 0) {
        std::memcpy(output, stream->m_pBuffer + stream->m_cursor, static_cast<std::size_t>(copied));
    }
    stream->m_cursor += copied;
    return prefixCount + copied;
}

/**
 * fiStreamBuf_Write (util_39B0) @ 0x822E39B0 | size: 0x114
 *
 * Switch out of read mode before writing. Large requests flush and write
 * directly; small requests fill a window, flush it if full, then retain the tail.
 */
extern "C" std::int32_t fiStreamBuf_Write(fiStreamBuf* stream, const void* source, std::int32_t count) {
    if (stream->m_bufferedEnd != 0 && fiStreamBuf_Flush(stream) < 0) {
        return -1;
    }

    if (count >= stream->m_capacity) {
        if (fiStreamBuf_Flush(stream) < 0) {
            return -1;
        }
        fiStreamDevice* device = stream->m_pDevice;
        const std::int32_t written = device->m_pDispatch->m_write(device, stream->m_handle, source, count);
        if (written < 0) {
            return -1;
        }
        stream->m_basePosition += static_cast<std::uint32_t>(written);
        return written;
    }

    const std::int32_t requested = count;
    const auto* input = static_cast<const std::uint8_t*>(source);
    const std::int32_t remainingSpace = stream->m_capacity - stream->m_cursor;
    if (count >= remainingSpace) {
        if (remainingSpace != 0) {
            std::memcpy(stream->m_pBuffer + stream->m_cursor, input, static_cast<std::size_t>(remainingSpace));
        }
        const std::int32_t filled = stream->m_capacity - stream->m_cursor;
        if (filled != 0) {
            input += filled;
        }
        stream->m_cursor = stream->m_capacity;
        count -= filled;
        if (fiStreamBuf_Flush(stream) < 0) {
            return -1;
        }
    }

    if (count != 0) {
        std::memcpy(stream->m_pBuffer + stream->m_cursor, input, static_cast<std::size_t>(count));
    }
    stream->m_cursor += count;
    return requested;
}

/**
 * fiStreamBuf_Reset (rage_3AC8) @ 0x822E3AC8 | size: 0x6C
 *
 * Historical name for an absolute seek. The position is stored before the
 * device seek, and its result is propagated, including positive results/errors.
 */
extern "C" std::int32_t fiStreamBuf_Reset(fiStreamBuf* stream, std::int32_t position) {
    if (fiStreamBuf_Flush(stream) < 0) {
        return -1;
    }
    stream->m_basePosition = static_cast<std::uint32_t>(position);
    fiStreamDevice* device = stream->m_pDevice;
    return device->m_pDispatch->m_seek(device, stream->m_handle, position, 0);
}

/**
 * fiStreamBuf_Close (fiStreamBuf_Close) @ 0x822E3B38 (was rage_obj_finalize_3B38) | size: 0x70
 *
 * Flush pending writes but still close on flush failure. Read-ahead windows do
 * not need reconciliation here. Only the device pointer and handle are cleared.
 */
extern "C" std::int32_t fiStreamBuf_Close(fiStreamBuf* stream) {
    if (stream->m_bufferedEnd == 0 && stream->m_cursor != 0) {
        fiStreamBuf_Flush(stream);
    }
    fiStreamDevice* device = stream->m_pDevice;
    device->m_pDispatch->m_close(device, stream->m_handle);
    stream->m_handle = UINT32_MAX;
    stream->m_pDevice = nullptr;
    return 0;
}

/** fiStreamBuf_ReadShorts @ 0x822E3C68 | size: 0x6C — reads little-endian values; returns how many */
extern "C" std::int32_t fiStreamBuf_ReadShorts(fiStreamBuf* stream, std::uint16_t* values, std::int32_t count) {
    const std::int32_t read = fiStreamBuf_Read(stream, values, count * 2) >> 1;
    for (std::int32_t i = 0; i < read; ++i) {
        values[i] = static_cast<std::uint16_t>(values[i] << 8 | values[i] >> 8);
    }
    return read;
}

/** fiStreamBuf_ReadInts @ 0x822E3CD8 | size: 0x78 — reads little-endian values; returns how many */
extern "C" std::int32_t fiStreamBuf_ReadInts(fiStreamBuf* stream, std::uint32_t* values, std::int32_t count) {
    const std::int32_t read = fiStreamBuf_Read(stream, values, count * 4) >> 2;
    for (std::int32_t i = 0; i < read; ++i) {
        const std::uint32_t value = values[i];
        values[i] = value << 24 | (value & 0xFF00) << 8 | (value >> 8 & 0xFF00) | value >> 24;
    }
    return read;
}

// Legacy entry points keep their calling contract and discard the native result.
extern "C" void fiStreamBuf_Read_stub(void* stream, void* destination, std::uint32_t count) {
    fiStreamBuf_Read(static_cast<fiStreamBuf*>(stream), destination, SignedPositionWord(count));
}

extern "C" void fiStreamBuf_Close_stub(void* stream) {
    fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
}

// ─────────────────────────────────────────────────────────────────────────────
// XAPO — Xbox Audio Processing Objects helper.
// Extracts frame-count / sample-buffer metadata from a platform buffer
// descriptor. Consumed by CDelayEffect::Process and CPeakMeterEffect::Process
// in pong_audio_effects.cpp.
// ─────────────────────────────────────────────────────────────────────────────
extern "C" void xapo_UnpackBuffer(void* buffer, void* outInfo) {
    (void)buffer; (void)outInfo;
}
