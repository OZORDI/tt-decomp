/**
 * pong_network_helpers.hpp — small functions of other classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol list calls these functions pongNetMessageHolder_*, but none of them
 * has anything to do with network messages. They are helpers of the skeleton,
 * physics and curve classes and belong to those files. They stay together here
 * until those classes are complete. No other decompiled code calls them yet;
 * the callers in the original are named at each function.
 */
#pragma once

#include <cstdint>

namespace pongnet_misc {

// ── arrays ──────────────────────────────────────────────────────────────────

/** Array with 32-bit counters. */
template <class T>
struct CountedArray {
    T*      m_pData = nullptr;   // +0x00
    int32_t m_count = 0;         // +0x04
    int32_t m_capacity = 0;      // +0x08
};

/** Array with 16-bit counters. */
template <class T>
struct SmallArray {
    T*       m_pData = nullptr;   // +0x00
    uint16_t m_count = 0;         // +0x04
    uint16_t m_capacity = 0;      // +0x06
};

/** 16-byte element of 0x8212E498. Its fields are not known. */
struct Block16 {
    uint32_t m_unk00[4];
};

/** Element of 0x8212F1F0. */
struct Block64 {
    uint32_t m_unk00[13] = {};
    uint32_t m_unk34 = 32;        // +0x34
    uint32_t m_unk38[2] = {};
};

/** Element of 0x8212DD90 and 0x8212FCB0: a number and a list of 16-bit values. */
struct IndexListEntry {
    uint32_t               m_unk00;   // +0x00  not initialised
    uint16_t               m_unk04;   // +0x04  not initialised
    CountedArray<uint16_t> m_indices; // +0x08
};

/** Element of 0x82132790: m_count records of m_stride words. */
struct WordTable {
    uint32_t  m_unk00 = 0;            // +0x00
    uint32_t* m_pWords = nullptr;     // +0x04
    int32_t   m_count = 0;            // +0x08
    int32_t   m_stride = 0;           // +0x0C
};

/** Element of 0x82134E90. */
struct TwoBufferEntry {
    uint32_t m_unk00[2];
    void*    m_pUnk08;                // +0x08
    uint32_t m_unk0C;
    void*    m_pUnk10;                // +0x10
};

void SetCapacity(CountedArray<Block16>& array, int capacity);    // @ 0x8212D2E8
void SetCapacity(CountedArray<uint32_t>& array, int capacity);   // @ 0x82133EB8
void SetCapacity(CountedArray<Block64>& array, int capacity);    // @ 0x8212D1D8
void InitPointerArray(SmallArray<void*>& array, uint16_t count); // @ 0x821379C8

void Copy(CountedArray<uint16_t>& to, const CountedArray<uint16_t>& from);   // @ 0x8212FE60
void Copy(WordTable& to, const WordTable& from);                             // @ 0x8212B690
void InitCopy(CountedArray<IndexListEntry>& to, const CountedArray<IndexListEntry>& from);   // @ 0x8212FF30
void Reallocate(CountedArray<IndexListEntry>& array, int capacity);          // @ 0x8212F698
void Reallocate(CountedArray<WordTable>& array, int capacity);               // @ 0x821321A8

/** `position` points into `entries`. */
void RemoveAndDelete(TwoBufferEntry** entries, uint32_t& count, TwoBufferEntry** position);   // @ 0x82134350

// ── bit set ─────────────────────────────────────────────────────────────────

/** Bits in 32-bit words, followed by a time. */
struct TimedBitSet {
    static constexpr int kBitCount = 5;

    uint32_t* m_pWords = nullptr;   // +0x00
    uint16_t  m_wordCount = 0;      // +0x04
    uint16_t  m_bitCount = 0;       // +0x06
    float     m_unk08 = -1.0f;      // +0x08

    TimedBitSet();                  // @ 0x821D6D08
    ~TimedBitSet() { delete[] m_pWords; }
    TimedBitSet(const TimedBitSet&) = delete;
    TimedBitSet& operator=(const TimedBitSet&) = delete;

    void Resize(int bitCount);      // @ 0x821268E0
    uint8_t ToByte() const;         // @ 0x821D6E18  bit 0 first; more than 8 bits are lost
    void SetFromByte(uint8_t bits); // @ 0x821D6E90
};

// ── other classes ───────────────────────────────────────────────────────────

/** Two parallel byte arrays of the object 0x8211B750 works on (+0xD0, +0xD4, +0x1A8, +0x1A9). */
struct BytePairArray {
    uint8_t* m_pUnkD0 = nullptr;
    uint8_t* m_pUnkD4 = nullptr;
    uint8_t  m_count = 0;
    uint8_t  m_capacity = 0;
};
void SetCount(BytePairArray& arrays, uint8_t count);             // @ 0x82118BB0

/** Default values of a pongSurface (vtable @ 0x8204F70C). */
struct SurfaceDefaults {
    int32_t     m_unk04 = 2;             // +0x04
    const char* m_name = "default";      // +0x08
    float       m_unk0C = 0.5f;
    float       m_unk10 = 0.1f;
    float       m_unk14 = 1.0f;
    float       m_unk18 = 0.0f;
    float       m_unk1C = 1.0f;
    float       m_unk20 = 0.0f;
    float       m_unk24 = 0.0f;
    int16_t     m_unk28 = -1;
    int16_t     m_unk2A = -1;
    float       m_unk2C = 0.25f;
    float       m_unk30 = 0.5f;
    int16_t     m_unk34 = -1;
    int16_t     m_unk36 = -1;
    uint16_t    m_unk38 = 0;
};
void InitSurfaces(SmallArray<SurfaceDefaults>& array, uint16_t count);   // @ 0x8222A838

/**
 * History of 120 samples, 2 seconds at 60 frames per second.
 * Belongs to an object 0x821D30A8 constructs; what is sampled is not known.
 */
struct SampleHistory {
    struct alignas(16) Sample {
        float m_unk00[2] = {};
        bool  m_unk08[3] = {};
        alignas(16) float m_unk10[4] = {};
        alignas(16) float m_unk20[4] = {};
        alignas(16) float m_unk30[4] = {};
        float m_unk40[3] = {};
        float m_unk4C = 1.0f;
    };
    static_assert(sizeof(Sample) == 0x50, "SampleHistory::Sample");

    static constexpr int kSampleCount = 120;

    Sample  m_samples[kSampleCount];   // +0x0000
    int32_t m_unk2580 = 0;             // +0x2580
    int32_t m_unk2584 = 0;             // +0x2584
    int32_t m_unk2588 = 0;             // +0x2588
    Sample  m_unk2590;                 // +0x2590

    SampleHistory();                   // @ 0x821D7668
};
static_assert(sizeof(SampleHistory) == 0x25E0, "SampleHistory");

/** gdInputData — vtable @ 0x82041468. The part the constructor sets. */
struct InputData {
    static constexpr int kEntryCount = 58;
    struct Entry { uint8_t m_unk00[4]; };

    uint8_t  m_unk04[4] = {};          // +0x04
    uint32_t m_unk08 = 0;              // +0x08
    uint8_t  m_unk0C = 0;              // +0x0C
    uint32_t m_unk10 = 0;              // +0x10
    uint32_t m_unk14 = 0;              // +0x14
    uint32_t m_unk18 = 0;              // +0x18
    uint8_t  m_unk1C[0x300];           // +0x1C   not initialised
    SmallArray<Entry> m_entries;       // +0x31C
    uint32_t m_unk324 = 0;             // +0x324

    InputData();                       // @ 0x821E0138
    ~InputData() { delete[] m_entries.m_pData; }
    InputData(const InputData&) = delete;
    InputData& operator=(const InputData&) = delete;
};

// ── events of a set ─────────────────────────────────────────────────────────

struct EventInstance;

/** Kind of event. m_pCreate makes an instance of it. */
struct EventType {
    struct Factory {
        uint8_t        m_unk00[0x0C];
        EventInstance* (*m_pCreate)(Factory* factory);   // +0x0C
    };

    uint8_t m_unk00[0x24];
    char    m_name[0x20];                                // +0x24
    Factory m_factory;                                   // +0x44
};

struct EventInstance {
    virtual ~EventInstance() = default;                  // [0]
    virtual void Unk1() = 0;                             // [1]
    virtual void CopyFrom(const EventInstance& from) = 0;   // [2]

    EventType* m_pType = nullptr;                        // +0x0C
    uint32_t   m_typeNameHash = 0;                       // +0x10
};

/** evtSet — vtable @ 0x8204DA44 */
struct EventSet {
    SmallArray<EventInstance*> m_events;                 // +0x04
    uint32_t m_unk0C = 0;                                // +0x0C
    uint32_t m_unk10 = 0;                                // +0x10
    uint32_t m_unk14 = 0;                                // +0x14
};

/** What 0x821232F0 copies of its object. */
struct EventSetOwner {
    float     m_unk04[3];                                // +0x04
    float     m_unk90;                                   // +0x90
    float     m_unk94;                                   // +0x94
    uint8_t   m_unk99;                                   // +0x99
    EventSet* m_pEventSets[3];                           // +0xA4
};

/** Copies the events. The hash function is 0x8223A818. */
void Copy(EventSet& to, const EventSet& from, uint32_t (*hash)(const char*));   // @ 0x82220838
void Merge(EventSetOwner& to, const EventSetOwner& from, uint32_t (*hash)(const char*));   // @ 0x821232F0

// ── menu and Flash code ─────────────────────────────────────────────────────

/** Value of a script variable. */
struct ScriptValue {
    enum Type : int32_t {
        kNothing0 = 0, kNothing1 = 1,    // both count as false
        kBool = 2, kInt = 3, kFloat = 4, kPointer = 5,
    };

    union {
        uint8_t  m_bool;
        int32_t  m_int;
        float    m_float;
        uint32_t m_pointer;
    };                                                   // +0x00
    Type m_type;                                         // +0x04
};
bool IsTrue(const ScriptValue& value);                   // @ 0x823FA420

/** Table of up to 8 named entries. What an entry describes is not known. */
struct NamedEntryTable {
    struct Entry {
        char m_name[0x38];   // the name and other fields; the length of the name is not known
    };

    Entry   m_entries[8];                                // +0x000
    int32_t m_count;                                     // +0x1C0

    Entry* Find(const char* name);                       // @ 0x822F97B8
};

/** Sort function: compares the unsigned number at +0x04. */
struct NumberedEntry {
    uint32_t m_unk00;
    uint32_t m_number;                                   // +0x04
};
int CompareNumbers(const NumberedEntry* a, const NumberedEntry* b);   // @ 0x82329E68

// ── serialization ───────────────────────────────────────────────────────────

/** rage::datSerialize. Only the functions used here are declared; the comments give the slots. */
class Serializer {
public:
    virtual ~Serializer() = default;
    virtual void Word(uint32_t& value) = 0;                   // [2]
    virtual void Int(int32_t& value) = 0;                     // [3]
    virtual void Short(uint16_t& value) = 0;                  // [6]
    virtual void WriteText(const char* text) = 0;             // [10]
    virtual void ReadText(char* text, int size) = 0;          // [11]

    bool IsLoading() const { return (m_flags & 1) != 0; }

    uint32_t m_flags = 0;   // +0x04
};

/** Arguments for a string. With m_ppText null the buffer has a fixed size and the length is not stored. */
struct TextField {
    char*    m_text;       // +0x00
    int32_t  m_size;       // +0x04
    char**   m_ppText;     // +0x08  where the owner keeps the buffer
    int32_t* m_pSize;      // +0x0C
};

/** Arguments for an array. With m_ppData null the array cannot grow. */
template <class T, class Count>
struct ArrayField {
    T*     m_pData;        // +0x00
    T**    m_ppData;       // +0x04  where the owner keeps the array
    Count* m_pCount;       // +0x08
    Count  m_count;        // +0x0C
};

struct WordPair  { uint32_t m_words[2]; };
struct Block360  { uint32_t m_words[90]; };

Serializer& Serialize(Serializer& stream, TextField& field);                         // @ 0x8222DEE0
Serializer& Serialize(Serializer& stream, ArrayField<uint32_t, int32_t>& field);     // @ 0x82232940
Serializer& Serialize(Serializer& stream, ArrayField<Block360, uint16_t>& field);    // @ 0x82232B50
Serializer& Serialize(Serializer& stream, ArrayField<WordPair, uint16_t>& field);    // @ 0x822374F8

} // namespace pongnet_misc
