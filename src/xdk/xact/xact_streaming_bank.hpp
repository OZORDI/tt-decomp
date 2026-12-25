/**
 * xact_streaming_bank.hpp — XACT: a wave bank that stays in its file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library. The names of the file structures are those of the public description of wave banks.
 */
#pragma once

#include "xdk/xact/xact_voice.hpp"

namespace xact {

// ── the file ────────────────────────────────────────────────────────────────

/** A part of the file. */
struct WaveBankSegment {
    BigEndian<uint32_t> m_offset;  // +0x00
    BigEndian<uint32_t> m_length;  // +0x04
};

/** Start of the file. */
struct WaveBankHeader {
    BigEndian<uint32_t> m_signature;     // +0x00
    BigEndian<uint32_t> m_version;       // +0x04
    WaveBankSegment     m_bankData;      // +0x08  WaveBankData
    WaveBankSegment     m_entries;       // +0x10  WaveEntry
    WaveBankSegment     m_seekTables;    // +0x18  not read here
    WaveBankSegment     m_entryNames;    // +0x20  not read here
    WaveBankSegment     m_waves;         // +0x28
};
static_assert(sizeof(WaveBankHeader) == 0x30, "WaveBankHeader is read from wave bank files");

struct WaveBankData {
    BigEndian<uint32_t> m_flags;             // +0x00
    BigEndian<uint32_t> m_entryCount;        // +0x04
    char                m_name[64];          // +0x08
    BigEndian<uint32_t> m_entrySize;         // +0x48
    BigEndian<uint32_t> m_entryNameSize;     // +0x4C
    BigEndian<uint32_t> m_alignment;         // +0x50  of the waves in the file: the size of a sector
    BigEndian<uint32_t> m_compactFormat;     // +0x54
    BigEndian<uint32_t> m_buildTime[2];      // +0x58
};
static_assert(sizeof(WaveBankData) == 0x60, "WaveBankData is read from wave bank files");

// ── the bank ────────────────────────────────────────────────────────────────

/** Which file the game wants, as in the public interface. */
struct StreamingParameters {
    uint32_t m_file;             // +0x00
    uint32_t m_offset;           // +0x04  where the bank starts in the file
    uint32_t m_flags;            // +0x08
    uint16_t m_packetSectors;    // +0x0C  size of one streaming buffer
    uint8_t  m_padding[2];
};
static_assert(sizeof(StreamingParameters) == 0x10, "StreamingParameters is part of the public interface");

struct FileWaveBank : WaveBank {
    GuestPtr<WaveBankHeader> m_pHeader;     // +0x130  the first m_headerSize bytes of the file
    GuestPtr<WaveBankData>   m_pBankData;   // +0x134
    GuestPtr<WaveEntry>      m_pEntries;    // +0x138
    uint32_t                 m_headerSize;  // +0x13C

    FileWaveBank* Construct(Engine* engine);                 // @ 0x824514F0
    Result Open(const StreamingParameters* parameters);      // @ 0x824515D8
    void   Destroy();                                        // @ 0x82451880

    // Functions of the table at 0x820045B8. The others are those of every bank or of every streamed one.
    const WaveEntry* GetWaveEntry(uint16_t index);           // [4]  @ 0x82451860
    const char* GetName();                                   // [5]  @ 0x82451568
    uint32_t    GetWaveCount();                              // [6]  @ 0x82451598
    uint32_t    GetVersion();                                // [7]  @ 0x82451578
    uint32_t    GetSignature();                              // [8]  @ 0x82451588
    const BigEndian<uint32_t>* GetBuildTime();               // [10] @ 0x824515A8
    uint32_t    GetFlags();                                  // [11] @ 0x824515C8
    Result      ReadWaveData(uint16_t index, WaveBuffer* buffer);  // [14] @ 0x82451750
    int32_t     GetReadResult(uint16_t index, FileRead* read, uint32_t* bytesRead);  // [15] @ 0x824517D0
    uint32_t    GetSectorSize();                             // [16] @ 0x824515B8
    void        OnFileRead();                                // [19] @ 0x82451670
    int32_t     IsReadingHeader();                           // [20] @ 0x824517F8

private:
    FileRead* HeaderRead() { return reinterpret_cast<FileRead*>(m_overlapped); }
};
static_assert(sizeof(FileWaveBank) == 0x140, "FileWaveBank is overlaid on guest memory");

FileWaveBank* DeleteFileWaveBank(FileWaveBank* bank, uint32_t flags);           // [-]  @ 0x82451930
FileWaveBank* DeleteFileWaveBankFromLink(ListNode* link, uint32_t flags);       // table 0x820045B4 [0] @ 0x82451560
NotificationRequest* DeleteNotificationRequest(NotificationRequest* request, uint32_t flags);  // table 0x8200460C [0] @ 0x82451B08

}  // namespace xact
