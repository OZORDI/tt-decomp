/**
 * xact_sound_bank.cpp — XACT: a sound bank in memory, and the cues that are made from it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#include <cstring>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode            = 0x82003DC8;
constexpr uint32_t kVtableSoundBank           = 0x820044C0;
constexpr uint32_t kVtableSoundBankLink       = 0x82004514;
constexpr uint32_t kVtableMemorySoundBank     = 0x82004520;
constexpr uint32_t kVtableMemorySoundBankLink = 0x82004518;
constexpr uint32_t kVtableSoundBankObservable = 0x820044B8;
constexpr uint32_t kVtableSoundBankObserver   = 0x820044B4;

constexpr uint32_t kVtableCueBase           = 0x82004320;
constexpr uint32_t kVtableCueBaseLink       = 0x82004318;
constexpr uint32_t kVtableSimpleCue         = 0x820043A8;
constexpr uint32_t kVtableSimpleCueLink     = 0x820043A4;
constexpr uint32_t kVtableVariationCue      = 0x82004430;
constexpr uint32_t kVtableVariationCueLink  = 0x8200442C;
constexpr uint32_t kVtableTransitionCue     = 0x82004F60;
constexpr uint32_t kVtableTransitionCueLink = 0x82004F54;
constexpr uint32_t kVtableVariableObserver  = 0x82004F48;
constexpr uint32_t kVtableCueObservable     = 0x82004F58;
constexpr uint32_t kVtableCueObserver       = 0x8200431C;
constexpr uint32_t kVtableCueFade           = 0x82004F4C;

constexpr uint32_t kMemTagSimpleCue     = 0x20848005;
constexpr uint32_t kMemTagVariationCue  = 0x20848006;
constexpr uint32_t kMemTagTransitionCue = 0x20848007;

constexpr uint32_t kSlotDelete           = 0x00;
constexpr uint32_t kSlotObservableAttach = 0x00;
constexpr uint32_t kSlotCuePrepare       = 0x4C;

// In CueData::m_flags.
constexpr uint8_t kCueHasVariations  = 0x01;
constexpr uint8_t kCueHasTransitions = 0x02;

constexpr uint32_t kSimpleCueDataSize  = 5;  // CueData up to its first offset
constexpr uint32_t kComplexCueDataSize = sizeof(CueData);
static_assert(kComplexCueDataSize == 15, "CueData is read from sound bank files");

void InitListNode(ListNode& node, uint32_t vtable) {
    node.m_vtable = vtable;
    node.m_pNext = &node;
    node.m_pPrev = &node;
}

void SetSoundBankVtables(SoundBank* bank, uint32_t main, uint32_t link) {
    bank->m_vtable = main;
    bank->m_observable = kVtableSoundBankObservable;
    bank->m_observer = kVtableSoundBankObserver;
    bank->m_link.m_vtable = link;
}

void SetCueVtables(Cue* cue, uint32_t main, uint32_t link) {
    cue->m_vtable = main;
    cue->m_observable = kVtableCueObservable;
    cue->m_observer = kVtableCueObserver;
    cue->m_link.m_vtable = link;
    cue->m_fade.m_vtable = kVtableCueFade;
}

const SoundBankHeader* GetHeader(SoundBank* bank) {
    return CallSlot<const SoundBankHeader*>(bank, kSlotGetBankHeader);
}

}  // namespace

// ── cues ────────────────────────────────────────────────────────────────────

/** Cue::ConstructBase @ 0x8244ED68 | size: 0x120 */
Cue* Cue::ConstructBase(Engine* engine, SoundBank* bank, CueData* data, uint16_t index) {
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    m_fade.ConstructBase();
    m_pData = data;
    m_pEngine = engine;
    SetCueVtables(this, kVtableCueBase, kVtableCueBaseLink);
    m_pSound = nullptr;
    m_stopMode = kStopModeNone;
    m_observers.Construct();
    m_pBank = bank;
    m_reservedAfterObservers = 0;
    m_pVariation = nullptr;
    m_index = index;
    m_hasChannelMap = 0;
    m_countedInBank = 0;
    InitListNode(m_variables, kVtableListNode);
    m_releaseWhenStopped = 0;
    m_hasChannelMatrix = 0;
    std::memset(&m_channelVolumes, 0, sizeof(m_channelVolumes));
    std::memset(&m_channelMatrix, 0, sizeof(m_channelMatrix));
    CallSlot(&m_pBank->m_observable, kSlotObservableAttach, static_cast<void*>(&m_observer));
    return this;
}

/** Cue::ConstructSimple @ 0x8244F688 | size: 0x70 */
Cue* Cue::ConstructSimple(Engine* engine, SoundBank* bank, CueData* data, uint16_t index) {
    ConstructBase(engine, bank, data, index);
    SetCueVtables(this, kVtableSimpleCue, kVtableSimpleCueLink);
    return this;
}

/** Cue::ConstructVariation @ 0x8244F6F8 | size: 0x70 */
Cue* Cue::ConstructVariation(Engine* engine, SoundBank* bank, CueData* data, uint16_t index) {
    ConstructBase(engine, bank, data, index);
    SetCueVtables(this, kVtableVariationCue, kVtableVariationCueLink);
    return this;
}

/** TransitionCue::Construct @ 0x824565B0 | size: 0xD8 — the original leaves the last two fields as they are. */
TransitionCue* TransitionCue::Construct(Engine* engine, SoundBank* bank, CueData* data, uint16_t index) {
    ConstructBase(engine, bank, data, index);
    SetCueVtables(this, kVtableTransitionCue, kVtableTransitionCueLink);
    m_variableObserver = kVtableVariableObserver;
    m_state = kCueCreated;
    m_isPaused = 0;
    m_pVariable = nullptr;
    m_variableValue = 0.0f;
    m_variableChanged = 0;
    m_playTick = 0;
    m_pausedTime = 0;
    m_pauseTick = 0;
    m_leaveTime = 0;
    m_leaveTimeKnown = 0;
    m_pTransitions = nullptr;
    m_pLeaveMarker = nullptr;
    m_pIntermediate = nullptr;
    m_pNextSound = nullptr;
    m_pPreviousSound = nullptr;
    m_currentEntry = kInvalidIndex;
    m_nextEntry = kInvalidIndex;
    m_pTransition = nullptr;
    m_phase = kPhaseIdle;
    return this;
}

/** Cue::PrepareSound @ 0x82456300 | size: 0x78 — for a cue without data of its own. */
Result Cue::PrepareSound(uint32_t soundOffset) {
    Result result = CallSlot<Result>(this, kSlotPrepareVariables);
    if (result < 0) {
        return result;
    }
    Sound* sound = nullptr;
    result = CreatePreparedSound(soundOffset, &sound, 0);
    if (result >= 0) {
        m_pSound = sound;
    }
    return result;
}

/** Cue::HasInstanceLimit @ 0x8244F778 | size: 0x40 */
bool Cue::HasInstanceLimit() {
    return CallSlot<const InstanceLimit*>(this, kSlotGetLimitData)->m_limit != kUnlimited;
}

/** Cue::UpdateVolume @ 0x8244E610 | size: 0x18 */
void Cue::UpdateVolume() {
    if (m_pSound != nullptr) {
        m_pSound->UpdateVolume();
    }
}

/** Engine::AddCue @ 0x82449B00 | size: 0x30 */
void Engine::AddCue(Cue* cue) {
    cue->m_link.InsertBefore(&m_cues);
}

/** SoundBank::PrepareCue @ 0x8244FAA8 | size: 0x1D8 — the flags are not used. */
Result SoundBank::PrepareCue(uint16_t cueIndex, uint32_t, GuestPtr<Cue>* result) {
    EngineLock lock(m_pEngine);
    Result status = m_pEngine->CheckNotCallback();
    if (status < 0) {
        return status;
    }
    if (result == nullptr) {
        return kInvalidArg;
    }
    if (cueIndex == kInvalidIndex || cueIndex >= GetCueCount()) {
        return kInvalidCueIndex;
    }
    auto* data = CallSlot<CueData*>(this, kSlotGetCueData, cueIndex);
    Cue* cue = nullptr;
    if ((data->m_flags & kCueHasTransitions) != 0) {
        if (auto* memory = static_cast<TransitionCue*>(XMemAlloc(sizeof(TransitionCue), kMemTagTransitionCue))) {
            cue = memory->Construct(m_pEngine, this, data, cueIndex);
        }
    } else if ((data->m_flags & kCueHasVariations) != 0) {
        if (auto* memory = static_cast<Cue*>(XMemAlloc(sizeof(Cue), kMemTagVariationCue))) {
            cue = memory->ConstructVariation(m_pEngine, this, data, cueIndex);
        }
    } else {
        if (auto* memory = static_cast<Cue*>(XMemAlloc(sizeof(Cue), kMemTagSimpleCue))) {
            cue = memory->ConstructSimple(m_pEngine, this, data, cueIndex);
        }
    }
    if (cue == nullptr) {
        return kOutOfMemory;
    }
    status = CallSlot<Result>(cue, kSlotCuePrepare, 0, 0);
    if (status < 0) {
        CallSlot(&cue->m_link, kSlotDelete, 1u);
        return status;
    }
    *result = cue;
    m_pEngine->AddCue(cue);
    return status;
}

/** SoundBank::PrepareSound @ 0x824501D0 | size: 0xF0 — a cue for one sound of the bank that needs no cue data. */
Result SoundBank::PrepareSound(uint32_t soundOffset, GuestPtr<Cue>* result) {
    auto* cue = static_cast<Cue*>(XMemAlloc(sizeof(Cue), kMemTagSimpleCue));
    if (cue == nullptr) {
        return kOutOfMemory;
    }
    cue->ConstructSimple(m_pEngine, this, nullptr, kInvalidIndex);
    const Result status = cue->PrepareSound(soundOffset);
    if (status < 0) {
        CallSlot(&cue->m_link, kSlotDelete, 1u);
        return status;
    }
    *result = cue;
    m_pEngine->AddCue(cue);
    return status;
}

// ── every sound bank ────────────────────────────────────────────────────────

/** SoundBank::ConstructBase @ 0x82450518 | size: 0xB0 */
SoundBank* SoundBank::ConstructBase(Engine* engine) {
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    SetSoundBankVtables(this, kVtableSoundBank, kVtableSoundBankLink);
    m_pEngine = engine;
    m_observers.Construct();
    m_pWaveBanks = nullptr;
    m_pInstanceCounts = nullptr;
    return this;
}

/** SoundBank::GetCueCount @ 0x8244F7C8 | size: 0x60 */
uint16_t SoundBank::GetCueCount() {
    const uint16_t simpleCueCount = GetHeader(this)->m_simpleCueCount;
    return static_cast<uint16_t>(simpleCueCount + GetHeader(this)->m_complexCueCount);
}

/** SoundBank::CreateInstanceCounts @ 0x824502C0 | size: 0xC8 */
Result SoundBank::CreateInstanceCounts() {
    const uint16_t simpleCueCount = GetHeader(this)->m_simpleCueCount;
    if (static_cast<uint16_t>(simpleCueCount + GetHeader(this)->m_complexCueCount) == 0) {
        return kOk;
    }
    auto* counts = static_cast<int32_t*>(XMemAlloc(GetCueCount() * sizeof(int32_t), kMemTagGeneral));
    if (counts == nullptr) {
        return kOutOfMemory;
    }
    std::memset(counts, 0, GetCueCount() * sizeof(int32_t));
    m_pInstanceCounts = counts;
    return kOk;
}

/** SoundBank::GetSoundRpcTableSize @ 0x8244F450 | size: 0x40 */
uint16_t SoundBank::GetSoundRpcTableSize(const uint8_t* soundData) {
    const uint8_t flags = soundData[0];
    if ((flags & (kSoundHasSoundRpc | kSoundHasTrackRpc)) == 0) {
        return 0;
    }
    return ReadBigEndian<uint16_t>(soundData + ((flags & kSoundHasTracks) != 0 ? 0x0A : 0x0C));
}

// ── a sound bank in memory ──────────────────────────────────────────────────

/** MemorySoundBank::Construct @ 0x82450830 | size: 0x78 */
MemorySoundBank* MemorySoundBank::Construct(Engine* engine) {
    ConstructBase(engine);
    SetSoundBankVtables(this, kVtableMemorySoundBank, kVtableMemorySoundBankLink);
    m_ownsMemory = 0;
    m_memoryAttributes = 0;
    m_pHeader = nullptr;
    m_size = 0;
    return this;
}

/** MemorySoundBank::Load @ 0x82450C78 | size: 0xF0 */
Result MemorySoundBank::Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes) {
    m_ownsMemory = ownsMemory;
    m_memoryAttributes = memoryAttributes;
    m_size = size;
    m_pHeader = static_cast<SoundBankHeader*>(data);
    if (GetHeader(this)->m_waveBankCount != 0) {
        m_pWaveBanks = static_cast<GuestPtr<WaveBank>*>(
            XMemAlloc(GetHeader(this)->m_waveBankCount * sizeof(GuestPtr<WaveBank>), kMemTagGeneral));
        if (m_pWaveBanks == nullptr) {
            return kOutOfMemory;
        }
        for (uint16_t i = 0; i < GetHeader(this)->m_waveBankCount; ++i) {
            m_pWaveBanks[i] = nullptr;
        }
    }
    return CreateInstanceCounts();
}

/** MemorySoundBank::GetBankHeader @ 0x82450920 | size: 0x8 */
SoundBankHeader* MemorySoundBank::GetBankHeader() {
    return m_pHeader;
}

/** MemorySoundBank::GetData @ 0x82451170 | size: 0x40 — what lies at an offset of the file. */
void* MemorySoundBank::GetData(uint32_t offset) {
    return CallSlot<uint8_t*>(this, kSlotGetBankHeader) + offset;
}

/** MemorySoundBank::GetSimpleCues @ 0x82450928 | size: 0x60 */
uint8_t* MemorySoundBank::GetSimpleCues() {
    auto* file = CallSlot<uint8_t*>(this, kSlotGetBankHeader);
    return file + GetHeader(this)->m_simpleCuesOffset;
}

/** MemorySoundBank::GetComplexCues @ 0x82450988 | size: 0x60 */
uint8_t* MemorySoundBank::GetComplexCues() {
    auto* file = CallSlot<uint8_t*>(this, kSlotGetBankHeader);
    return file + GetHeader(this)->m_complexCuesOffset;
}

/** MemorySoundBank::GetCueData @ 0x824510E8 | size: 0x88 — the simple cues have the first numbers. */
CueData* MemorySoundBank::GetCueData(uint16_t cueIndex) {
    if (cueIndex < GetHeader(this)->m_simpleCueCount) {
        return reinterpret_cast<CueData*>(GetSimpleCues() + cueIndex * kSimpleCueDataSize);
    }
    uint8_t* complexCues = GetComplexCues();
    return reinterpret_cast<CueData*>(complexCues +
                                      (cueIndex - GetHeader(this)->m_simpleCueCount) * kComplexCueDataSize);
}

/** MemorySoundBank::GetWaveBankNames @ 0x824509E8 | size: 0x60 */
char* MemorySoundBank::GetWaveBankNames() {
    auto* file = CallSlot<char*>(this, kSlotGetBankHeader);
    return file + GetHeader(this)->m_waveBankNamesOffset;
}

/** MemorySoundBank::GetCueHashTable @ 0x82450A48 | size: 0x60 */
BigEndian<uint16_t>* MemorySoundBank::GetCueHashTable() {
    auto* file = CallSlot<uint8_t*>(this, kSlotGetBankHeader);
    return reinterpret_cast<BigEndian<uint16_t>*>(file + GetHeader(this)->m_cueHashOffset);
}

/** MemorySoundBank::GetCueNameEntry @ 0x82450AA8 | size: 0x60 */
NameEntry* MemorySoundBank::GetCueNameEntry(uint16_t index) {
    auto* file = CallSlot<uint8_t*>(this, kSlotGetBankHeader);
    return reinterpret_cast<NameEntry*>(file + GetHeader(this)->m_cueNamesOffset + index * sizeof(NameEntry));
}

/** MemorySoundBank::GetNameOfCue @ 0x82450B08 | size: 0x58 */
const char* MemorySoundBank::GetNameOfCue(uint16_t cueIndex) {
    const auto* entry = CallSlot<const NameEntry*>(this, kSlotGetCueNameEntry, cueIndex);
    return CallSlot<const char*>(this, kSlotGetCueName, static_cast<uint32_t>(entry->m_nameOffset));
}

/** MemorySoundBank::GetCueIndexOfName @ 0x82450B78 | size: 0x68 — the names follow the hash table, in the order of the cues. */
uint16_t MemorySoundBank::GetCueIndexOfName(const NameEntry* entry) {
    const auto* hashTable = CallSlot<const uint8_t*>(this, kSlotGetCueHashTable);
    const auto* names = hashTable + GetHeader(this)->m_nameHashSize * sizeof(uint16_t);
    return static_cast<uint16_t>(static_cast<uint32_t>(reinterpret_cast<const uint8_t*>(entry) - names) /
                                 sizeof(NameEntry));
}

/** MemorySoundBank::IsValidNameEntry @ 0x82450B60 | size: 0x18 */
int32_t MemorySoundBank::IsValidNameEntry(int32_t index) {
    return index != -1 ? 1 : 0;
}

// ── tracks and events ───────────────────────────────────────────────────────

/** MemorySoundBank::GetTrack @ 0x824508B0 | size: 0x70 — the tracks follow the tables of the sound. */
TrackData* MemorySoundBank::GetTrack(uint32_t soundOffset, uint8_t index) {
    auto* sound = CallSlot<uint8_t*>(this, kSlotGetSound, soundOffset);
    const uint16_t rpcTableSize = GetSoundRpcTableSize(sound);
    const uint16_t dspTableSize = GetSoundDspTableSize(sound);
    return reinterpret_cast<TrackData*>(sound + 10 + index * sizeof(TrackData) + dspTableSize + rpcTableSize);
}

/** MemorySoundBank::FirstEvent @ 0x82450D68 | size: 0x68 — a list of events starts with their number. */
EventData* MemorySoundBank::FirstEvent(EventIterator* iterator) {
    const uint32_t offset = iterator->m_trackOffset;
    iterator->m_eventOffset = offset + 1;
    iterator->m_eventCount = CallSlot<const uint8_t*>(this, kSlotGetBankHeader)[offset];
    iterator->m_index = 0;
    const uint32_t eventOffset = iterator->m_eventOffset;
    return reinterpret_cast<EventData*>(CallSlot<uint8_t*>(this, kSlotGetBankHeader) + eventOffset);
}

/** MemorySoundBank::NextEvent @ 0x82450DD0 | size: 0x318 — null after the last one. */
EventData* MemorySoundBank::NextEvent(EventIterator* iterator) {
    constexpr uint32_t kListHeaderSize = 8;  // of the waves or variables to choose from
    constexpr uint32_t kWaveChoiceSize = 5;
    constexpr uint32_t kConditionSize  = 6;

    const auto* event = reinterpret_cast<const EventData*>(CallSlot<const uint8_t*>(this, kSlotGetBankHeader) +
                                                           iterator->m_eventOffset);
    // Skips a list that starts `offset` bytes after the event.
    const auto skipList = [this, iterator](uint32_t offset, uint32_t entrySize) {
        iterator->m_eventOffset += offset;
        const uint8_t* list = CallSlot<const uint8_t*>(this, kSlotGetBankHeader) + iterator->m_eventOffset;
        iterator->m_eventOffset += kListHeaderSize + ReadBigEndian<uint16_t>(list + 2) * entrySize;
    };
    switch (event->Type()) {
        case 0x00: iterator->m_eventOffset += 0x08; break;
        case 0x01: iterator->m_eventOffset += 0x0B; break;
        case 0x02: iterator->m_eventOffset += 0x0F; break;
        case 0x03: skipList(0x08, kWaveChoiceSize); break;
        case 0x04: iterator->m_eventOffset += 0x12; break;
        case 0x05: iterator->m_eventOffset += 0x16; break;
        case 0x06: skipList(0x0F, kWaveChoiceSize); break;
        case 0x07: iterator->m_eventOffset += 0x16; break;
        case 0x08: iterator->m_eventOffset += 0x16; break;
        case 0x09: iterator->m_eventOffset += 0x0B; break;
        case 0x0A: iterator->m_eventOffset += 0x2D; break;
        case 0x0B: skipList(0x29, kConditionSize); break;
        case 0x0C: iterator->m_eventOffset += 0x2A; break;
        case 0x0D: iterator->m_eventOffset += 0x12; break;
        case 0x0E: iterator->m_eventOffset += 0x0D; break;
        case 0x0F: iterator->m_eventOffset += 0x16; break;
        case 0x10: iterator->m_eventOffset += 0x1A; break;
        case 0x11: iterator->m_eventOffset += 0x1A; break;
        case 0x12: iterator->m_eventOffset += 0x0F; break;
        case 0x13: iterator->m_eventOffset += 0x0B; break;
        case 0x14: skipList(0x07, kConditionSize); break;
        default: break;
    }
    if (++iterator->m_index == iterator->m_eventCount) {
        return nullptr;
    }
    const uint32_t eventOffset = iterator->m_eventOffset;
    return reinterpret_cast<EventData*>(CallSlot<uint8_t*>(this, kSlotGetBankHeader) + eventOffset);
}

}  // namespace xact
