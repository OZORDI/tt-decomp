/**
 * msg_xact_selector.cpp — XACT: the tables that choose the sound of a cue, and which wave banks a sound needs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include <cstring>

#include "game/network/msg_xact_bank.hpp"
#include "game/network/msg_xact_cue.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableSelector        = 0x820054B8;
constexpr uint32_t kVtableTransitionTable = 0x820054BC;
constexpr uint32_t kMemTagTransitionTable = 0x2084802D;
constexpr uint32_t kMemTagSelector        = 0x20848017;

// VariationSelector::Layout. Each number is also the kind of entry in the table.
constexpr uint32_t kLayoutWave  = 0;  // WaveChoice
constexpr uint32_t kLayoutRange = 3;  // VariationRange

#pragma pack(push, 1)
struct WaveChoice {
    BigEndian<uint16_t> m_waveIndex;  // +0x00
    uint8_t  m_waveBank;   // +0x02
    uint8_t  m_reservedBeforeWeight;  // +0x03  not read, purpose unknown
    uint8_t  m_weight;     // +0x04
};

// Follows the header of an event that plays one of several waves.
struct WaveChoiceList {
    uint8_t    m_layoutAndMode[2];  // +0x00  see VariationSelector::Construct
    BigEndian<uint16_t> m_count;  // +0x02
    uint8_t    m_reservedAfterCount[4];  // +0x04  not read, purpose unknown
    WaveChoice m_choices[1];  // +0x08
};
#pragma pack(pop)

uint32_t GetEntrySize(uint32_t layout) {
    switch (layout) {
        case kLayoutWave:
            return sizeof(WaveChoice);
        case 1:
        case 2:
            return 6;
        case kLayoutRange:
            return sizeof(VariationRange);
        default:
            return 3;
    }
}

void SwapEntries(uint8_t* entries, uint32_t size, uint32_t a, uint32_t b) {
    uint8_t saved[sizeof(VariationRange)];
    std::memcpy(saved, entries + a * size, size);
    std::memcpy(entries + a * size, entries + b * size, size);
    std::memcpy(entries + b * size, saved, size);
}

}  // namespace

// ── choice of an entry ──────────────────────────────────────────────────────

/** VariationSelector::Construct @ 0x8245B110 | size: 0xE0 */
VariationSelector* VariationSelector::Construct(Engine* engine, void* table) {
    // The table starts with a word: entry count in the low half, selection
    // mode in bits 16..18 and entry layout in bits 19..21.
    const uint32_t header = ReadBigEndian<uint32_t>(table);
    m_pEngine = engine;
    m_pTable = table;
    m_totalWeight = 0;
    m_vtable = kVtableSelector;
    const uint32_t layout = (header >> 19) & 7;
    const uint32_t mode = (header >> 16) & 7;
    if (layout == 3 || (mode != 2 && mode != 3)) {
        return this;
    }
    const auto* entries = static_cast<const uint8_t*>(table) + 8;
    const auto count = static_cast<uint16_t>(header);
    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t weight = layout == 0 ? entries[i * 5 + 4] : entries[i * 6 + 5];
        m_totalWeight += weight + 1;
    }
    return this;
}

/** VariationSelector::Destroy @ 0x8245A828 | size: 0x10 */
void VariationSelector::Destroy() {
    m_vtable = kVtableSelector;
}

/** VariationSelector::Delete @ 0x8245AA78 | size: 0x50 */
VariationSelector* VariationSelector::Delete(uint32_t flags) {
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagSelector);
    }
    return this;
}

/**
 * VariationSelector::Select @ 0x8245B3E0 | size: 0x70
 * The original has an error path (0x8AC70014) for "nothing selected", but it
 * compares the zero-extended index with -1, so it is never taken.
 */
Result VariationSelector::Select(uint32_t* soundOffset) {
    const auto index = ChooseEntry();
    const auto* entry = static_cast<const uint8_t*>(m_pTable.Get()) + 8 + index * 6;
    *soundOffset = ReadBigEndian<uint32_t>(entry);
    return kOk;
}

/** VariationSelector::SelectWave @ 0x8245B370 | size: 0x70 — for a table of waves; it cannot fail either. */
Result VariationSelector::SelectWave(uint16_t* waveIndex, uint8_t* waveBank) {
    const auto index = ChooseEntry();
    const WaveChoice& choice = reinterpret_cast<const WaveChoice*>(GetEntries())[index];
    *waveIndex = choice.m_waveIndex;
    *waveBank = choice.m_waveBank;
    return kOk;
}

/**
 * VariationSelector::EntryMatches @ 0x8245AC18 | size: 0x58
 * Whether an entry is still a valid choice for the value. Entries without
 * m_stayInRange always ask for a new choice.
 */
bool VariationSelector::EntryMatches(uint16_t index, float value) {
    const VariationRange& entry = Ranges()[index];
    return entry.m_stayInRange != 0 && value >= entry.m_min && value <= entry.m_max;
}

/**
 * VariationSelector::SelectByValue @ 0x8245AAC8 | size: 0x150
 * Picks one of the entries whose range contains the value at random. Without
 * a match both outputs are set to -1.
 */
Result VariationSelector::SelectByValue(float value, uint16_t* index, uint32_t* soundOffset) {
    *soundOffset = 0xFFFFFFFF;
    *index = kInvalidIndex;
    const auto count = static_cast<uint16_t>(ReadBigEndian<uint32_t>(m_pTable.Get()));
    auto* matches = static_cast<uint16_t*>(rage_Alloc(count * sizeof(uint16_t)));
    if (matches == nullptr) {
        return kOutOfMemory;
    }
    const VariationRange* ranges = Ranges();
    uint16_t matchCount = 0;
    for (uint16_t i = 0; i < count; ++i) {
        if (ranges[i].m_min <= value && ranges[i].m_max >= value) {
            matches[matchCount++] = i;
        }
    }
    if (matchCount != 0) {
        const uint16_t chosen = matches[m_pEngine->Random(0, matchCount - 1)];
        *soundOffset = ranges[chosen].m_soundOffset;
        *index = chosen;
    }
    rage_free(matches);
    return kOk;
}

/**
 * VariationSelector::ChooseEntry @ 0x8245B1F0 | size: 0x17C
 * The number of the last entry is kept in the table itself, 0xFFFF before the first choice.
 */
uint16_t VariationSelector::ChooseEntry() {
    BigEndian<uint16_t>& last = static_cast<VariationTableHeader*>(m_pTable.Get())->m_lastEntry;
    const uint32_t count = GetCount();
    const auto next = static_cast<uint16_t>(last < static_cast<int32_t>(count) - 1 ? last + 1 : 0);
    uint16_t chosen = kInvalidIndex;
    switch (static_cast<SelectionMode>(GetHeader()->Mode())) {
        case kSelectInOrder:
            chosen = next;
            break;
        case kSelectInOrderFromRandom:
            chosen = last == kInvalidIndex ? static_cast<uint16_t>(m_pEngine->RandomUnsigned(0, count - 1)) : next;
            break;
        case kSelectRandom:
            chosen = ChooseByWeight();
            break;
        case kSelectRandomNoRepeat:
            do {
                chosen = ChooseByWeight();
            } while (chosen == last);
            break;
        case kSelectShuffled:
            chosen = next;
            if (chosen == 0) {
                Shuffle();
            }
            break;
    }
    last = chosen;
    return chosen;
}

/** VariationSelector::ChooseByWeight @ 0x8245AE48 | size: 0xE0 */
uint16_t VariationSelector::ChooseByWeight() {
    const uint32_t target = m_pEngine->RandomUnsigned(1, m_totalWeight);
    const uint8_t* entries = GetEntries();
    uint32_t sum = 0;
    auto index = static_cast<uint16_t>(GetCount() - 1);
    for (; index != 0; --index) {
        sum += (GetHeader()->Layout() == kLayoutWave ? entries[index * 5 + 4] : entries[index * 6 + 5]) + 1;
        if (target <= sum) {
            break;
        }
    }
    return index;
}

/**
 * VariationSelector::Shuffle @ 0x8245AF28 | size: 0x1C0
 * Puts the entries into a new order, in which the one that was last does not come first.
 */
void VariationSelector::Shuffle() {
    const uint32_t count = GetCount();
    if (count <= 2) {
        return;
    }
    uint8_t* entries = GetEntries();
    const uint32_t entrySize = GetEntrySize(GetHeader()->Layout());
    uint32_t previousLast = count - 1;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t other = m_pEngine->RandomUnsigned(0, count - 1) & 0xFFFF;
        if (other == previousLast) {
            previousLast = i;
        } else if (i == previousLast) {
            previousLast = other;
        }
        if (i != other) {
            SwapEntries(entries, entrySize, i, other);
        }
    }
    if (previousLast == 0) {
        SwapEntries(entries, entrySize, 0, (m_pEngine->RandomUnsigned(0, count - 2) + 1) & 0xFFFF);
    }
}

// ── wave banks ──────────────────────────────────────────────────────────────

/** VariationSelector::UsesWaveBank @ 0x8245B0E8 | size: 0x28 */
bool VariationSelector::UsesWaveBank(SoundBank* soundBank, const WaveBank* bank) {
    const uint32_t layout = GetHeader()->Layout();
    if (layout == kLayoutWave) {
        return WavesUseWaveBank(soundBank, bank);
    }
    return layout == 1 ? SoundsUseWaveBank(soundBank, bank) : RangesUseWaveBank(soundBank, bank);
}

/** VariationSelector::WavesUseWaveBank @ 0x8245AC70 | size: 0xA0 */
bool VariationSelector::WavesUseWaveBank(SoundBank* soundBank, const WaveBank* bank) {
    const auto* choices = reinterpret_cast<const WaveChoice*>(GetEntries());
    for (uint16_t i = 0; i < GetCount(); ++i) {
        if (soundBank->GetWaveBank(choices[i].m_waveBank) == bank) {
            return true;
        }
    }
    return false;
}

/** VariationSelector::SoundsUseWaveBank @ 0x8245AD10 | size: 0xA0 */
bool VariationSelector::SoundsUseWaveBank(SoundBank* soundBank, const WaveBank* bank) {
    for (uint16_t i = 0; i < GetCount(); ++i) {
        const auto soundOffset = ReadBigEndian<uint32_t>(GetEntries() + i * 6);
        if (SoundUsesWaveBank(soundBank, bank, soundOffset)) {
            return true;
        }
    }
    return false;
}

/** VariationSelector::RangesUseWaveBank @ 0x8245ADB0 | size: 0x98 */
bool VariationSelector::RangesUseWaveBank(SoundBank* soundBank, const WaveBank* bank) {
    for (uint16_t i = 0; i < GetCount(); ++i) {
        if (SoundUsesWaveBank(soundBank, bank, Ranges()[i].m_soundOffset)) {
            return true;
        }
    }
    return false;
}

/**
 * VariationSelector::SoundUsesWaveBank @ 0x8245A8D0 | size: 0x1A8
 * Within a track, the last event that plays a wave decides.
 */
bool VariationSelector::SoundUsesWaveBank(SoundBank* soundBank, const WaveBank* bank, uint32_t soundOffset) {
    const auto* sound = CallSlot<const SoundData*>(soundBank, kSlotGetSound, soundOffset);
    if ((sound->m_flags & kSoundHasTracks) == 0) {
        return soundBank->GetWaveBank(reinterpret_cast<const uint8_t*>(sound)[0x0B]) == bank;
    }
    bool isUsed = false;
    for (uint8_t i = 0; i < sound->m_trackCount && !isUsed; ++i) {
        const auto* track = CallSlot<const TrackData*>(soundBank, kSlotGetTrack, soundOffset, static_cast<uint32_t>(i));
        SoundBank::EventIterator iterator = {track->m_eventOffset, 0, 0};
        const auto* event = CallSlot<const EventData*>(soundBank, kSlotFirstEvent, &iterator);
        while (event != nullptr) {
            const auto* data = reinterpret_cast<const uint8_t*>(event);
            switch (event->Type()) {
                case 1:
                case 2:
                case 4:
                    isUsed = soundBank->GetWaveBank(data[9]) == bank;
                    break;
                case 3:
                case 5:
                case 6:
                    isUsed = ChoicesUseWaveBank(data + 8, soundBank, bank);
                    break;
                default:
                    break;
            }
            event = CallSlot<const EventData*>(soundBank, kSlotNextEvent, &iterator);
        }
    }
    return isUsed;
}

/** VariationSelector::ChoicesUseWaveBank @ 0x8245A838 | size: 0x94 */
bool VariationSelector::ChoicesUseWaveBank(const void* choices, SoundBank* soundBank, const WaveBank* bank) {
    const auto* list = static_cast<const WaveChoiceList*>(choices);
    for (uint16_t i = 0; i < list->m_count; ++i) {
        if (soundBank->GetWaveBank(list->m_choices[i].m_waveBank) == bank) {
            return true;
        }
    }
    return false;
}

/**
 * SoundBank::GetWaveBank @ 0x82450090 | size: 0x94
 * Finds a wave bank by its name on first use, and observes it. Null when it is not loaded.
 */
WaveBank* SoundBank::GetWaveBank(uint8_t index) {
    constexpr uint32_t kNameSize = 64;

    if (m_pWaveBanks[index] != nullptr) {
        return m_pWaveBanks[index];
    }
    const char* names = CallSlot<const char*>(this, kSlotGetWaveBankNames);
    WaveBank* bank = m_pEngine->FindWaveBank(names + index * kNameSize);
    if (bank != nullptr) {
        CallSlot(&bank->m_observable, 0, static_cast<void*>(&m_observer));
        m_pWaveBanks[index] = bank;
    }
    return bank;
}

/** Engine::FindWaveBank @ 0x82448950 | size: 0xA8 — only among those that are ready. */
WaveBank* Engine::FindWaveBank(const char* name) {
    for (ListNode* link = m_waveBanks.m_pNext; link != &m_waveBanks; link = link->m_pNext) {
        auto* bank = reinterpret_cast<WaveBank*>(reinterpret_cast<uint8_t*>(link) - offsetof(WaveBank, m_link));
        if (bank->m_isPrepared != 0 && NamesEqual(CallSlot<const char*>(bank, kSlotGetWaveBankName), name)) {
            return bank;
        }
    }
    return nullptr;
}

// ── transitions ─────────────────────────────────────────────────────────────

/** TransitionTable::Construct @ 0x8245B450 | size: 0x18 */
TransitionTable* TransitionTable::Construct(void* data, uint16_t rowCount) {
    m_pData = data;
    m_rowCount = rowCount;
    m_vtable = kVtableTransitionTable;
    return this;
}

/** DeleteTransitionTable @ 0x8245B468 | size: 0x50 */
TransitionTable* DeleteTransitionTable(TransitionTable* table, uint32_t flags) {
    table->m_vtable = kVtableTransitionTable;
    if ((flags & 1) != 0) {
        XMemFree(table, kMemTagTransitionTable);
    }
    return table;
}

/**
 * TransitionTable::FindTransition @ 0x8245B4B8 | size: 0x84
 *
 * There is a row for each entry and one more for the start, which is entry 0xFFFF. A row has no column for the entry
 * itself; its last column is for the end, 0xFFFF as well.
 */
TransitionData* TransitionTable::FindTransition(uint16_t from, uint16_t to) {
    const auto row = static_cast<uint16_t>(m_rowCount * (from == kInvalidIndex ? m_rowCount : from));
    uint16_t column = to == kInvalidIndex ? static_cast<uint16_t>(m_rowCount - 1) : to;
    if (column > from && to != kInvalidIndex) {
        --column;
    }
    const auto index = static_cast<uint16_t>(row + column);
    return reinterpret_cast<TransitionData*>(static_cast<uint8_t*>(m_pData.Get()) + 4 +
                                             index * sizeof(TransitionData));
}

/** TransitionTable::GetTransition @ 0x8245B540 | size: 0x2C */
Result TransitionTable::GetTransition(uint16_t from, uint16_t to, GuestPtr<TransitionData>* result) {
    *result = FindTransition(from, to);
    return kOk;
}

}  // namespace xact
