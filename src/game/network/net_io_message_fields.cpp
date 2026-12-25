/**
 * net_io_message_fields.cpp — message header and fields of a network buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Network messages start with a 48-bit header (see net_io_bit_buffer.hpp).
 * Every Append function creates that header on first use, writes its field and
 * then stores the new message length in the header.
 */
#include "game/network/net_io_bit_buffer.hpp"

#include <cstring>

namespace rage {

namespace {

constexpr int kHeaderBits = 48;
constexpr int kSequenceBit = 0;
constexpr int kFlagsBit = 16;
constexpr int kByteLengthBit = 32;
constexpr int kHeaderFieldBits = 16;

constexpr uint32_t kReliableFlag = 0x8000;
constexpr uint32_t kBroadcastFlag = 0x4000;
constexpr uint32_t kMessageTypeMask = 0x3FFF;

bool HasHeader(const datBitBuffer& buffer) {
    return ((buffer.m_numBits + 7) & ~7) >= kHeaderBits;
}

// Reads one 16-bit header field without moving the read cursor.
uint32_t PeekHeaderField(datBitBuffer& buffer, int fieldBit) {
    uint32_t field = 0;
    const int savedCursor = buffer.m_readBit;
    buffer.m_readBit = fieldBit;
    buffer.ReadU32(&field, kHeaderFieldBits);
    buffer.m_readBit = savedCursor;
    return field;
}

// Overwrites one 16-bit header field without moving the write cursor.
void PokeHeaderField(datBitBuffer& buffer, int fieldBit, uint32_t field) {
    const int savedCursor = buffer.m_writeBit;
    buffer.m_writeBit = fieldBit;
    buffer.WriteUnsigned(field, kHeaderFieldBits);
    buffer.m_writeBit = savedCursor;
}

void UpdateByteLength(datBitBuffer& buffer) {
    const int byteLength = (buffer.m_numBits + 7) >> 3;
    buffer.EnsureHeader();
    PokeHeaderField(buffer, kByteLengthBit, static_cast<uint32_t>(byteLength));
}

void SetHeaderFlag(datBitBuffer& buffer, uint32_t flagMask, bool flag) {
    buffer.EnsureHeader();
    const uint32_t field = PeekHeaderField(buffer, kFlagsBit);
    PokeHeaderField(buffer, kFlagsBit, flag ? field | flagMask : field & ~flagMask);
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Header
// ─────────────────────────────────────────────────────────────────────────────

/**
 * datBitBuffer::EnsureHeader @ 0x82238AE0 | size: 0xA0
 *
 * Writes a default header into an empty buffer that has a size limit, and
 * places the read cursor behind it.
 */
void datBitBuffer::EnsureHeader() {
    if (m_maxBits <= 0 || ((m_numBits + 7) & ~7) != 0) {
        return;
    }
    WriteUnsigned(0, kHeaderFieldBits);
    WriteUnsigned(kMessageTypeMask, kHeaderFieldBits);
    WriteUnsigned(kHeaderBits / 8, kHeaderFieldBits);
    if (m_numBits >= kHeaderBits) {
        m_readBit = kHeaderBits;
    }
}

/** datBitBuffer::SetMessageType @ 0x822386F0 | size: 0x68 */
void datBitBuffer::SetMessageType(uint16_t value) {
    EnsureHeader();
    const uint32_t field = PeekHeaderField(*this, kFlagsBit);
    PokeHeaderField(*this, kFlagsBit, (field & ~kMessageTypeMask) | (value & kMessageTypeMask));
}

/** datBitBuffer::GetMessageType @ 0x82238758 | size: 0x7C */
uint16_t datBitBuffer::GetMessageType() {
    if (!HasHeader(*this)) {
        return kMessageTypeMask;
    }
    return static_cast<uint16_t>(PeekHeaderField(*this, kFlagsBit) & kMessageTypeMask);
}

/** datBitBuffer::GetHeaderByteLength @ 0x822387D8 | size: 0x70 */
uint32_t datBitBuffer::GetHeaderByteLength() {
    return HasHeader(*this) ? PeekHeaderField(*this, kByteLengthBit) : 0;
}

void datBitBuffer::SetHeaderSequence(uint16_t sequence) {
    EnsureHeader();
    PokeHeaderField(*this, kSequenceBit, sequence);
}

/** datBitBuffer::GetHeaderSequence @ 0x82238848 | size: 0x74 */
uint16_t datBitBuffer::GetHeaderSequence() {
    return HasHeader(*this) ? static_cast<uint16_t>(PeekHeaderField(*this, kSequenceBit)) : 0;
}

/** datBitBuffer::SetHeaderReliable @ 0x822388C0 | size: 0x80 */
void datBitBuffer::SetHeaderReliable(bool isReliable) {
    SetHeaderFlag(*this, kReliableFlag, isReliable);
}

/** datBitBuffer::IsHeaderReliable @ 0x82238940 | size: 0x8C */
bool datBitBuffer::IsHeaderReliable() {
    return HasHeader(*this) && (PeekHeaderField(*this, kFlagsBit) & kReliableFlag) != 0;
}

/** datBitBuffer::SetHeaderBroadcast @ 0x822389D0 | size: 0x80 */
void datBitBuffer::SetHeaderBroadcast(bool isBroadcast) {
    SetHeaderFlag(*this, kBroadcastFlag, isBroadcast);
}

/** datBitBuffer::IsHeaderBroadcast @ 0x82238A50 | size: 0x8C */
bool datBitBuffer::IsHeaderBroadcast() {
    return HasHeader(*this) && (PeekHeaderField(*this, kFlagsBit) & kBroadcastFlag) != 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Fields
// ─────────────────────────────────────────────────────────────────────────────

/** datBitBuffer::AppendBytes @ 0x820D67C8 | size: 0x6C */
int datBitBuffer::AppendBytes(const void* source, int byteCount) {
    EnsureHeader();
    const int written = WriteBytes(source, byteCount);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendUnsigned @ 0x820D6838 | size: 0x6C */
bool datBitBuffer::AppendUnsigned(uint32_t value, int bitCount) {
    EnsureHeader();
    const bool written = WriteUnsigned(value, bitCount);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendSigned @ 0x820D68A8 | size: 0x6C */
bool datBitBuffer::AppendSigned(int32_t value, int bitCount) {
    EnsureHeader();
    const bool written = WriteSigned(value, bitCount);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendBool @ 0x820D6918 | size: 0x78 */
bool datBitBuffer::AppendBool(bool value) {
    EnsureHeader();
    const bool written = WriteUnsigned(value ? 1 : 0, 1);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendFloat @ 0x820D6990 | size: 0x68 */
bool datBitBuffer::AppendFloat(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    EnsureHeader();
    const bool written = WriteUnsigned(bits, 32);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendString @ 0x821D9AD8 | size: 0x68 */
int datBitBuffer::AppendString(const char* text) {
    EnsureHeader();
    const int written = WriteString(text);
    UpdateByteLength(*this);
    return written;
}

/** datBitBuffer::AppendU64 @ 0x823DD1F0 | size: 0x68 */
bool datBitBuffer::AppendU64(uint64_t value) {
    EnsureHeader();
    const bool written = WriteU64(value);
    UpdateByteLength(*this);
    return written;
}

/** Returns the number of bits written. */
int datBitBuffer::AppendBits(const void* source, int sourceBit, int bitCount) {
    EnsureHeader();
    const int written = WriteBitRange(source, sourceBit, bitCount);
    UpdateByteLength(*this);
    return written;
}

} // namespace rage
