/**
 * buffer.hpp - results that consist of several parts in one piece of memory of the game
 * Rockstar Presents Table Tennis
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace xlive {

/** Gives out the memory from the start. The caller has made sure that there is enough. */
class Buffer {
public:
    Buffer(void* memory, size_t size) : m_position(static_cast<uint8_t*>(memory)), m_end(m_position + size) {}

    /** Cleared. */
    template <class Type>
    Type* Add(size_t count) {
        const uintptr_t start = (reinterpret_cast<uintptr_t>(m_position) + alignof(Type) - 1) / alignof(Type) * alignof(Type);
        auto* const pResult = reinterpret_cast<uint8_t*>(start);
        if (pResult > m_end || static_cast<size_t>(m_end - pResult) < count * sizeof(Type)) {
            __builtin_trap();
        }
        m_position = pResult + count * sizeof(Type);
        std::memset(static_cast<void*>(pResult), 0, count * sizeof(Type));
        return reinterpret_cast<Type*>(pResult);
    }

private:
    uint8_t* m_position;
    uint8_t* m_end;
};

}  // namespace xlive
