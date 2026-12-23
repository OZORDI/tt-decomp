/**
 * at_queue.hpp — a queue of fixed size
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The two positions are those of the last element that was added or removed. */
template <class T, int32_t kCapacity>
class atQueue {
public:
    void Clear() { m_count = m_removed = m_added = 0; }

    bool IsEmpty() const { return m_count == 0; }
    bool IsFull() const { return m_count == kCapacity; }

    /** Does nothing if the queue is full. */
    void Push(const T& value) {
        if (IsFull()) {
            return;
        }
        Advance(m_added);
        m_values[m_added] = value;
        ++m_count;
    }

    /** The one that Pop returns next. */
    const T& Front() const { return m_values[m_removed + 1 == kCapacity ? 0 : m_removed + 1]; }

    /** The queue must not be empty. */
    const T& Pop() {
        --m_count;
        Advance(m_removed);
        return m_values[m_removed];
    }

private:
    static void Advance(int32_t& position) {
        if (++position == kCapacity) {
            position = 0;
        }
    }

    T       m_values[kCapacity];
    int32_t m_added;
    int32_t m_removed;
    int32_t m_count;
};
