/**
 * net_io_stream_names.cpp — older names for the network buffer functions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The message classes were written before the buffer class was understood and
 * reach it as `void* client` through the names below. Several names describe
 * the wrong operation (ReadBitsFromStream writes, for one); the comment on
 * each group gives the function it stands for. New code should call
 * datBitBuffer directly.
 */
#include "game/network/net_io_bit_buffer.hpp"

using rage::datBitBuffer;

static datBitBuffer& Buffer(void* client) {
    return *static_cast<datBitBuffer*>(client);
}

// ── Clear @ 0x82260268, EnsureHeader @ 0x82238AE0 ──────────────────────────

void snBitStream_Reset(void* client) {
    Buffer(client).Clear();
}

void snBitStream_ValidateWrite(void* client) {
    Buffer(client).EnsureHeader();
}

void BeginNetworkWrite(void* client) {
    Buffer(client).EnsureHeader();
}

// ── WriteUnsigned @ 0x82260448 ─────────────────────────────────────────────

uint32_t snBitStream_WriteBits(void* client, uint32_t value, int bitCount) {
    return Buffer(client).WriteUnsigned(value, bitCount);
}

uint32_t ReadBitsFromStream(void* client, uint32_t value, int bitCount) {
    return Buffer(client).WriteUnsigned(value, bitCount);
}

// ── Append* @ 0x820D67C8 .. 0x820D6990 ─────────────────────────────────────

void netStream_WriteByte(void* client, uint8_t value, int bitCount) {
    Buffer(client).AppendUnsigned(value, bitCount);
}

void WriteUInt8Bits(void* client, uint8_t value, int bitCount) {
    Buffer(client).AppendUnsigned(value, bitCount);
}

void netStream_WriteS16(void* client, int16_t value, int bitCount) {
    Buffer(client).AppendSigned(value, bitCount);
}

void WriteInt8Bits(void* client, int8_t value, int bitCount) {
    Buffer(client).AppendSigned(value, bitCount);
}

void WriteInt8Bits(void* client, int16_t value, int bitCount) {
    Buffer(client).AppendSigned(value, bitCount);
}

void netStream_WriteBool(void* client, uint8_t value) {
    Buffer(client).AppendBool(value != 0);
}

void WriteFloatToNetworkStream(void* client, float value) {
    Buffer(client).AppendFloat(value);
}

// ── WriteBytes @ 0x82260738: no header update ──────────────────────────────

uint32_t netStream_WriteString(void* client, const char* source, uint32_t byteCount) {
    return static_cast<uint32_t>(
        Buffer(client).WriteBytes(source, static_cast<int>(byteCount)));
}

// ── ReadU32 @ 0x82238DF8 ───────────────────────────────────────────────────

void snBitStream_ReadBits(void* client, void* output, int bitCount) {
    Buffer(client).ReadU32(static_cast<uint32_t*>(output), bitCount);
}

void netStream_ReadFloat(void* client, void* output, uint32_t bitCount) {
    Buffer(client).ReadU32(static_cast<uint32_t*>(output), static_cast<int>(bitCount));
}

float ReadFloatFromNetworkStream(void* client) {
    float value = 0.0f;
    Buffer(client).ReadFloat(&value);
    return value;
}

// ── ReadU16 @ 0x820D7830, ReadU8 @ 0x820D7A08 ──────────────────────────────

void snBitStream_ReadUnsigned(void* client, void* output, int bitCount) {
    Buffer(client).ReadU16(static_cast<uint16_t*>(output), bitCount);
}

void netStream_ReadBytes(void* client, void* output, uint32_t bitCount) {
    Buffer(client).ReadU8(static_cast<uint8_t*>(output), static_cast<int>(bitCount));
}

void ReadBitsFromStream(void* client, void* output, int bitCount) {
    Buffer(client).ReadU8(static_cast<uint8_t*>(output), bitCount);
}

// ── ReadS32 @ 0x82260E18, ReadS16 @ 0x820D7970 ─────────────────────────────

void snBitStream_ReadSigned(void* client, uint32_t* output, int bitCount) {
    Buffer(client).ReadS32(reinterpret_cast<int32_t*>(output), bitCount);
}

void netStream_ReadU32GamerHandleVariant(void* client, void* output, int bitCount) {
    Buffer(client).ReadS32(static_cast<int32_t*>(output), bitCount);
}

uint8_t netStream_ReadS16(void* client, void* output, int /*bitCount*/) {
    return Buffer(client).ReadS16(static_cast<int16_t*>(output));
}

// ── ReadBytes @ 0x82260AF0: the count is in bytes, not bits ────────────────

void snBitStream_ReadString(void* client, void* output, int byteCount) {
    Buffer(client).ReadBytes(output, byteCount);
}

int netStream_ReadStringRaw(void* client, void* output, int byteCount) {
    return Buffer(client).ReadBytes(output, byteCount);
}

void netStream_ReadBlock(void* client, void* output, int16_t byteCount) {
    Buffer(client).ReadBytes(output, byteCount);
}
