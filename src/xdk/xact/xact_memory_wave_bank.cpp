/**
 * xact_memory_wave_bank.cpp — XACT: what all wave banks have in common, and a wave bank in memory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include "xdk/xact/xact_memory_wave_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode           = 0x82003DC8;
constexpr uint32_t kVtableWaveBank           = 0x82004F10;
constexpr uint32_t kVtableWaveBankLink       = 0x82004F0C;
constexpr uint32_t kVtableWaveBankObservable = 0x82004FE8;
constexpr uint32_t kVtableMemoryWaveBank     = 0x82004FF0;
constexpr uint32_t kVtableMemoryWaveBankLink = 0x82004FE4;
constexpr uint32_t kVtableInMemoryWaveBank     = 0x82004578;
constexpr uint32_t kVtableInMemoryWaveBankLink = 0x82004574;

constexpr uint32_t kMemTagMemoryWaveInstance = 0x2084801A;
constexpr uint32_t kMemTagInMemoryWaveBank   = 0x2084801C;

constexpr uint32_t kSlotDelete = 0x00;

constexpr uint32_t kBankInUse    = 1;
constexpr uint32_t kBankPrepared = 2;

void InitListNode(ListNode& node) {
    node.m_vtable = kVtableListNode;
    node.m_pNext = &node;
    node.m_pPrev = &node;
}

void SetVtables(WaveBank* bank, uint32_t main, uint32_t link) {
    bank->m_vtable = main;
    bank->m_observable = kVtableWaveBankObservable;
    bank->m_link.m_vtable = link;
}

/** WaveBank::ConstructMemory @ 0x82457D50 | size: 0x58 */
WaveBank* ConstructMemory(WaveBank* bank, Engine* engine) {
    bank->ConstructBase(engine);
    SetVtables(bank, kVtableMemoryWaveBank, kVtableMemoryWaveBankLink);
    return bank;
}

}  // namespace

// ── every wave bank ─────────────────────────────────────────────────────────

/** WaveBank::ConstructBase @ 0x82456090 | size: 0xA0 */
WaveBank* WaveBank::ConstructBase(Engine* engine) {
    InitListNode(m_link);
    SetVtables(this, kVtableWaveBank, kVtableWaveBankLink);
    m_pEngine = engine;
    m_observers.Construct();
    InitListNode(m_preparedWaves);
    m_isPrepared = 0;
    return this;
}

/** WaveBank::GetState @ 0x82455D50 | size: 0x70 */
Result WaveBank::GetState(uint32_t* state) {
    EngineLock lock(m_pEngine);
    *state = m_observers.m_count != 0 ? kBankInUse : 0;
    *state |= m_isPrepared != 0 ? kBankPrepared : 0;
    return kOk;
}

/** WaveBank::Destroy @ 0x82455DC0 | size: 0xF0 */
Result WaveBank::Destroy() {
    EngineLock lock(m_pEngine);
    const Result result = m_pEngine->CheckNotCallback();
    if (result < 0) {
        return result;
    }
    // Every sound bank and every wave detaches itself.
    while (m_observers.m_count != 0) {
        void* observer = m_observers.m_pHead != nullptr ? m_observers.m_pHead->m_pObject.Get() : nullptr;
        CallSlot(observer, 0, static_cast<void*>(&m_observable));
    }
    ListNode* next = nullptr;
    for (ListNode* link = m_preparedWaves.m_pNext; link != &m_preparedWaves; link = next) {
        next = link->m_pNext;
        CallSlot(link, kSlotDelete, 1u);
    }
    CallSlot(&m_link, kSlotDelete, 1u);
    return result;
}

/** WaveBank::CheckWaveEnds @ 0x82456030 | size: 0x50 */
void WaveBank::CheckWaveEnds() {
    ListNode* next = nullptr;
    for (ListNode* link = m_preparedWaves.m_pNext; link != &m_preparedWaves; link = next) {
        next = link->m_pNext;
        reinterpret_cast<WaveInstanceBase*>(link)->CheckEnd();
    }
}

/** WaveBank::PrepareMemoryWave @ 0x82457E58 | size: 0xA0 */
Result WaveBank::PrepareMemoryWave(uint16_t index, ScheduledEvent* playEvent, GuestPtr<MemoryWaveInstance>* result) {
    if (index >= CallSlot<uint32_t>(this, kSlotGetWaveCount)) {
        return kInvalidWaveIndex;
    }
    auto* instance = static_cast<MemoryWaveInstance*>(XMemAlloc(sizeof(MemoryWaveInstance), kMemTagMemoryWaveInstance));
    if (instance == nullptr) {
        return kOutOfMemory;
    }
    *result = instance->Construct(m_pEngine, this, index, playEvent);
    return kOk;
}

/** WaveEntry::GetStreamLoops @ 0x82455C70 | size: 0x60 — the loops of XMA streams; without streams it does nothing. */
void WaveEntry::GetStreamLoops(WaveLoop* loops, int32_t count) const {
    const BigEndian<uint32_t>* packed = &m_loopStart;
    for (int32_t i = 0; i < count; ++i) {
        loops[i].m_start = packed[0];
        loops[i].m_length = packed[1] >> 4;
        loops[i].m_subframeEnd = static_cast<uint8_t>(packed[1] >> 2 & 3);
        loops[i].m_subframeSkip = static_cast<uint8_t>((packed[1] & 3) + 1);
        packed += 2;
    }
}

// ── a bank in memory ────────────────────────────────────────────────────────

/** InMemoryWaveBank::Construct @ 0x82451208 | size: 0x70 */
InMemoryWaveBank* InMemoryWaveBank::Construct(Engine* engine) {
    ConstructMemory(Bank(), engine);
    SetVtables(Bank(), kVtableInMemoryWaveBank, kVtableInMemoryWaveBankLink);
    m_ownsMemory = 0;
    m_memoryAttributes = 0;
    m_size = 0;
    m_pEntries = nullptr;
    m_pWaves = nullptr;
    return this;
}

/** InMemoryWaveBank::Load @ 0x824512C0 | size: 0x58 */
Result InMemoryWaveBank::Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes) {
    auto* file = static_cast<uint8_t*>(data);
    m_ownsMemory = ownsMemory;
    m_memoryAttributes = memoryAttributes;
    m_size = size;
    m_pHeader = static_cast<WaveBankHeader*>(data);
    m_pBankData = reinterpret_cast<WaveBankData*>(file + m_pHeader->m_bankData.m_offset);
    m_pWaves = file + m_pHeader->m_waves.m_offset;
    m_pEntries = reinterpret_cast<WaveEntry*>(file + m_pHeader->m_entries.m_offset);
    Bank()->SetPrepared();
    return kOk;
}

/** DeleteInMemoryWaveBank @ 0x82451450 | size: 0x98 */
InMemoryWaveBank* DeleteInMemoryWaveBank(InMemoryWaveBank* bank, uint32_t flags) {
    SetVtables(bank->Bank(), kVtableInMemoryWaveBank, kVtableInMemoryWaveBankLink);
    if (bank->m_ownsMemory != 0) {
        XMemFree(bank->m_pHeader, bank->m_memoryAttributes);
    }
    DestroyMemoryWaveBank(bank->Bank());
    if ((flags & 1) != 0) {
        XMemFree(bank, kMemTagInMemoryWaveBank);
    }
    return bank;
}

/** DeleteInMemoryWaveBankFromLink @ 0x82451278 | size: 0x8 */
InMemoryWaveBank* DeleteInMemoryWaveBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteInMemoryWaveBank(
        reinterpret_cast<InMemoryWaveBank*>(reinterpret_cast<uint8_t*>(link) - offsetof(WaveBank, m_link)), flags);
}

/** InMemoryWaveBank::GetWaveEntry @ 0x82451280 | size: 0x20 */
WaveEntry* InMemoryWaveBank::GetWaveEntry(uint16_t index) {
    return &m_pEntries[index];
}

/** InMemoryWaveBank::GetName @ 0x82451410 | size: 0x10 */
char* InMemoryWaveBank::GetName() {
    return m_pBankData->m_name;
}

/** InMemoryWaveBank::GetWaveCount @ 0x82451440 | size: 0x10 */
uint32_t InMemoryWaveBank::GetWaveCount() {
    return m_pBankData->m_entryCount;
}

/** InMemoryWaveBank::GetVersion @ 0x82451420 | size: 0x10 */
uint32_t InMemoryWaveBank::GetVersion() {
    return m_pHeader->m_version;
}

/** InMemoryWaveBank::GetSignature @ 0x82451430 | size: 0x10 */
uint32_t InMemoryWaveBank::GetSignature() {
    return m_pHeader->m_signature;
}

/** InMemoryWaveBank::GetBuildTime @ 0x824512B0 | size: 0x10 */
BigEndian<uint32_t>* InMemoryWaveBank::GetBuildTime() {
    return m_pBankData->m_buildTime;
}

/** InMemoryWaveBank::GetFlags @ 0x824512A0 | size: 0x10 */
uint32_t InMemoryWaveBank::GetFlags() {
    return m_pBankData->m_flags;
}

/** InMemoryWaveBank::ReadWaveData @ 0x82451318 | size: 0xB8 — a PCM wave without a loop gets one of its whole length. */
Result InMemoryWaveBank::ReadWaveData(uint16_t index, WaveBuffer* buffer) {
    const auto* entry = CallSlot<const WaveEntry*>(this, kSlotGetWaveEntry, index);
    buffer->m_pData = m_pWaves.m_address + entry->m_playOffset;
    buffer->m_byteCount = entry->m_playLength;
    if ((entry->m_format & 1) == kFormatXma) {
        entry->GetStreamLoops(buffer->m_loops, 1);
        return kOk;
    }
    buffer->m_loops[0].m_start = entry->m_loopStart;
    if (entry->m_loopStart == 0 && entry->m_loopLength == 0) {
        buffer->m_loops[0].m_length = entry->m_playLength;
    } else {
        buffer->m_loops[0].m_length = entry->m_loopLength;
    }
    return kOk;
}

}  // namespace xact
