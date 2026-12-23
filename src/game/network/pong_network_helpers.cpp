/**
 * pong_network_helpers.cpp — small functions of other classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_helpers.hpp"

#include <algorithm>
#include <cstring>

namespace pongnet_misc {

// ─────────────────────────────────────────────────────────────────────────────
// Arrays
// ─────────────────────────────────────────────────────────────────────────────

/** Gives the array a new size. The old contents are lost. */
template <class T>
static void ResetCapacity(CountedArray<T>& array, int capacity) {
    if (array.m_capacity != 0) {
        delete[] array.m_pData;
        array.m_pData = nullptr;
        array.m_count = 0;
    }
    array.m_capacity = capacity;
    if (capacity != 0) {
        array.m_pData = new T[capacity];
    }
}

/** @ 0x8212D2E8 | size: 0x74 — called by 0x8212E498 */
void SetCapacity(CountedArray<Block16>& array, int capacity) {
    ResetCapacity(array, capacity);
}

/** @ 0x82133EB8 | size: 0x74 — called by 0x82134038 */
void SetCapacity(CountedArray<uint32_t>& array, int capacity) {
    ResetCapacity(array, capacity);
}

/** @ 0x8212D1D8 | size: 0x110 — called by 0x8212F1F0 */
void SetCapacity(CountedArray<Block64>& array, int capacity) {
    ResetCapacity(array, capacity);
}

/**
 * @ 0x821379C8 | size: 0x94 — called by crIKSpine::Init and crIKHead::Init
 *
 * m_count is left alone. The original constructs each pointer with 0x82121B00,
 * which sets it to null unless the object is part of a resource being loaded;
 * then it relocates the pointer.
 */
void InitPointerArray(SmallArray<void*>& array, uint16_t count) {
    array.m_pData = count != 0 ? new void*[count]() : nullptr;
    array.m_capacity = count;
}

/** @ 0x8212FE60 | size: 0xCC */
void Copy(CountedArray<uint16_t>& to, const CountedArray<uint16_t>& from) {
    if (&to == &from) {
        return;
    }
    if (to.m_capacity != 0) {
        delete[] to.m_pData;
    }
    to.m_count = from.m_count;
    to.m_capacity = from.m_count;
    to.m_pData = from.m_count != 0 ? new uint16_t[from.m_count] : nullptr;
    std::copy_n(from.m_pData, std::max(from.m_count, 0), to.m_pData);
}

/** @ 0x8212B690 | size: 0xBC */
void Copy(WordTable& to, const WordTable& from) {
    delete[] to.m_pWords;
    to.m_unk00 = from.m_unk00;
    to.m_count = from.m_count;
    to.m_stride = from.m_stride;
    const int wordCount = from.m_count * from.m_stride;
    to.m_pWords = new uint32_t[wordCount];
    std::copy_n(from.m_pWords, wordCount, to.m_pWords);
}

static void Copy(IndexListEntry& to, const IndexListEntry& from) {
    to.m_unk00 = from.m_unk00;
    to.m_unk04 = from.m_unk04;
    Copy(to.m_indices, from.m_indices);
}

static void Release(IndexListEntry& entry) {
    if (entry.m_indices.m_capacity != 0) {
        delete[] entry.m_indices.m_pData;
    }
}

static void Release(WordTable& table) {
    delete[] table.m_pWords;
}

/** @ 0x8212FF30 | size: 0x118 — copy constructor, called by 0x8212FCB0 */
void InitCopy(CountedArray<IndexListEntry>& to, const CountedArray<IndexListEntry>& from) {
    to.m_count = from.m_count;
    to.m_capacity = from.m_count;
    to.m_pData = from.m_count != 0 ? new IndexListEntry[from.m_count] : nullptr;
    for (int i = 0; i < to.m_count; ++i) {
        Copy(to.m_pData[i], from.m_pData[i]);
    }
}

/** Moves the elements that fit into a new array. */
template <class T>
static void MoveToNewArray(CountedArray<T>& array, int capacity) {
    T* data = capacity > 0 ? new T[capacity] : nullptr;
    const int count = std::min(capacity, array.m_count);
    for (int i = 0; i < count; ++i) {
        Copy(data[i], array.m_pData[i]);
    }

    T* oldData = array.m_pData;
    const int oldCapacity = array.m_capacity;
    array.m_capacity = capacity;
    array.m_count = count;
    if (oldData != nullptr) {
        // Vector destructors 0x8212DCE8 and 0x820EE988: every element, then the block.
        for (int i = 0; i < oldCapacity; ++i) {
            Release(oldData[i]);
        }
        delete[] oldData;
    }
    array.m_pData = data;
}

/** @ 0x8212F698 | size: 0x12C — called by 0x8212DD90 */
void Reallocate(CountedArray<IndexListEntry>& array, int capacity) {
    MoveToNewArray(array, capacity);
}

/** @ 0x821321A8 | size: 0x108 — called by 0x82132790 */
void Reallocate(CountedArray<WordTable>& array, int capacity) {
    MoveToNewArray(array, capacity);
}

/** @ 0x82134350 | size: 0xB8 — called by 0x82134E90. Keeps the order of the others. */
void RemoveAndDelete(TwoBufferEntry** entries, uint32_t& count, TwoBufferEntry** position) {
    TwoBufferEntry** const end = entries + count;
    if (position < entries || position >= end) {
        return;
    }
    if (TwoBufferEntry* const entry = *position) {
        ::operator delete(entry->m_pUnk08);
        ::operator delete(entry->m_pUnk10);
        delete entry;
    }
    std::copy(position + 1, end, position);
    --count;
}

// ─────────────────────────────────────────────────────────────────────────────
// Bit set, byte arrays, surfaces
// ─────────────────────────────────────────────────────────────────────────────

/** TimedBitSet::Resize @ 0x821268E0 | size: 0xB4. All bits are cleared. */
void TimedBitSet::Resize(int bitCount) {
    delete[] m_pWords;
    m_bitCount = static_cast<uint16_t>(bitCount);
    m_wordCount = static_cast<uint16_t>((bitCount + 31) / 32);
    m_pWords = new uint32_t[m_wordCount]();
}

/** @ 0x821D6D08 | size: 0x84 — called by 0x821D75B0 and the SwingStartedMessage constructor */
TimedBitSet::TimedBitSet() {
    Resize(kBitCount);
}

/** TimedBitSet::ToByte @ 0x821D6E18 | size: 0x74 */
uint8_t TimedBitSet::ToByte() const {
    uint8_t bits = 0;
    for (int bit = 0; bit < m_bitCount; ++bit) {
        if ((m_pWords[bit >> 5] & (1u << (bit & 31))) != 0) {
            bits = static_cast<uint8_t>(bits | (bit < 32 ? 1u << bit : 0u));
        }
    }
    return bits;
}

/** TimedBitSet::SetFromByte @ 0x821D6E90 | size: 0xB0 */
void TimedBitSet::SetFromByte(uint8_t bits) {
    for (int word = 0; word < m_wordCount; ++word) {
        m_pWords[word] = 0;
    }
    for (int bit = 0; bit < m_bitCount; ++bit) {
        const uint32_t mask = 1u << (bit & 31);
        const bool isSet = bit < 8 && (bits & (1u << bit)) != 0;
        m_pWords[bit >> 5] = (m_pWords[bit >> 5] & ~mask) | (isSet ? mask : 0u);
    }
}

/**
 * @ 0x82118BB0 | size: 0xA8 — called by 0x821190A0 and 0x8211B750
 *
 * The capacity becomes the next power of two above the count. The original does
 * not free the old arrays, and neither does this.
 */
void SetCount(BytePairArray& arrays, uint8_t count) {
    if (count > arrays.m_capacity) {
        uint32_t mask = count;
        mask |= mask >> 1;
        mask |= mask >> 2;
        mask |= mask >> 4;
        const auto capacity = static_cast<uint8_t>(mask + 1);   // 0 above 127, as in the original

        auto* first = new uint8_t[capacity];
        auto* second = new uint8_t[capacity];
        std::memcpy(first, arrays.m_pUnkD0, arrays.m_count);
        std::memcpy(second, arrays.m_pUnkD4, arrays.m_count);
        arrays.m_pUnkD0 = first;
        arrays.m_pUnkD4 = second;
        arrays.m_capacity = capacity;
    }
    arrays.m_count = count;
}

/** @ 0x8222A838 | size: 0x124 — called by phMaterialMgrImpl slot 1. m_count is left alone. */
void InitSurfaces(SmallArray<SurfaceDefaults>& array, uint16_t count) {
    array.m_pData = count != 0 ? new SurfaceDefaults[count] : nullptr;
    array.m_capacity = count;
}

/** SampleHistory::SampleHistory @ 0x821D7668 | size: 0xE4 — every value is in the declaration */
SampleHistory::SampleHistory() = default;

/** gdInputData::gdInputData @ 0x821E0138 | size: 0xBC */
InputData::InputData() {
    m_entries.m_pData = new Entry[kEntryCount]();
    m_entries.m_capacity = kEntryCount;
    m_entries.m_count = kEntryCount;
}

// ─────────────────────────────────────────────────────────────────────────────
// Event sets
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x82220838 | size: 0x13C. The old array of the target is not freed. */
void Copy(EventSet& to, const EventSet& from, uint32_t (*hash)(const char*)) {
    const uint16_t count = from.m_events.m_count;
    to.m_events.m_pData = count != 0 ? new EventInstance*[count]() : nullptr;
    to.m_events.m_capacity = count;
    // The original does not reset m_count. It writes past the array if the
    // target already has events.
    for (int i = 0; i < count; ++i) {
        const EventInstance& source = *from.m_events.m_pData[i];
        EventType* const type = source.m_pType;
        EventInstance* const copy = type->m_factory.m_pCreate(&type->m_factory);
        copy->m_pType = type;
        copy->m_typeNameHash = hash(type->m_name);
        copy->CopyFrom(source);
        to.m_events.m_pData[to.m_events.m_count++] = copy;
    }
    to.m_unk0C = from.m_unk0C;
    to.m_unk10 = from.m_unk10;
    to.m_unk14 = from.m_unk14;
}

/** @ 0x821232F0 | size: 0x184 — called by 0x8211B750 */
void Merge(EventSetOwner& to, const EventSetOwner& from, uint32_t (*hash)(const char*)) {
    std::copy_n(from.m_unk04, 3, to.m_unk04);
    if (from.m_unk90 > 0.0f) {
        to.m_unk90 = from.m_unk90;
    }
    if (from.m_unk94 > 0.0f) {
        to.m_unk94 = from.m_unk94;
    }
    to.m_unk99 = from.m_unk99;
    for (int i = 0; i < 3; ++i) {
        if (from.m_pEventSets[i] == nullptr) {
            continue;
        }
        if (to.m_pEventSets[i] == nullptr) {
            to.m_pEventSets[i] = new EventSet;
        }
        Copy(*to.m_pEventSets[i], *from.m_pEventSets[i], hash);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Menu and Flash code
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x823FA420 | size: 0xA8 — called by the Flash player (0x823FA964, 0x823FFE70) and the menus */
bool IsTrue(const ScriptValue& value) {
    switch (value.m_type) {
    case ScriptValue::kBool:    return value.m_bool != 0;
    case ScriptValue::kInt:     return value.m_int != 0;
    case ScriptValue::kFloat:   return value.m_float != 0.0f;
    case ScriptValue::kPointer: return value.m_pointer != 0;
    default:                    return false;
    }
}

/** NamedEntryTable::Find @ 0x822F97B8 | size: 0x80 — called by 0x822F65D0 and 0x822F8750 */
NamedEntryTable::Entry* NamedEntryTable::Find(const char* name) {
    for (int i = 0; i < m_count; ++i) {
        if (std::strcmp(name, m_entries[i].m_name) == 0) {
            return &m_entries[i];
        }
    }
    return nullptr;
}

/** @ 0x82329E68 | size: 0x28 — no direct call; where it is used is not known */
int CompareNumbers(const NumberedEntry* a, const NumberedEntry* b) {
    if (a->m_number == b->m_number) {
        return 0;
    }
    return a->m_number < b->m_number ? -1 : 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Serialization
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x8222DEE0 | size: 0x18C */
Serializer& Serialize(Serializer& stream, TextField& field) {
    if (!stream.IsLoading()) {
        if (field.m_ppText != nullptr) {
            int32_t size = 1;
            if (field.m_text != nullptr) {
                size += static_cast<int32_t>(std::strlen(field.m_text));
            }
            stream.Int(size);
        }
        stream.WriteText(field.m_text);
        return stream;
    }

    int32_t storedSize = field.m_size;
    if (field.m_ppText != nullptr) {
        stream.Int(storedSize);
    }
    int32_t size = std::max(field.m_size, storedSize);
    char* text = field.m_text;
    if (field.m_ppText != nullptr && field.m_size <= storedSize) {
        text = new char[storedSize];
        size = storedSize;
        delete[] *field.m_ppText;
        *field.m_ppText = text;
    }
    stream.ReadText(text, size);
    if (size > 0) {
        text[size - 1] = '\0';
    }
    *field.m_pSize = size;
    return stream;
}

static void SerializeCount(Serializer& stream, int32_t& count) { stream.Int(count); }
static void SerializeCount(Serializer& stream, uint16_t& count) { stream.Short(count); }

/** Count, then every word of every element. A larger array is made when loading. */
template <class T, class Count>
static Serializer& SerializeArray(Serializer& stream, ArrayField<T, Count>& field) {
    static_assert(sizeof(T) % sizeof(uint32_t) == 0, "the elements are made of words");

    Count count = field.m_count;
    SerializeCount(stream, count);

    T* data = field.m_pData;
    if (field.m_ppData != nullptr && stream.IsLoading() && field.m_count < count) {
        data = new T[count]();   // only the 360-byte elements are cleared in the original
        delete[] *field.m_ppData;
        *field.m_ppData = data;
        *field.m_pCount = count;
    }

    auto* words = reinterpret_cast<uint32_t*>(data);
    const int wordCount = static_cast<int>(count) * static_cast<int>(sizeof(T) / sizeof(uint32_t));
    for (int i = 0; i < wordCount; ++i) {
        stream.Word(words[i]);
    }
    return stream;
}

/** @ 0x82232940 | size: 0x108 — called by cvCurveNurbsWM */
Serializer& Serialize(Serializer& stream, ArrayField<uint32_t, int32_t>& field) {
    return SerializeArray(stream, field);
}

/** @ 0x82232B50 | size: 0x160 — called by cvCurve */
Serializer& Serialize(Serializer& stream, ArrayField<Block360, uint16_t>& field) {
    return SerializeArray(stream, field);
}

/** @ 0x822374F8 | size: 0x120 — called by cvCurve */
Serializer& Serialize(Serializer& stream, ArrayField<WordPair, uint16_t>& field) {
    return SerializeArray(stream, field);
}

} // namespace pongnet_misc
