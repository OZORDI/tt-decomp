/**
 * big_endian.hpp — numbers in files with the byte order of the console
 * Rockstar Presents Table Tennis
 *
 * The sound banks are used as they are. BigEndian<T> is a T in such a file: it is converted when it is read or written.
 * On the console it is T itself. The address of one is not a T*, so that nobody reads it past the conversion.
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360 || defined(__BIG_ENDIAN__)

template <typename T>
using BigEndian = T;

#else

#pragma pack(push, 1)
template <typename T>
struct BigEndian {
    uint8_t m_bytes[sizeof(T)];

    operator T() const {
        uint8_t bytes[sizeof(T)];
        for (uint32_t i = 0; i < sizeof(T); ++i) {
            bytes[i] = m_bytes[sizeof(T) - 1 - i];
        }
        T value;
        std::memcpy(&value, bytes, sizeof(value));
        return value;
    }
    BigEndian& operator=(T value) {
        uint8_t bytes[sizeof(T)];
        std::memcpy(bytes, &value, sizeof(value));
        for (uint32_t i = 0; i < sizeof(T); ++i) {
            m_bytes[i] = bytes[sizeof(T) - 1 - i];
        }
        return *this;
    }
};
#pragma pack(pop)

#endif

/** A big-endian number at any address. */
template <typename T>
__attribute__((always_inline)) inline T ReadBigEndian(const void* data) {
    return *static_cast<const BigEndian<T>*>(data);
}
