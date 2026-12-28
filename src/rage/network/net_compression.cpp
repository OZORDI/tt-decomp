/**
 * net_compression.cpp — compression of the packets
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/net_compression.hpp"

namespace rage {

namespace {

constexpr int kLengthSize = 3;        // of the number at the beginning
constexpr int kMinRepetition = 3;
constexpr int kMaxRepetition = 0x12;
constexpr uint32_t kWindowSize = 0x1000;
constexpr uint32_t kAllFlags = 0x100;   // bit that is set when there are eight flags

/** The last kWindowSize positions, in lists by their byte. */
class History {
public:
    static constexpr int kNone = -1;

    struct Position {
        uint16_t m_following;    // +0x00  the two bytes behind the one of the list
        int16_t m_next;          // +0x02  index
        const uint8_t* m_data;   // +0x04
    };

    int GetFirst(uint8_t byte) const { return m_lists[byte].m_first; }
    const Position& Get(int index) const { return m_positions[index]; }

    void Append(uint8_t byte, uint16_t following, const uint8_t* data) {
        List& list = m_lists[byte];
        if (list.m_first == kNone) {
            list.m_first = m_nextIndex;
        } else {
            m_positions[list.m_last].m_next = static_cast<int16_t>(m_nextIndex);
        }
        list.m_last = m_nextIndex;
        m_positions[m_nextIndex] = {following, kNone, data};
        m_nextIndex = (m_nextIndex + 1) % static_cast<int>(kWindowSize);
    }
    void RemoveFirst(uint8_t byte) { m_lists[byte].m_first = m_positions[m_lists[byte].m_first].m_next; }

private:
    struct List {
        int32_t m_first = kNone;
        int32_t m_last = kNone;
    };

    List m_lists[0x100];
    Position m_positions[kWindowSize];
    int m_nextIndex = 0;
};

} // namespace

uint32_t netCompress(uint8_t* target, const uint8_t* source, uint32_t size) {
    if (size == 0) {
        return 0;
    }
    History history;
    uint8_t* flagsTarget = target + kLengthSize;
    uint8_t* output = flagsTarget + 1;
    uint32_t flags = 1;

    uint8_t byte = source[0];
    // The original reads these two even if there are not as many bytes.
    uint32_t following = source[1] | source[2] << 8;
    uint32_t position = 0;
    do {
        // Look for the longest repetition.
        int length = 1;
        uint32_t start = 0;
        if (position < size - 2) {
            for (int i = history.GetFirst(byte); i != History::kNone; i = history.Get(i).m_next) {
                const History::Position& candidate = history.Get(i);
                if (candidate.m_following != following) {
                    continue;
                }
                int count = kMinRepetition;
                while (position + count < size && count < kMaxRepetition &&
                       source[position + count] == candidate.m_data[count]) {
                    ++count;
                }
                if (count > length) {
                    length = count;
                    start = static_cast<uint32_t>(candidate.m_data - source);
                }
            }
        }

        flags <<= 1;
        if (length != 1) {
            const uint32_t distance = position - start - 1;
            *output++ = static_cast<uint8_t>((length - kMinRepetition) | distance << 4);
            *output++ = static_cast<uint8_t>(distance >> 4);
        } else {
            *output++ = byte;
            flags |= 1;
        }
        if ((flags & kAllFlags) != 0) {
            *flagsTarget = static_cast<uint8_t>(flags);
            flags = 1;
            flagsTarget = output++;
        }

        for (; length != 0; --length) {
            if (position >= kWindowSize) {
                history.RemoveFirst(source[position - kWindowSize]);
            }
            history.Append(byte, static_cast<uint16_t>(following), source + position);
            byte = static_cast<uint8_t>(following);
            following >>= 8;
            ++position;
            if (position + 2 < size) {
                following |= static_cast<uint32_t>(source[position + 2]) << 8;
            }
        }
    } while (position < size);

    while ((flags & kAllFlags) == 0) {
        flags <<= 1;
    }
    *flagsTarget = static_cast<uint8_t>(flags);

    const auto length = static_cast<uint32_t>(output - target - kLengthSize);
    target[0] = static_cast<uint8_t>(length);
    target[1] = static_cast<uint8_t>(length >> 8);
    target[2] = static_cast<uint8_t>(length >> 16);
    return length + kLengthSize;
}

uint32_t netDecompress(uint8_t* target, const uint8_t* source) {
    uint32_t remaining = source[0] | source[1] << 8 | source[2] << 16;
    source += kLengthSize;
    uint8_t* output = target;
    do {
        uint8_t flags = *source++;
        --remaining;
        for (int i = 0; i < 8 && remaining != 0; ++i) {
            if ((flags & 0x80) != 0) {
                *output++ = *source++;
                --remaining;
            } else {
                const int count = (source[0] & 0x0F) + kMinRepetition;
                const uint32_t distance = (source[1] << 4 | source[0] >> 4) + 1;
                source += 2;
                remaining -= 2;
                for (int j = 0; j < count; ++j, ++output) {
                    *output = *(output - distance);
                }
            }
            flags = static_cast<uint8_t>(flags << 1);
        }
    } while (remaining != 0);
    return static_cast<uint32_t>(output - target);
}

#if !TT_PLATFORM_XBOX360
bool netCanDecompress(const uint8_t* source, uint32_t size, uint32_t room) {
    if (size <= kLengthSize) {
        return false;
    }
    uint32_t remaining = source[0] | source[1] << 8 | source[2] << 16;
    if (remaining == 0 || remaining > size - kLengthSize) {
        return false;
    }
    source += kLengthSize;
    uint32_t written = 0;
    while (remaining != 0) {
        uint32_t flags = *source++;
        --remaining;
        for (int i = 0; i < 8 && remaining != 0; ++i, flags <<= 1) {
            const uint32_t tokenSize = (flags & 0x80) != 0 ? 1 : 2;
            if (tokenSize > remaining) {
                return false;
            }
            if (tokenSize == 2 && static_cast<uint32_t>(source[1] << 4 | source[0] >> 4) >= written) {
                return false;               // repeats what is before the beginning
            }
            written += tokenSize == 1 ? 1 : (source[0] & 0x0F) + kMinRepetition;
            if (written > room) {
                return false;
            }
            source += tokenSize;
            remaining -= tokenSize;
        }
    }
    return true;
}
#endif

} // namespace rage
