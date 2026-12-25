/**
 * xact_memory_wave_bank.hpp — XACT: a wave bank that lies in memory as a whole
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#pragma once

#include "xdk/xact/xact_streaming_bank.hpp"

namespace xact {

// Has the first 0x100 bytes of WaveBank; what follows there belongs to streaming banks.
struct InMemoryWaveBank {
    uint8_t                  m_base[0x100];
    int32_t                  m_ownsMemory;        // +0x100
    uint32_t                 m_memoryAttributes;  // +0x104  XMemFree attributes of the file data
    uint32_t                 m_size;              // +0x108
    GuestPtr<WaveEntry>      m_pEntries;          // +0x10C
    GuestPtr<uint8_t>        m_pWaves;            // +0x110
    GuestPtr<WaveBankHeader> m_pHeader;           // +0x114
    GuestPtr<WaveBankData>   m_pBankData;         // +0x118

    WaveBank* Bank() { return reinterpret_cast<WaveBank*>(this); }

    InMemoryWaveBank* Construct(Engine* engine);  // @ 0x82451208
    Result Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes);  // @ 0x824512C0

    // Functions of the table at 0x82004578. The others are those of every bank.
    WaveEntry*  GetWaveEntry(uint16_t index);                      // [4]  @ 0x82451280
    char*       GetName();                                         // [5]  @ 0x82451410
    uint32_t    GetWaveCount();                                    // [6]  @ 0x82451440
    uint32_t    GetVersion();                                      // [7]  @ 0x82451420
    uint32_t    GetSignature();                                    // [8]  @ 0x82451430
    BigEndian<uint32_t>* GetBuildTime();                           // [10] @ 0x824512B0
    uint32_t    GetFlags();                                        // [11] @ 0x824512A0
    Result      ReadWaveData(uint16_t index, WaveBuffer* buffer);  // [14] @ 0x82451318
};
static_assert(sizeof(InMemoryWaveBank) == 0x11C, "InMemoryWaveBank is overlaid on guest memory");
static_assert(offsetof(WaveBank, m_fileHandle) == 0x100, "the common part of the wave banks");

InMemoryWaveBank* DeleteInMemoryWaveBank(InMemoryWaveBank* bank, uint32_t flags);     // @ 0x82451450
InMemoryWaveBank* DeleteInMemoryWaveBankFromLink(ListNode* link, uint32_t flags);     // table 0x82004574 [0] @ 0x82451278

}  // namespace xact
