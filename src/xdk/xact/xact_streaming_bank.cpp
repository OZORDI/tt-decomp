/**
 * xact_streaming_bank.cpp — XACT: a wave bank that stays in its file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. Only the start of the file, with the list
 * of the waves, is kept in memory. It is read in the background: the bank is prepared once the engine finds it complete.
 */

#include "xdk/xact/xact_streaming_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode              = 0x82003DC8;
constexpr uint32_t kVtableWaveBankObservable    = 0x82004FE8;
constexpr uint32_t kVtableStreamingWaveBank     = 0x82005030;
constexpr uint32_t kVtableStreamingWaveBankLink = 0x8200502C;
constexpr uint32_t kVtableFileWaveBank          = 0x820045B8;
constexpr uint32_t kVtableFileWaveBankLink      = 0x820045B4;

constexpr uint32_t kMemTagFileWaveBank        = 0x2084801D;
constexpr uint32_t kMemTagNotificationRequest = 0x2084801F;

constexpr uint32_t kFirstHeaderSize = 0x800;  // enough for a small bank

constexpr uint32_t kSlotLoopBufferRelease = 0x08;

constexpr int32_t kErrorIoPending = 997;

}  // namespace

// ── every streamed bank ─────────────────────────────────────────────────────

/** WaveBank::ConstructStreaming @ 0x824585A0 | size: 0x98 */
WaveBank* WaveBank::ConstructStreaming(Engine* engine) {
    ConstructBase(engine);
    m_vtable = kVtableStreamingWaveBank;
    m_observable = kVtableWaveBankObservable;
    m_link.m_vtable = kVtableStreamingWaveBankLink;
    m_loopBuffers.m_pNext = &m_loopBuffers;
    m_loopBuffers.m_pPrev = &m_loopBuffers;
    m_loopBuffers.m_vtable = kVtableListNode;
    m_fileHandle = 0;
    m_fileOffset = 0;
    m_openFlags = 0;
    m_packetSectors = 0;
    m_padding[0] = 0;
    m_padding[1] = 0;
    for (uint8_t& byte : m_overlapped) {
        byte = 0;
    }
    return this;
}

/** WaveBank::RoundDownToSector @ 0x82457F68 | size: 0x4C */
uint32_t WaveBank::RoundDownToSector(uint32_t offset) {
    return offset - offset % CallSlot<uint32_t>(this, kSlotGetSectorSize);
}

/**
 * WaveBank::ReadFile @ 0x82458150 | size: 0x88
 * Starts a read. That it is not complete yet is no error.
 */
Result WaveBank::ReadFile(uint32_t file, void* memory, uint32_t size, FileRead* read) {
    using ReadFileFn = int32_t (*)(uint32_t, void*, uint32_t, uint32_t*, FileRead*);
    const auto readFile = FunctionFromGuest<ReadFileFn>(m_pEngine->m_pReadFile);
    if (readFile(file, memory, size, nullptr, read) != 0) {
        return kOk;
    }
    const int32_t error = GetLastError();
    if (error == kErrorIoPending) {
        return kOk;
    }
    return error <= 0 ? error : static_cast<Result>((error & 0xFFFF) | 0x80070000);
}

/** WaveBank::ReadBankFile @ 0x824581D8 | size: 0x3C */
Result WaveBank::ReadBankFile(void* memory, uint32_t size, FileRead* read) {
    const uint64_t offset = static_cast<uint64_t>(m_fileOffset) + read->m_offset;
    read->m_offset = static_cast<uint32_t>(offset);
    read->m_offsetHigh += static_cast<uint32_t>(offset >> 32);
    return ReadFile(m_fileHandle, memory, size, read);
}

/**
 * WaveBank::ReleaseLoopBuffer @ 0x824586C0 | size: 0x44
 * There must be a buffer for the wave; the original does not check it.
 */
int32_t WaveBank::ReleaseLoopBuffer(uint16_t index) {
    LoopBuffer* loop = nullptr;
    for (ListNode* link = m_loopBuffers.m_pNext; link != &m_loopBuffers; link = link->m_pNext) {
        LoopBuffer* candidate = reinterpret_cast<LoopBuffer*>(link);
        if (candidate->m_waveIndex == index) {
            loop = candidate;
            break;
        }
    }
    return CallSlot<int32_t>(&loop->m_refVtable, kSlotLoopBufferRelease);
}

// ── a bank in its own file ──────────────────────────────────────────────────

/** FileWaveBank::Construct @ 0x824514F0 | size: 0x6C */
FileWaveBank* FileWaveBank::Construct(Engine* engine) {
    ConstructStreaming(engine);
    m_vtable = kVtableFileWaveBank;
    m_observable = kVtableWaveBankObservable;
    m_link.m_vtable = kVtableFileWaveBankLink;
    m_headerSize = kFirstHeaderSize;
    m_pHeader = nullptr;
    m_pBankData = nullptr;
    m_pEntries = nullptr;
    return this;
}

/** FileWaveBank::Open @ 0x824515D8 | size: 0x98 */
Result FileWaveBank::Open(const StreamingParameters* parameters) {
    m_fileHandle = parameters->m_file;
    m_fileOffset = parameters->m_offset;
    m_openFlags = parameters->m_flags;
    m_packetSectors = parameters->m_packetSectors;
    m_padding[0] = parameters->m_padding[0];
    m_padding[1] = parameters->m_padding[1];
    void* memory = XMemAlloc(m_headerSize, kMemTagGeneral);
    if (memory == nullptr) {
        return kOutOfMemory;
    }
    m_pHeader = static_cast<WaveBankHeader*>(memory);
    return ReadBankFile(memory, m_headerSize, HeaderRead());
}

/**
 * FileWaveBank::OnFileRead @ 0x82451670 | size: 0xE0
 * If the list of the waves is longer than what was read, all is read again with the right size.
 */
void FileWaveBank::OnFileRead() {
    const uint8_t* file = reinterpret_cast<const uint8_t*>(m_pHeader.Get());
    m_pBankData.m_address = ToGuest(file + m_pHeader->m_bankData.m_offset);
    const uint32_t entriesEnd = m_pHeader->m_entries.m_offset + m_pHeader->m_entries.m_length;
    if (entriesEnd <= m_headerSize) {
        m_pBankData.m_address = ToGuest(file + m_pHeader->m_bankData.m_offset);
        m_pEntries.m_address = ToGuest(file + m_pHeader->m_entries.m_offset);
        SetPrepared();
        return;
    }
    m_headerSize = RoundUpToSector(entriesEnd);
    XMemFree(m_pHeader, kMemTagGeneral);
    void* memory = XMemAlloc(m_headerSize, kMemTagGeneral);
    m_pHeader = static_cast<WaveBankHeader*>(memory);
    m_pBankData = nullptr;
    m_pEntries = nullptr;
    if (memory == nullptr) {
        return;
    }
    HeaderRead()->m_offset = 0;
    HeaderRead()->m_offsetHigh = 0;
    ReadBankFile(memory, m_headerSize, HeaderRead());
}

/** FileWaveBank::IsReadingHeader @ 0x824517F8 | size: 0x64 */
int32_t FileWaveBank::IsReadingHeader() {
    uint32_t bytesRead = 0;
    return m_pHeader != nullptr &&
           CallSlot<int32_t>(this, kSlotGetReadResult, 0, HeaderRead(), &bytesRead) == 0;
}

/**
 * FileWaveBank::ReadWaveData @ 0x82451750 | size: 0x80
 * Starts to read a part of a wave. The offset in `buffer` counts from the start of the wave.
 */
Result FileWaveBank::ReadWaveData(uint16_t index, WaveBuffer* buffer) {
    const WaveEntry* entry = CallSlot<const WaveEntry*>(this, kSlotGetWaveEntry, index);
    buffer->m_fileOffset = buffer->m_fileOffset + m_pHeader->m_waves.m_offset + entry->m_playOffset;
    buffer->m_fileOffsetHigh = 0;
    return ReadBankFile(buffer->m_pMemory, buffer->m_bytesToRead, reinterpret_cast<FileRead*>(buffer->m_overlapped));
}

/** FileWaveBank::GetReadResult @ 0x824517D0 | size: 0x24 — 0 as long as the read is not complete */
int32_t FileWaveBank::GetReadResult(uint16_t /*index*/, FileRead* read, uint32_t* bytesRead) {
    using GetOverlappedResultFn = int32_t (*)(uint32_t, FileRead*, uint32_t*, int32_t);
    return FunctionFromGuest<GetOverlappedResultFn>(m_pEngine->m_pGetOverlappedResult)(m_fileHandle, read, bytesRead, 0);
}

/** FileWaveBank::GetWaveEntry @ 0x82451860 | size: 0x1C */
const WaveEntry* FileWaveBank::GetWaveEntry(uint16_t index) {
    return m_pEntries.Get() + index;
}

/** FileWaveBank::GetName @ 0x82451568 | size: 0xC */
const char* FileWaveBank::GetName() {
    return m_pBankData->m_name;
}

/** FileWaveBank::GetWaveCount @ 0x82451598 | size: 0xC */
uint32_t FileWaveBank::GetWaveCount() {
    return m_pBankData->m_entryCount;
}

/** FileWaveBank::GetVersion @ 0x82451578 | size: 0xC */
uint32_t FileWaveBank::GetVersion() {
    return m_pHeader->m_version;
}

/** FileWaveBank::GetSignature @ 0x82451588 | size: 0xC */
uint32_t FileWaveBank::GetSignature() {
    return m_pHeader->m_signature;
}

/** FileWaveBank::GetBuildTime @ 0x824515A8 | size: 0xC */
const BigEndian<uint32_t>* FileWaveBank::GetBuildTime() {
    return m_pBankData->m_buildTime;
}

/** FileWaveBank::GetFlags @ 0x824515C8 | size: 0xC */
uint32_t FileWaveBank::GetFlags() {
    return m_pBankData->m_flags;
}

/** FileWaveBank::GetSectorSize @ 0x824515B8 | size: 0xC */
uint32_t FileWaveBank::GetSectorSize() {
    return m_pBankData->m_alignment;
}

// ── destruction ─────────────────────────────────────────────────────────────

/** FileWaveBank::Destroy @ 0x82451880 | size: 0xB0 */
void FileWaveBank::Destroy() {
    m_vtable = kVtableFileWaveBank;
    m_observable = kVtableWaveBankObservable;
    m_link.m_vtable = kVtableFileWaveBankLink;
    while (IsReadingHeader() != 0) {
    }
    if (m_pHeader != nullptr) {
        XMemFree(m_pHeader, kMemTagGeneral);
    }
    DestroyStreamingWaveBank(this);
}

/** DeleteFileWaveBank @ 0x82451930 | size: 0x58 */
FileWaveBank* DeleteFileWaveBank(FileWaveBank* bank, uint32_t flags) {
    bank->Destroy();
    if ((flags & 1) != 0) {
        XMemFree(bank, kMemTagFileWaveBank);
    }
    return bank;
}

/** DeleteFileWaveBankFromLink @ 0x82451560 | size: 0x8 */
FileWaveBank* DeleteFileWaveBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteFileWaveBank(
        reinterpret_cast<FileWaveBank*>(reinterpret_cast<uint8_t*>(link) - offsetof(WaveBank, m_link)), flags);
}

/** DeleteNotificationRequest @ 0x82451B08 | size: 0x50 */
NotificationRequest* DeleteNotificationRequest(NotificationRequest* request, uint32_t flags) {
    request->m_link.m_vtable = kVtableListNode;
    if ((flags & 1) != 0) {
        XMemFree(request, kMemTagNotificationRequest);
    }
    return request;
}

}  // namespace xact
