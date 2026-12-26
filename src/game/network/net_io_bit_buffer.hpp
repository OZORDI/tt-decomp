/**
 * net_io_bit_buffer.hpp — bit-packed network message buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The buffer is a view over a ref-counted, copy-on-write heap block. Bits are
 * packed most-significant first. Buffers that carry network messages start
 * with a 48-bit header, see the "message header" section below.
 */
#pragma once

#include <cstdint>
#include <cstring>

namespace rage {

// Heap block shared between copies of a buffer. The bits follow the count.
struct datBitBufferBlock {
    int32_t m_refCount;   // +0x00
    uint8_t m_data[4];    // +0x04, variable length
};

struct datBitBuffer {
    /** Gets the memory of the blocks. */
    class Allocator {
    public:
        virtual ~Allocator() = default;     // [0] @ 0x82238FA8

        virtual bool CanAllocate(std::uint32_t sizeBytes) const = 0;
        virtual void* Allocate(std::uint32_t sizeBytes) = 0;
        virtual void Free(void* memory) = 0;
    };

    datBitBufferBlock* m_pBlock;   // +0x00  null for memory of somebody else
    const uint8_t* m_pReadData;    // +0x04
    uint8_t* m_pWriteData;         // +0x08
    int32_t  m_capacityBits; // +0x0C  bits available in m_pBlock
    int32_t  m_numBits;      // +0x10  bits written so far
    int32_t  m_maxBits;      // +0x14  hard limit on m_numBits
    int32_t  m_baseBit;      // +0x18  bit offset of the view inside the data
    int32_t  m_readBit;      // +0x1C  read cursor
    int32_t  m_writeBit;     // +0x20  write cursor
    Allocator* m_pAllocator;                 // +0x24

    // ── lifetime ──
    datBitBuffer* InitForMessage();                      // @ 0x82238678
    datBitBuffer* InitCopy(const datBitBuffer* other);   // @ 0x82260128
    datBitBuffer* Assign(const datBitBuffer* other);     // @ 0x82260188
    void Clear();                                        // @ 0x82260268
    /** Empties the buffer and gives it a new limit. Inlined in the original. */
    void Reset(int maxBits) {
        Clear();
        m_maxBits = maxBits;
    }
    /** Makes an empty buffer work in memory of its owner. Inlined in the original. */
    void SetStorage(uint8_t* storage, int maxBits) {
        m_pWriteData = storage;
        m_pReadData = storage;
        m_baseBit = 0;
        m_maxBits = maxBits;
        m_capacityBits = maxBits;
    }

    // ── size ──
    bool Truncate(int numBits);                          // @ 0x822602E8
    bool SetNumBits(int numBits);                        // @ 0x822603D0
    bool EnsureWritable(int numBits);                    // @ 0x82260CE8

    // ── writing ──
    bool WriteUnsigned(uint32_t value, int bitCount);    // @ 0x82260448
    bool WriteSigned(int32_t value, int bitCount);       // @ 0x822605F0
    bool WriteU64(uint64_t value);                       // @ 0x82260578
    int  WriteBytes(const void* source, int byteCount);  // @ 0x82260738
    int  WriteString(const char* text);                  // @ 0x82260688
    int  WriteBitRange(const void* source, int sourceBit, int bitCount);  // @ 0x822608C8

    // ── reading ──
    bool ReadU32(uint32_t* output, int bitCount);        // @ 0x82238DF8
    bool ReadU16(uint16_t* output, int bitCount);        // @ 0x820D7830
    bool ReadU8(uint8_t* output, int bitCount);          // @ 0x820D7A08
    bool ReadS32(int32_t* output, int bitCount);         // @ 0x82260E18
    bool ReadS16(int16_t* output);                       // @ 0x820D7970
    bool ReadS8(int8_t* output);                         // @ 0x82101668
    bool ReadU64(uint64_t* output);                      // @ 0x822609F0
    int  ReadBytes(void* output, int byteCount);         // @ 0x82260AF0
    int  ReadString(char* output);                       // @ 0x82260A70
    int  ReadBitRange(datBitBuffer* output, int bitCount);  // @ 0x82260C10

    // ── message header ──
    //   bits  0..15  number of the message, the channel gives it when it sends the message
    //   bit  16      whether the message is reliable, set together with the number
    //   bit  17      whether the message is for all consoles in the local network
    //   bits 18..31  type of the message (netMessageType::m_id), 0x3FFF when unset
    //   bits 32..47  message length in bytes, header included
    void     EnsureHeader();                             // @ 0x82238AE0
    void     SetMessageType(uint16_t value);           // @ 0x822386F0
    uint16_t GetMessageType();                         // @ 0x82238758
    uint32_t GetHeaderByteLength();                      // @ 0x822387D8
    void     SetHeaderSequence(uint16_t sequence);       // inlined in the original
    uint16_t GetHeaderSequence();                        // @ 0x82238848
    void     SetHeaderReliable(bool isReliable);         // @ 0x822388C0
    bool     IsHeaderReliable();                         // @ 0x82238940
    void     SetHeaderBroadcast(bool isBroadcast);       // @ 0x822389D0
    bool     IsHeaderBroadcast();                        // @ 0x82238A50

    // ── message fields: write, then refresh the length in the header ──
    int  AppendBytes(const void* source, int byteCount); // @ 0x820D67C8
    bool AppendUnsigned(uint32_t value, int bitCount);   // @ 0x820D6838
    bool AppendSigned(int32_t value, int bitCount);      // @ 0x820D68A8
    bool AppendBool(bool value);                         // @ 0x820D6918
    bool AppendFloat(float value);                       // @ 0x820D6990
    int  AppendString(const char* text);                 // @ 0x821D9AD8
    bool AppendU64(uint64_t value);                      // @ 0x823DD1F0
    int  AppendBits(const void* source, int sourceBit, int bitCount);   // inlined in the original

    // ── not in the original as separate functions ──
    bool ReadFloat(float* output) {
        uint32_t bits = 0;   // after a failed read the original takes an undefined value
        const bool isRead = ReadU32(&bits, 32);
        std::memcpy(output, &bits, sizeof(bits));
        return isRead;
    }
};

class datBitBufferDefaultAllocator final : public datBitBuffer::Allocator {
public:
    bool CanAllocate(std::uint32_t sizeBytes) const override;
    void* Allocate(std::uint32_t sizeBytes) override;
    void Free(void* memory) override;
};

// Allocator given to message buffers. @ 0x825F33CC
extern datBitBuffer::Allocator* g_pNetMessageBufferAllocator;
// Allocator of the buffers that are not made for a message. @ 0x825CB9B0
extern datBitBufferDefaultAllocator g_netDefaultBufferAllocator;

} // namespace rage
