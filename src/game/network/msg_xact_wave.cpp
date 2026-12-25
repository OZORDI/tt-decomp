/**
 * msg_xact_wave.cpp — XACT wave banks and streaming buffers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_bank.hpp"

#include <algorithm>
#include <cstring>

namespace xact {
namespace {

constexpr uint32_t kVtableListNode              = 0x82003DC8;
constexpr uint32_t kVtableRefCounted            = 0x82003DB0;
constexpr uint32_t kVtableWaveBank              = 0x82004F10;
constexpr uint32_t kVtableWaveBankLink          = 0x82004F0C;
constexpr uint32_t kVtableWaveBankObservable    = 0x82004FE8;
constexpr uint32_t kVtableMemoryWaveBank        = 0x82004FF0;
constexpr uint32_t kVtableMemoryWaveBankLink    = 0x82004FE4;
constexpr uint32_t kVtableStreamingWaveBank     = 0x82005030;
constexpr uint32_t kVtableStreamingWaveBankLink = 0x8200502C;
constexpr uint32_t kVtableWaveInstance          = 0x82003E2C;
constexpr uint32_t kVtableStreamingWaveInstance = 0x820054E8;
constexpr uint32_t kVtableWaveInstanceObserver  = 0x82003E28;
constexpr uint32_t kVtableLoopBuffer            = 0x82005094;
constexpr uint32_t kVtableLoopBufferRef         = 0x82005080;

constexpr uint32_t kMemTagWaveInstance = 0x2084801B;
constexpr uint32_t kMemTagWaveBuffer   = 0x20848024;
constexpr uint32_t kMemTagLoopBuffer   = 0x20848025;
constexpr uint32_t kMemTagWaveData     = 0xAB840003;  // physical memory

constexpr uint32_t kSlotNodeUpdate       = 0x18;
constexpr uint32_t kSlotPlayEventRelease = 0x1C;

WaveBank* WaveBankFromLink(ListNode* link) {
    return reinterpret_cast<WaveBank*>(reinterpret_cast<uint8_t*>(link) -
                                       offsetof(WaveBank, m_link));
}

WaveBank* WaveBankFromObservable(void* observable) {
    return reinterpret_cast<WaveBank*>(static_cast<uint8_t*>(observable) -
                                       offsetof(WaveBank, m_observable));
}

void SetWaveBankVtables(WaveBank* bank, uint32_t main, uint32_t link) {
    bank->m_vtable = main;
    bank->m_observable = kVtableWaveBankObservable;
    bank->m_link.m_vtable = link;
}

uint32_t GetSectorSize(WaveBank* bank) {
    return CallSlot<uint32_t>(bank, kSlotGetSectorSize);
}

}  // namespace

// ── wave entries ────────────────────────────────────────────────────────────

/** WaveEntry::Clear @ 0x82451B98 | size: 0x20 */
void WaveEntry::Clear() {
    std::memset(this, 0, sizeof(*this));
}

/** WaveEntry::CopyFrom @ 0x82451BB8 | size: 0x28 */
void WaveEntry::CopyFrom(const void* source) {
    std::memcpy(this, source, sizeof(*this));
}

/** WaveEntry::GetFormatTag @ 0x82451BE0 | size: 0x28 */
int32_t WaveEntry::GetFormatTag() const {
    return (m_format & 1) != 0 ? kFormatXma : kFormatPcm;
}

/** WaveEntry::IsPcm @ 0x82451C08 | size: 0x38 */
bool WaveEntry::IsPcm() const {
    return (m_format & 1) == 0;
}

/** WaveEntry::GetChannelCount @ 0x82451D20 | size: 0xC */
uint32_t WaveEntry::GetChannelCount() const {
    return (m_format >> 1) & 7;
}

/**
 * WaveEntry::GetLoopStart @ 0x82451D30 | size: 0x50
 * In bytes; for XMA, where loops are given in bits, rounded down to a packet
 * of 2048 bytes.
 */
uint32_t WaveEntry::GetLoopStart() const {
    return IsPcm() ? m_loopStart : (m_loopStart >> 3) & ~0x7FFu;
}

/**
 * WaveEntry::GetLoopEnd @ 0x82451D80 | size: 0x68
 * For PCM this is the length field of the loop; for XMA the start of the loop
 * rounded up to a packet. 0 means no loop, and gives the length of the wave.
 */
uint32_t WaveEntry::GetLoopEnd() const {
    const uint32_t end = IsPcm() ? m_loopLength : (((m_loopStart >> 3) - 1) & ~0x7FFu) + 0x800;
    return end != 0 ? end : m_playLength;
}

/** WaveEntry::SamplesToMs @ 0x82451DE8 | size: 0x30 */
int32_t WaveEntry::SamplesToMs(uint32_t samples) const {
    const uint32_t sampleRate = (m_format >> 4) & 0x7FFFFFF;
    return static_cast<int32_t>(static_cast<int64_t>(samples) * 1000 / sampleRate);
}

// Expanded inline in the original.
uint32_t WaveEntry::GetBytesPerSample() const {
    return GetChannelCount() * ((m_format & 0x80000000) != 0 ? 2 : 1);
}

/** WaveEntry::GetSampleCount @ 0x82451FD0 | size: 0x74 */
uint32_t WaveEntry::GetSampleCount() const {
    return IsPcm() ? m_playLength / GetBytesPerSample() : m_flagsAndDuration >> 4;
}

/** WaveEntry::GetLoopEndSample @ 0x82451ED8 | size: 0x84 */
uint32_t WaveEntry::GetLoopEndSample() const {
    return GetLoopEnd() / GetBytesPerSample();
}

/**
 * WaveEntry::GetLoopSampleCount @ 0x824520F0 | size: 0x160
 * For XMA, the number of samples between the start and the sum of start and end.
 */
uint32_t WaveEntry::GetLoopSampleCount() const {
    if (IsPcm()) {
        return GetLoopEndSample();
    }
    const uint32_t start = GetLoopStart();
    return (GetLoopEnd() + start) / GetBytesPerSample() - start / GetBytesPerSample();
}

/**
 * WaveEntry::GetLoops @ 0x82451C40 | size: 0xDC
 * An XMA wave has a loop for each of its streams. The original takes their number from the channels, and so can read
 * beyond the end of the entry.
 */
Result WaveEntry::GetLoops(WaveBuffer* buffer) const {
    if (IsPcm()) {
        buffer->m_loops[0].m_start = m_loopLength == 0 ? 0 : m_loopStart;
        buffer->m_loops[0].m_length = m_loopLength == 0 ? m_playLength : m_loopLength;
        return kOk;
    }
    const uint32_t count = GetChannelCount();
    if (count > sizeof(buffer->m_loops) / sizeof(buffer->m_loops[0])) {
        return kInvalidArg;
    }
    const uint32_t* source = &m_loopStart;
    for (uint32_t i = 0; i < count; ++i, source += 2) {
        WaveBuffer::Loop& loop = buffer->m_loops[i];
        loop.m_start = source[0];
        loop.m_length = source[1] >> 4;
        loop.m_subframeEnd = (source[1] >> 2) & 3;
        loop.m_subframeSkip = (source[1] & 3) + 1;
    }
    return kOk;
}

// ── wave bank queries ───────────────────────────────────────────────────────

/** WaveBank::GetWave @ 0x82455EB0 | size: 0x90 */
Result WaveBank::GetWave(uint16_t index, WaveReference* reference) {
    if (reference == nullptr || index >= CallSlot<uint32_t>(this, kSlotGetWaveCount)) {
        return kInvalidArg;
    }
    reference->m_entry.CopyFrom(CallSlot<const void*>(this, kSlotGetWaveEntry, index));
    reference->m_pBank = this;
    reference->m_index = index;
    return kOk;
}

/**
 * WaveBank::GetWaveDuration @ 0x82455F40 | size: 0x90
 * Length of the whole wave and of its loop. An invalid index is not reported.
 */
Result WaveBank::GetWaveDuration(uint16_t index, int32_t* totalMs, int32_t* loopMs) {
    WaveReference wave = {};
    GetWave(index, &wave);
    *totalMs = wave.m_entry.SamplesToMs(wave.m_entry.GetSampleCount());
    *loopMs = wave.m_entry.SamplesToMs(wave.m_entry.GetLoopSampleCount());
    return kOk;
}

/** WaveBank::GetWaveFormat @ 0x82455C10 | size: 0x5C */
void WaveBank::GetWaveFormat(uint16_t index, uint32_t* format) {
    const auto* entry = CallSlot<const WaveEntry*>(this, kSlotGetWaveEntry, index);
    std::memcpy(format, &entry->m_format, sizeof(*format));
}

/** WaveBank::PostNotification @ 0x82455CD0 | size: 0x7C */
void WaveBank::PostNotification(NotificationType type) {
    Notification notification = {};
    notification.m_type = type;
    notification.m_pBank = ToGuest(this);
    xact::PostNotification(m_pEngine, notification);
}

/** WaveBank::SetPrepared @ 0x82456080 | size: 0x10 */
void WaveBank::SetPrepared() {
    m_isPrepared = 1;
    PostNotification(kNotifyWaveBankPrepared);
}

/** WaveBank::UpdateWaves @ 0x82455FD0 | size: 0x5C */
void WaveBank::UpdateWaves() {
    ListNode* next = nullptr;
    for (ListNode* link = m_preparedWaves.m_pNext; link != &m_preparedWaves; link = next) {
        next = link->m_pNext;
        CallSlot(link, kSlotNodeUpdate);
    }
}

/**
 * WaveBank::UpdateStreaming @ 0x824580C0 | size: 0x8C
 * Until the bank is prepared, polls the read of its header.
 */
void WaveBank::UpdateStreaming() {
    if (m_isPrepared != 0) {
        UpdateWaves();
        return;
    }
    using GetOverlappedResultFn = int32_t (*)(uint32_t, void*, uint32_t*, int32_t);
    const auto getOverlappedResult = reinterpret_cast<GetOverlappedResultFn>(
        static_cast<uintptr_t>(m_pEngine->m_pGetOverlappedResult));
    uint32_t bytesRead = 0;
    if (getOverlappedResult(m_fileHandle, m_overlapped, &bytesRead, 0) != 0) {
        CallSlot(this, kSlotOnFileRead);
    }
}

/**
 * WaveBank::PrepareWave @ 0x82457FF8 | size: 0xC4
 * Creates the object that plays one wave of a streaming bank.
 */
Result WaveBank::PrepareWave(uint16_t index, ScheduledEvent* playEvent,
                             GuestPtr<WaveInstance>* result) {
    if (m_isPrepared == 0) {
        return kBankNotPrepared;
    }
    if (index >= CallSlot<uint32_t>(this, kSlotGetWaveCount)) {
        return kInvalidWaveIndex;
    }
    void* memory = XMemAlloc(sizeof(WaveInstance), kMemTagWaveInstance);
    if (memory == nullptr) {
        return kOutOfMemory;
    }
    *result = static_cast<WaveInstance*>(memory)->ConstructStreaming(m_pEngine, this, index,
                                                                     playEvent);
    return kOk;
}

// ── wave instances ──────────────────────────────────────────────────────────

/** WaveInstance::ConstructBase @ 0x8244A970 | size: 0xBC */
WaveInstance* WaveInstance::ConstructBase(Engine* engine, WaveBank* bank, uint16_t waveIndex,
                                          ScheduledEvent* playEvent) {
    m_link.m_vtable = kVtableWaveInstance;
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    m_observer = kVtableWaveInstanceObserver;
    m_isStoppingImmediately = 0;
    m_pEngine = engine;
    m_flags &= 0x20;
    m_pBank = bank;
    m_state = 0;
    m_pVoice = nullptr;
    m_pPlayEvent = playEvent;
    m_waveIndex = waveIndex;
    m_hasEnded = 0;
    m_hasLooped = 0;
    m_loopCount = 0;
    m_pNextWave = nullptr;
    m_hasStartedReading = 0;
    CallSlot(&bank->m_observable, 0, static_cast<void*>(&m_observer));
    return this;
}

/** WaveInstance::ConstructStreaming @ 0x8245C078 | size: 0x90 */
WaveInstance* WaveInstance::ConstructStreaming(Engine* engine, WaveBank* bank, uint16_t waveIndex,
                                               ScheduledEvent* playEvent) {
    ConstructBase(engine, bank, waveIndex, playEvent);
    m_link.m_vtable = kVtableStreamingWaveInstance;
    m_observer = kVtableWaveInstanceObserver;
    m_streamFlags &= 0x1F;
    m_pBuffers[0] = nullptr;
    m_pBuffers[1] = nullptr;
    m_pLoopBuffer = nullptr;
    m_pLastBuffer = nullptr;
    m_readOffset = 0;
    m_pReadBuffer = nullptr;
    m_pPlayBuffer = nullptr;
    m_loopPacketState = 0;
    std::memset(m_loopPacket, 0, sizeof(m_loopPacket));
    return this;
}

/**
 * WaveInstance::ReleasePlayEvent @ 0x8244A670 | size: 0x58
 * Called once the wave has ended.
 */
void WaveInstance::ReleasePlayEvent() {
    m_flags |= 0x10;
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kSlotPlayEventRelease);
        m_pPlayEvent = nullptr;
    }
}

// ── streaming buffers ───────────────────────────────────────────────────────

/** WaveBank::RoundUpToSector @ 0x82457EF8 | size: 0x70 */
int32_t WaveBank::RoundUpToSector(uint32_t size) {
    return static_cast<int32_t>((size + GetSectorSize(this) - 1) / GetSectorSize(this) * GetSectorSize(this));
}

// Computed in both functions below. XMA with six channels uses three streams,
// so its buffers are a multiple of twelve sectors.
uint32_t WaveBank::GetStreamBufferSize(const WaveEntry& entry) {
    uint32_t sectors = m_packetSectors;
    if (entry.GetFormatTag() == kFormatXma && entry.GetChannelCount() == 6 && sectors % 12 != 0) {
        sectors = (sectors / 12 + 1) * 12;
    }
    return sectors * GetSectorSize(this);
}

/**
 * WaveBank::AllocateStreamBuffers @ 0x82458218 | size: 0x2D4
 * A wave that fits in two buffers' worth of memory (three with `allowSingle`)
 * is loaded whole into one buffer; longer ones alternate between two.
 */
Result WaveBank::AllocateStreamBuffers(uint16_t index, GuestPtr<WaveBuffer>* first,
                                       GuestPtr<WaveBuffer>* second, bool allowSingle) {
    WaveReference wave = {};
    GetWave(index, &wave);
    const uint32_t playLength = wave.m_entry.GetPlayLength();
    uint32_t bufferSize = GetStreamBufferSize(wave.m_entry);
    int32_t bufferCount = 2;
    if (playLength <= bufferSize * 2 || (allowSingle && playLength <= bufferSize * 3)) {
        bufferCount = 1;
        bufferSize = RoundUpToSector(playLength);
    }

    GuestPtr<WaveBuffer> buffers[2] = {};
    Result result = kOk;
    for (int32_t i = 0; i < bufferCount && result >= 0; ++i) {
        void* memory = XMemAlloc(sizeof(WaveBuffer), kMemTagWaveBuffer);
        if (memory != nullptr) {
            buffers[i] = static_cast<WaveBuffer*>(memory)->Construct();
        } else {
            result = kOutOfMemory;
        }
    }
    if (result >= 0) {
        if (allowSingle && bufferCount == 1) {
            result = buffers[0]->Allocate(bufferSize, allowSingle);
            // Fills in the loop fields; its own result is ignored.
            wave.m_entry.GetLoops(buffers[0]);
        } else {
            for (int32_t i = 0; i < bufferCount && result >= 0; ++i) {
                result = buffers[i]->Allocate(bufferSize, false);
            }
        }
    }
    if (result >= 0) {
        *first = buffers[0];
        *second = buffers[1];
        return result;
    }
    for (int32_t i = 0; i < bufferCount; ++i) {
        if (WaveBuffer* buffer = buffers[i]) {
            buffer->FreeMemory();
            XMemFree(buffer, kMemTagWaveBuffer);
        }
    }
    return result;
}

/**
 * WaveBank::GetLoopBuffer @ 0x82458708 | size: 0x37C
 * Buffer with the start of a wave's loop, shared by all its instances, so that
 * looping does not wait for the disc. Created, and its read started, on first
 * use.
 */
Result WaveBank::GetLoopBuffer(uint16_t index, GuestPtr<WaveBuffer>* result) {
    LoopBuffer* loop = nullptr;
    for (ListNode* link = m_loopBuffers.m_pNext; link != &m_loopBuffers; link = link->m_pNext) {
        auto* candidate = reinterpret_cast<LoopBuffer*>(link);
        if (candidate->m_waveIndex == index) {
            loop = candidate;
            break;
        }
    }

    WaveReference wave = {};
    GetWave(index, &wave);
    uint32_t loopStart = 0;
    uint32_t bytesToRead = wave.m_entry.GetPlayLength();
    if (wave.m_entry.IsPcm()) {
        loopStart = wave.m_entry.GetLoopStart();
        bytesToRead = wave.m_entry.GetLoopEnd();
    }
    if (loop != nullptr) {
        CallSlot(&loop->m_refVtable, 4);
        *result = loop->m_pBuffer;
        return kOk;
    }

    uint32_t bufferSize = GetStreamBufferSize(wave.m_entry);
    if (bytesToRead < bufferSize) {
        bufferSize = RoundUpToSector(bytesToRead);
    } else {
        bytesToRead = bufferSize;
    }

    void* memory = XMemAlloc(sizeof(WaveBuffer), kMemTagWaveBuffer);
    if (memory == nullptr) {
        return kOutOfMemory;
    }
    WaveBuffer* buffer = static_cast<WaveBuffer*>(memory)->Construct();
    Result status = buffer->Allocate(bufferSize, false);
    if (status < 0) {
        return status;  // the original leaks `buffer` here
    }
    loop = static_cast<LoopBuffer*>(XMemAlloc(sizeof(LoopBuffer), kMemTagLoopBuffer));
    if (loop == nullptr) {
        buffer->FreeMemory();
        XMemFree(buffer, kMemTagWaveBuffer);
        return kOutOfMemory;
    }
    loop->m_link.m_vtable = kVtableLoopBuffer;
    loop->m_link.m_pNext = &loop->m_link;
    loop->m_link.m_pPrev = &loop->m_link;
    loop->m_refVtable = kVtableLoopBufferRef;
    loop->m_refCount = 1;
    loop->m_waveIndex = index;
    loop->m_pBuffer = buffer;

    // Reads start on a sector boundary.
    const uint32_t alignmentOffset = loopStart % GetSectorSize(this);
    buffer->m_bytesToRead = bytesToRead;
    buffer->m_state = 1;
    buffer->m_fileOffset = loopStart - alignmentOffset;
    buffer->m_fileOffsetHigh = 0;
    buffer->m_alignmentOffset = alignmentOffset;
    status = CallSlot<Result>(this, kSlotReadWaveData, index, buffer);
    if (status < 0) {
        buffer->m_state = 0;
        CallSlot(loop, 0, 1u);
        return status;
    }
    loop->m_link.InsertBefore(&m_loopBuffers);
    *result = buffer;
    return status;
}

/** WaveBuffer::Construct @ 0x8245BF40 | size: 0x60 */
WaveBuffer* WaveBuffer::Construct() {
    std::memset(this, 0, 0x6C);
    m_state = 0;
    m_capacity = 0;
    m_bytesToRead = 0;
    m_pMemory = nullptr;
    m_alignmentOffset = 0;
    m_pWaveInstance = 0;
    m_isLast = 0;
    m_pState = &m_state;
    return this;
}

/** WaveBuffer::FreeMemory @ 0x8245BFA0 | size: 0x20 */
void WaveBuffer::FreeMemory() {
    if (m_pMemory != nullptr) {
        XMemFree(m_pMemory, kMemTagWaveData);
    }
}

/** WaveBuffer::Allocate @ 0x8245BFC0 | size: 0x70 */
Result WaveBuffer::Allocate(uint32_t size, bool isLoop) {
    m_pMemory = XMemAlloc(size, kMemTagWaveData);
    if (m_pMemory == nullptr) {
        return kOutOfMemory;
    }
    m_pData = 0;
    m_byteCount = size;
    m_loopCount = isLoop ? 1 : 0;
    m_pContext = ToGuest(&m_pWaveInstance);
    m_capacity = size;
    return kOk;
}

/** LoopBuffer::Destroy @ 0x824584F8 | size: 0xA4 */
void LoopBuffer::Destroy() {
    m_link.m_vtable = kVtableLoopBuffer;
    m_refVtable = kVtableLoopBufferRef;
    m_link.Unlink();
    if (WaveBuffer* buffer = m_pBuffer) {
        buffer->FreeMemory();
        XMemFree(buffer, kMemTagWaveBuffer);
    }
    m_refVtable = kVtableRefCounted;
    m_link.m_vtable = kVtableListNode;
}

/** DeleteLoopBuffer @ 0x82458A88 | size: 0x58 */
LoopBuffer* DeleteLoopBuffer(LoopBuffer* buffer, uint32_t flags) {
    buffer->Destroy();
    if ((flags & 1) != 0) {
        XMemFree(buffer, kMemTagLoopBuffer);
    }
    return buffer;
}

/** DeleteLoopBufferFromRef @ 0x824584F0 | size: 0x8 */
LoopBuffer* DeleteLoopBufferFromRef(void* reference, uint32_t flags) {
    return DeleteLoopBuffer(
        reinterpret_cast<LoopBuffer*>(static_cast<uint8_t*>(reference) -
                                      offsetof(LoopBuffer, m_refVtable)),
        flags);
}

// ── observers ───────────────────────────────────────────────────────────────

/** WaveBankObservable_Attach @ 0x824514E8 | size: 0x8 */
void WaveBankObservable_Attach(void* observable, void* observer) {
    WaveBankFromObservable(observable)->m_observers.PushBack(observer);
}

/** WaveBankObservable_Detach @ 0x824513D0 | size: 0x40 */
void WaveBankObservable_Detach(void* observable, void* observer) {
    ObserverList& observers = WaveBankFromObservable(observable)->m_observers;
    if (ObserverNode* node = observers.Find(observer)) {
        observers.Remove(node);
    }
}

// ── destruction ─────────────────────────────────────────────────────────────

/** WaveBank::DestroyBase @ 0x82456138 | size: 0xE4 */
void WaveBank::DestroyBase() {
    SetWaveBankVtables(this, kVtableWaveBank, kVtableWaveBankLink);
    if (m_link.IsLinked()) {
        m_link.Unlink();
    }
    m_pEngine->DetachWaveBank(this);
    PostNotification(kNotifyWaveBankDestroyed);
    m_preparedWaves.m_vtable = kVtableListNode;
    m_observers.Destroy();
    m_link.m_vtable = kVtableListNode;
}

/** DestroyMemoryWaveBank @ 0x82457DA8 | size: 0x28 */
void DestroyMemoryWaveBank(WaveBank* bank) {
    SetWaveBankVtables(bank, kVtableMemoryWaveBank, kVtableMemoryWaveBankLink);
    bank->DestroyBase();
}

/** DestroyStreamingWaveBank @ 0x82457FB8 | size: 0x38 */
void DestroyStreamingWaveBank(WaveBank* bank) {
    SetWaveBankVtables(bank, kVtableStreamingWaveBank, kVtableStreamingWaveBankLink);
    bank->m_loopBuffers.m_vtable = kVtableListNode;
    bank->DestroyBase();
}

/** DeleteWaveBankBase @ 0x82456220 | size: 0x58 */
WaveBank* DeleteWaveBankBase(WaveBank* bank, uint32_t flags) {
    bank->DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(bank, 0x20848061);
    }
    return bank;
}

/** DeleteMemoryWaveBank @ 0x82457DD8 | size: 0x7C */
WaveBank* DeleteMemoryWaveBank(WaveBank* bank, uint32_t flags) {
    DestroyMemoryWaveBank(bank);
    if ((flags & 1) != 0) {
        XMemFree(bank, 0x2084805F);
    }
    return bank;
}

/** DeleteStreamingWaveBank @ 0x82458638 | size: 0x88 */
WaveBank* DeleteStreamingWaveBank(WaveBank* bank, uint32_t flags) {
    DestroyStreamingWaveBank(bank);
    if ((flags & 1) != 0) {
        XMemFree(bank, 0x2084805B);
    }
    return bank;
}

/** DeleteWaveBankBaseFromLink @ 0x82456130 | size: 0x8 */
WaveBank* DeleteWaveBankBaseFromLink(ListNode* link, uint32_t flags) {
    return DeleteWaveBankBase(WaveBankFromLink(link), flags);
}

/** DeleteMemoryWaveBankFromLink @ 0x82457DD0 | size: 0x8 */
WaveBank* DeleteMemoryWaveBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteMemoryWaveBank(WaveBankFromLink(link), flags);
}

/** DeleteStreamingWaveBankFromLink @ 0x82457FF0 | size: 0x8 */
WaveBank* DeleteStreamingWaveBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteStreamingWaveBank(WaveBankFromLink(link), flags);
}

}  // namespace xact
