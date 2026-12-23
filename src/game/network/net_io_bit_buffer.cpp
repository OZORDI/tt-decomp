/**
 * net_io_bit_buffer.cpp — bit-packed network message buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See net_io_bit_buffer.hpp for the layout. The fields that messages append
 * on top of these primitives are in net_io_message_fields.cpp.
 */
#include "game/network/net_io_bit_buffer.hpp"

#include <algorithm>
#include <cstring>

namespace rage {

datBitBuffer::Allocator* g_pNetMessageBufferAllocator = nullptr;
datBitBufferDefaultAllocator g_netDefaultBufferAllocator;

namespace {

constexpr int kBitsPerByte = 8;
constexpr int kMaxStringBytes = 16;   // terminator included
constexpr int kMessageMaxBits = 8128;

template <typename T>
T* FromGuest(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

int RoundUpToByte(int bitCount) {
    return (bitCount + 7) & ~7;
}

// Drops one reference, freeing the block when it was the last.
void ReleaseBlock(netBitBuffer& buffer) {
    netBitBufferBlock* block = FromGuest<netBitBufferBlock>(buffer.m_pBlock);
    if (--block->m_refCount == 0) {
        FromGuest<datBitBuffer::Allocator>(buffer.m_pAllocator)->Free(block);
    }
}

// Byte and bit offset of a cursor; null when the cursor is past the limit.
// The original goes on with uninitialised registers in that case, which is
// only reachable with a bit count of zero.
uint8_t* Locate(const netBitBuffer& buffer, uint32_t data, int cursor, int limit, int* bitOffset) {
    if (data == 0 || cursor >= limit) {
        return nullptr;
    }
    const int bit = buffer.m_baseBit + cursor;
    *bitOffset = bit & 7;
    return FromGuest<uint8_t>(data) + (bit >> 3);
}

// Shared body of ReadU32, ReadU16 and ReadU8. The original has one copy of
// this per output width.
template <typename T>
bool ReadUnsignedAs(netBitBuffer& buffer, T* output, int bitCount) {
    if (bitCount < 0 || buffer.m_readBit + bitCount > buffer.m_numBits) {
        return false;
    }
    int bitOffset = 0;
    const uint8_t* source =
        Locate(buffer, buffer.m_pReadData, buffer.m_readBit, buffer.m_numBits, &bitOffset);
    if (source == nullptr) {
        return false;
    }

    T value = static_cast<T>((*source++ << bitOffset) & 0xFF);
    for (int remaining = bitCount - kBitsPerByte; remaining > 0; remaining -= kBitsPerByte) {
        value = static_cast<T>((static_cast<uint32_t>(value) << 8) |
                               (static_cast<uint32_t>(*source++) << bitOffset));
    }
    if (bitOffset != 0) {
        value = static_cast<T>(value | (*source >> (kBitsPerByte - bitOffset)));
    }
    value = static_cast<T>(value >> (RoundUpToByte(bitCount) - bitCount));
    if ((bitCount & 7) != 0 && bitCount < 32) {
        value = static_cast<T>(value & ~(0xFFFFFFFFu << bitCount));
    }

    *output = value;
    buffer.m_readBit += bitCount;
    return true;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Lifetime
// ─────────────────────────────────────────────────────────────────────────────

/**
 * netBitBuffer::InitForMessage @ 0x82238678 | size: 0x74
 *
 * Constructs an empty buffer limited to 1016 bytes, on the shared message
 * allocator.
 */
netBitBuffer* netBitBuffer::InitForMessage() {
    *this = {};
    m_pAllocator = ToGuest(g_pNetMessageBufferAllocator);
    m_maxBits = kMessageMaxBits;
    return this;
}

/**
 * netBitBuffer::InitCopy @ 0x82260128 | size: 0x60 — copy constructor
 */
netBitBuffer* netBitBuffer::InitCopy(const netBitBuffer* other) {
    *this = {};
    m_pAllocator = other->m_pAllocator;
    Assign(other);
    return this;
}

/**
 * netBitBuffer::Assign @ 0x82260188 | size: 0xDC — assignment operator
 *
 * Shares the other buffer's block when both use the same allocator, and
 * copies the bits otherwise. Both cursors are rewound.
 */
netBitBuffer* netBitBuffer::Assign(const netBitBuffer* other) {
    if (this == other) {
        return this;
    }
    Clear();
    if (other->m_numBits == 0) {
        return this;
    }

    if (other->m_pBlock != 0 && m_pAllocator == other->m_pAllocator) {
        m_pReadData = other->m_pReadData;
        m_pWriteData = other->m_pWriteData;
        m_pBlock = other->m_pBlock;
        m_capacityBits = other->m_capacityBits;
        m_numBits = other->m_numBits;
        m_maxBits = other->m_maxBits;
        ++FromGuest<netBitBufferBlock>(m_pBlock)->m_refCount;
    } else {
        m_maxBits = other->m_maxBits != 0 ? other->m_maxBits : other->m_numBits;
        WriteBitRange(FromGuest<uint8_t>(other->m_pReadData), other->m_baseBit, other->m_numBits);
    }
    m_writeBit = 0;
    m_readBit = 0;
    return this;
}

/**
 * netBitBuffer::Clear @ 0x82260268 | size: 0x80
 *
 * Releases the block and resets everything except the allocator.
 */
void netBitBuffer::Clear() {
    if (m_pBlock != 0) {
        ReleaseBlock(*this);
    }
    const uint32_t allocator = m_pAllocator;
    *this = {};
    m_pAllocator = allocator;
}

// ─────────────────────────────────────────────────────────────────────────────
// Size
// ─────────────────────────────────────────────────────────────────────────────

/**
 * netBitBuffer::Truncate @ 0x822602E8 | size: 0xE4
 *
 * Shortens the buffer to numBits; returns false if it is already shorter.
 * A shared block is replaced with a private copy of the bits that remain, and
 * numBits then also becomes the new limit.
 */
bool netBitBuffer::Truncate(int numBits) {
    if (m_numBits < numBits) {
        return false;
    }
    if (m_numBits == numBits) {
        return true;
    }
    if (m_numBits <= 0) {
        return false;
    }

    if (m_pBlock != 0 && FromGuest<netBitBufferBlock>(m_pBlock)->m_refCount > 1) {
        netBitBuffer original;
        original.InitCopy(this);
        Clear();
        m_maxBits = numBits;
        WriteBitRange(FromGuest<uint8_t>(original.m_pReadData), original.m_baseBit, numBits);
        original.Clear();
    } else {
        m_numBits = numBits;
        m_readBit = std::min(m_readBit, numBits);
        m_writeBit = std::min(m_writeBit, numBits);
    }
    return true;
}

/**
 * netBitBuffer::SetNumBits @ 0x822603D0 | size: 0x78
 */
bool netBitBuffer::SetNumBits(int numBits) {
    if (numBits < m_numBits) {
        return Truncate(numBits);
    }
    if (numBits == m_numBits) {
        return true;
    }
    if (numBits > m_capacityBits && !EnsureWritable(numBits)) {
        return false;
    }
    m_numBits = numBits;
    return true;
}

/**
 * netBitBuffer::EnsureWritable @ 0x82260CE8 | size: 0x12C
 *
 * Makes sure the buffer owns an unshared block of at least numBits. Fails if
 * that is over the limit or if the allocation fails. Block sizes are multiples
 * of 64 bytes, including the reference count.
 */
bool netBitBuffer::EnsureWritable(int numBits) {
    if (numBits > m_maxBits) {
        return false;
    }

    netBitBufferBlock* oldBlock = FromGuest<netBitBufferBlock>(m_pBlock);
    int neededBits = numBits;
    if (oldBlock != nullptr && oldBlock->m_refCount > 1) {
        neededBits = std::max(numBits, m_numBits);
    } else if (numBits <= m_capacityBits) {
        return true;
    }
    if (neededBits == 0) {
        return true;
    }

    const uint32_t neededBytes = static_cast<uint32_t>(neededBits + 7) >> 3;
    const uint32_t blockBytes = (neededBytes + sizeof(int32_t) + 63) & ~63u;
    auto* allocator = FromGuest<datBitBuffer::Allocator>(m_pAllocator);
    auto* newBlock = static_cast<netBitBufferBlock*>(allocator->Allocate(blockBytes));
    if (newBlock == nullptr) {
        return false;
    }
    newBlock->m_refCount = 1;
    if (oldBlock != nullptr) {
        std::memcpy(newBlock->m_data, oldBlock->m_data, static_cast<size_t>((m_numBits + 7) >> 3));
        ReleaseBlock(*this);
    }

    m_pBlock = ToGuest(newBlock);
    m_pReadData = ToGuest(newBlock->m_data);
    m_pWriteData = m_pReadData;
    m_capacityBits =
        std::min(static_cast<int>((blockBytes - sizeof(int32_t)) * kBitsPerByte), m_maxBits);
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Writing
// ─────────────────────────────────────────────────────────────────────────────

/**
 * netBitBuffer::WriteUnsigned @ 0x82260448 | size: 0x12C
 *
 * Writes the low bitCount bits of value at the write cursor, leaving the
 * neighbouring bits alone.
 */
bool netBitBuffer::WriteUnsigned(uint32_t value, int bitCount) {
    if (!EnsureWritable(m_writeBit + bitCount)) {
        return false;
    }
    int bitOffset = 0;
    uint8_t* target = Locate(*this, m_pWriteData, m_writeBit, m_maxBits, &bitOffset);
    if (target == nullptr) {
        return false;
    }

    // Left-align the field, then feed it out one byte at a time.
    uint32_t mask = bitCount > 0 ? 0xFFFFFFFFu << (32 - bitCount) : 0;
    uint32_t bits = bitCount > 0 ? value << (32 - bitCount) : 0;
    const int firstBits = kBitsPerByte - bitOffset;
    *target = static_cast<uint8_t>((*target & ~((mask >> 24) >> bitOffset)) |
                                   ((bits >> 24) >> bitOffset));
    ++target;
    mask <<= firstBits;
    bits <<= firstBits;
    for (int remaining = bitCount - firstBits; remaining > 0; remaining -= kBitsPerByte) {
        *target = static_cast<uint8_t>((*target & ~(mask >> 24)) | (bits >> 24));
        ++target;
        mask <<= 8;
        bits <<= 8;
    }

    m_writeBit += bitCount;
    m_numBits = std::max(m_numBits, m_writeBit);
    return true;
}

/**
 * netBitBuffer::WriteSigned @ 0x822605F0 | size: 0x98
 *
 * Sign bit first, then the magnitude in the remaining bits.
 */
bool netBitBuffer::WriteSigned(int32_t value, int bitCount) {
    if (value < 0) {
        return WriteUnsigned(1, 1) && WriteUnsigned(0u - static_cast<uint32_t>(value), bitCount - 1);
    }
    return WriteUnsigned(0, 1) && WriteUnsigned(static_cast<uint32_t>(value), bitCount - 1);
}

/**
 * netBitBuffer::WriteU64 @ 0x82260578 | size: 0x78 — low word first
 */
bool netBitBuffer::WriteU64(uint64_t value) {
    return WriteUnsigned(static_cast<uint32_t>(value), 32) &&
           WriteUnsigned(static_cast<uint32_t>(value >> 32), 32);
}

/**
 * netBitBuffer::WriteBytes @ 0x82260738 | size: 0x18C
 *
 * Returns the number of bytes written, which is less than byteCount when the
 * limit is reached.
 */
int netBitBuffer::WriteBytes(const void* source, int byteCount) {
    if (byteCount == 0 || !EnsureWritable(m_writeBit + byteCount * kBitsPerByte)) {
        return 0;
    }
    int bitOffset = 0;
    uint8_t* target = Locate(*this, m_pWriteData, m_writeBit, m_maxBits, &bitOffset);
    if (target == nullptr) {
        return 0;
    }
    const int roomBytes = (m_maxBits - m_writeBit) >> 3;
    if (byteCount > roomBytes) {
        if (roomBytes <= 0) {
            return 0;
        }
        byteCount = roomBytes;
    }

    if (byteCount > 0 && bitOffset == 0) {
        std::memcpy(target, source, static_cast<size_t>(byteCount));
    } else {
        const auto* input = static_cast<const uint8_t*>(source);
        const int highBits = kBitsPerByte - bitOffset;
        const uint8_t keepHigh = static_cast<uint8_t>(0xFF << highBits);
        const uint8_t keepLow = static_cast<uint8_t>(0xFF >> bitOffset);
        for (int i = 0; i < byteCount; ++i) {
            target[i] = static_cast<uint8_t>((target[i] & keepHigh) | (input[i] >> bitOffset));
            target[i + 1] = static_cast<uint8_t>((target[i + 1] & keepLow) | (input[i] << highBits));
        }
    }

    m_writeBit += byteCount * kBitsPerByte;
    m_numBits = std::max(m_numBits, m_writeBit);
    return byteCount;
}

/**
 * netBitBuffer::WriteString @ 0x82260688 | size: 0xAC
 *
 * Writes at most 15 characters and a terminator. Returns the number of bytes
 * including the terminator, or 0 when not even one byte fits.
 */
int netBitBuffer::WriteString(const char* text) {
    const int roomBytes = (m_maxBits - m_writeBit) >> 3;
    if (roomBytes <= 0) {
        return 0;
    }
    const int maxLength = std::min(roomBytes, kMaxStringBytes) - 1;
    int length = 0;
    while (length < maxLength && text[length] != '\0') {
        ++length;
    }
    if (length != 0) {
        WriteBytes(text, length);
    }
    WriteUnsigned(0, 8);
    return length + 1;
}

/**
 * netBitBuffer::WriteBitRange @ 0x822608C8 | size: 0x124
 *
 * Copies bitCount bits starting at bit sourceBit of source. Returns the number
 * of bits accepted.
 */
int netBitBuffer::WriteBitRange(const void* source, int sourceBit, int bitCount) {
    const int roomBits = m_maxBits != 0 ? m_maxBits - m_writeBit : 0;
    if (bitCount > roomBits) {
        if (roomBits <= 0) {
            return 0;
        }
        bitCount = roomBits;
    }
    if (bitCount == 0) {
        return 0;
    }

    const uint8_t* input = static_cast<const uint8_t*>(source) + (sourceBit >> 3);
    const int bitOffset = sourceBit & 7;
    int remaining = bitCount;
    if (bitOffset != 0) {
        const int headBits = std::min(kBitsPerByte - bitOffset, bitCount);
        const uint32_t head = (*input << bitOffset) & 0xFF;
        WriteUnsigned(head >> (kBitsPerByte - headBits), headBits);
        ++input;
        remaining -= headBits;
    }
    if (remaining <= 0) {
        return bitCount;
    }

    const int wholeBytes = remaining >> 3;
    if (wholeBytes > 0) {
        WriteBytes(input, wholeBytes);
        input += wholeBytes;
    }
    const int tailBits = remaining & 7;
    if (tailBits != 0) {
        WriteUnsigned(*input >> (kBitsPerByte - tailBits), tailBits);
    }
    return bitCount;
}

// ─────────────────────────────────────────────────────────────────────────────
// Reading. Nothing is consumed when fewer than bitCount bits are left.
// ─────────────────────────────────────────────────────────────────────────────

/** netBitBuffer::ReadU32 @ 0x82238DF8 | size: 0x130 */
bool netBitBuffer::ReadU32(uint32_t* output, int bitCount) {
    return ReadUnsignedAs(*this, output, bitCount);
}

/** netBitBuffer::ReadU16 @ 0x820D7830 | size: 0x13C */
bool netBitBuffer::ReadU16(uint16_t* output, int bitCount) {
    return ReadUnsignedAs(*this, output, bitCount);
}

/** netBitBuffer::ReadU8 @ 0x820D7A08 | size: 0x128 */
bool netBitBuffer::ReadU8(uint8_t* output, int bitCount) {
    return ReadUnsignedAs(*this, output, bitCount);
}

/**
 * netBitBuffer::ReadS32 @ 0x82260E18 | size: 0x94
 *
 * Counterpart of WriteSigned: a sign bit and bitCount - 1 magnitude bits.
 */
bool netBitBuffer::ReadS32(int32_t* output, int bitCount) {
    uint32_t isNegative = 0;
    uint32_t magnitude = 0;
    if (!ReadU32(&isNegative, 1) || !ReadU32(&magnitude, bitCount - 1)) {
        return false;
    }
    *output = static_cast<int32_t>(isNegative != 0 ? 0u - magnitude : magnitude);
    return true;
}

/**
 * netBitBuffer::ReadS16 @ 0x820D7970 | size: 0x94
 *
 * Always 16 bits. Callers pass a bit count as well, but it is not read.
 */
bool netBitBuffer::ReadS16(int16_t* output) {
    uint32_t isNegative = 0;
    uint16_t magnitude = 0;
    if (!ReadU32(&isNegative, 1) || !ReadU16(&magnitude, 15)) {
        return false;
    }
    *output = static_cast<int16_t>(isNegative != 0 ? -magnitude : magnitude);
    return true;
}

/**
 * netBitBuffer::ReadS8 @ 0x82101668 | size: 0x94
 *
 * Always 8 bits. Callers pass a bit count as well, but it is not read.
 */
bool netBitBuffer::ReadS8(int8_t* output) {
    uint32_t isNegative = 0;
    uint8_t magnitude = 0;
    if (!ReadU32(&isNegative, 1) || !ReadU8(&magnitude, 7)) {
        return false;
    }
    *output = static_cast<int8_t>(isNegative != 0 ? -magnitude : magnitude);
    return true;
}

/**
 * netBitBuffer::ReadU64 @ 0x822609F0 | size: 0x7C — low word first
 *
 * Output is written even on failure, with zero for the missing words.
 */
bool netBitBuffer::ReadU64(uint64_t* output) {
    uint32_t low = 0;
    uint32_t high = 0;
    const bool complete = ReadU32(&low, 32) && ReadU32(&high, 32);
    *output = (static_cast<uint64_t>(high) << 32) | low;
    return complete;
}

/**
 * netBitBuffer::ReadBytes @ 0x82260AF0 | size: 0x11C
 *
 * Reads up to byteCount whole bytes and returns how many were available.
 */
int netBitBuffer::ReadBytes(void* output, int byteCount) {
    const int availableBytes = (m_numBits - m_readBit) >> 3;
    if (byteCount > availableBytes) {
        byteCount = std::max(availableBytes, 0);
    }
    if (byteCount > 0) {
        int bitOffset = 0;
        const uint8_t* source = Locate(*this, m_pReadData, m_readBit, m_numBits, &bitOffset);
        if (source == nullptr) {
            return 0;
        }
        auto* target = static_cast<uint8_t*>(output);
        if (bitOffset == 0) {
            std::memcpy(target, source, static_cast<size_t>(byteCount));
        } else {
            for (int i = 0; i < byteCount; ++i) {
                target[i] = static_cast<uint8_t>((source[i] << bitOffset) |
                                                 (source[i + 1] >> (kBitsPerByte - bitOffset)));
            }
        }
    }
    m_readBit += byteCount * kBitsPerByte;
    return byteCount;
}

/**
 * netBitBuffer::ReadString @ 0x82260A70 | size: 0x7C
 *
 * Reads a string of at most 15 characters into a 16-byte buffer and leaves the
 * cursor just behind its terminator. Returns the number of bytes consumed.
 */
int netBitBuffer::ReadString(char* output) {
    int cursor = m_readBit;
    int consumed = 0;
    const int available = ReadBytes(output, kMaxStringBytes);
    if (available > 0) {
        output[available - 1] = '\0';
        cursor += kBitsPerByte;
        consumed = 1;
    } else {
        output[0] = '\0';
    }
    for (const char* c = output; *c != '\0'; ++c) {
        cursor += kBitsPerByte;
        ++consumed;
    }
    m_readBit = cursor;
    return consumed;
}

/**
 * netBitBuffer::ReadBitRange @ 0x82260C10 | size: 0xD8
 *
 * Moves up to bitCount unread bits to the end of another buffer. The original
 * goes through a temporary view of the unread bits.
 */
int netBitBuffer::ReadBitRange(netBitBuffer* output, int bitCount) {
    if (bitCount <= 0) {
        return 0;
    }
    const int copied =
        output->WriteBitRange(FromGuest<uint8_t>(m_pReadData), m_baseBit + m_readBit, bitCount);
    const int cursor = m_readBit + copied;
    if (cursor >= 0 && cursor <= m_numBits) {
        m_readBit = cursor;
    }
    return copied;
}

} // namespace rage
