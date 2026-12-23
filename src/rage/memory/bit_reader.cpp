/**
 * bit_reader.cpp — refilling the 64-bit accumulator of a bit reader
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The next bits to read are the top bits of the accumulator. m_bitCount is 16
 * below the number of valid bits, so a negative count means that fewer than
 * 16 are left. The end-of-block cases are BitReader_RefillAtEnd in rage_memory.cpp
 * and BitReader_FetchBlock in at_types.cpp.
 */

#include <cstdint>

extern int BitReader_RefillAtEnd(void* pBitStream);  // @ 0x824D2688 (was atSingleton_2688)

namespace {

struct BitReader {
    uint64_t m_accumulator;  // +0x00
    int32_t m_bitCount;      // +0x08
    uint32_t m_read;         // +0x0C — next byte
    uint32_t m_last;         // +0x10 — last byte of the block
    int32_t m_error;         // +0x14
    int32_t m_mode;          // +0x18
};
static_assert(sizeof(BitReader) == 0x20, "BitReader size mismatch");

/** 64-bit shift left as sld does it: 64 to 127 give zero. */
uint64_t ShiftLeft(uint64_t value, uint32_t amount) {
    amount &= 0x7F;
    return amount < 64 ? value << amount : 0;
}

}  // namespace

/**
 * BitReader_Refill @ 0x824D2748 (was atSingleton_2748_gen) | size: 0xD0
 *
 * Adds the next six bytes to the accumulator, or fewer near the end of the
 * block.
 */
void BitReader_Refill(void* pBitStream) {
    auto* reader = static_cast<BitReader*>(pBitStream);
    while (reader->m_read >= reader->m_last - 4) {
        if (BitReader_RefillAtEnd(reader) != 1) {
            return;
        }
    }

    const auto* bytes = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(reader->m_read));
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) {
        bits = (bits << 8) + bytes[i];
    }
    reader->m_read += 6;
    reader->m_accumulator += ShiftLeft(bits, static_cast<uint32_t>(-reader->m_bitCount));
    reader->m_bitCount += 48;
}

/**
 * BitReader_SkipBits @ 0x824D2818 (was atSingleton_2818_2h) | size: 0x170
 *
 * Drops `count` bits and refills the accumulator if too few are left. The
 * original has the refill inlined.
 */
void BitReader_SkipBits(void* pBitStream, uint32_t count) {
    auto* reader = static_cast<BitReader*>(pBitStream);
    reader->m_accumulator = ShiftLeft(reader->m_accumulator, count);
    reader->m_bitCount -= static_cast<int32_t>(count);
    if (reader->m_bitCount < 0) {
        BitReader_Refill(reader);
    }
}

/**
 * atSingleton_4000_w @ 0x824D4000 | size: 0x198
 *
 * Decodes the top bit of the first word of `count` 20-byte records. An odd
 * first record takes one bit. The rest are read in pairs: 0 = both clear,
 * 11 = both set, 101 = second only, 100 = first only.
 */
void atSingleton_4000_w(uint8_t* records, int32_t count, void* pBitStream) {
    constexpr int RECORD_SIZE = 20;
    auto* reader = static_cast<BitReader*>(pBitStream);

    const auto readBit = [reader]() {
        const bool bit = (reader->m_accumulator >> 63) != 0;
        reader->m_accumulator <<= 1;
        if (--reader->m_bitCount < 0) {
            BitReader_Refill(reader);
        }
        return bit;
    };
    const auto writeFlag = [](uint8_t* record, bool flag) {
        auto& word = *reinterpret_cast<uint32_t*>(record);
        word = (word & 0x7FFFFFFF) | (flag ? 0x80000000 : 0);
    };

    int32_t index = count & 1;
    if (index != 0) {
        writeFlag(records, readBit());
        records += RECORD_SIZE;
    }
    for (; index < count; index += 2) {
        bool first = false;
        bool second = false;
        if (readBit()) {
            if (readBit()) {
                first = true;
                second = true;
            } else {
                second = readBit();
                first = !second;
            }
        }
        writeFlag(records, first);
        writeFlag(records + RECORD_SIZE, second);
        records += RECORD_SIZE * 2;
    }
}
