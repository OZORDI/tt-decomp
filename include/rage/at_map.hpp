/**
 * at_map.hpp — chained hash map with numbers or names as keys
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <new>

#include "rage/const_string.hpp"
#include "rage/data/at_string.hpp"
#include "rage/data/resource_map.hpp"

extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);   // @ 0x8223A710

namespace rage {

uint32_t ComputeHash(const char* text);     // @ 0x8223A818

/** The code of ComputeHash, for places where the original has it inline: the ELF hash over signed characters. */
inline uint32_t ComputeHashInline(const char* text) {
    uint32_t hash = 0;
    for (int8_t c = static_cast<int8_t>(*text); c != 0; c = static_cast<int8_t>(*++text)) {
        hash = (hash << 4) + static_cast<uint32_t>(static_cast<int32_t>(c));
        const uint32_t highBits = hash & 0xF0000000;
        hash ^= highBits ^ (highBits >> 24);
    }
    return hash;
}

/** What atMap does with its keys. */
template <class Key> struct atMapKey {
    using Stored = Key;   // in the entries
    static uint32_t Hash(Key key) { return static_cast<uint32_t>(key); }
    static bool AreEqual(Key a, Key b) { return a == b; }
    static Key& GetSaved(Key& key) { return key; }
};

/** The map keeps copies of names. */
template <> struct atMapKey<const char*> {
    using Stored = ConstString;
    static uint32_t Hash(const char* key) { return ComputeHash(key); }
    static uint32_t Hash(const ConstString& key) { return ComputeHashInline(key.m_pText); }   // @ 0x82165338
    static bool AreEqual(const char* a, const ConstString& b) { return strcmp(a, b.m_pText) == 0; }
    static bool AreEqual(const ConstString& a, const ConstString& b) { return a == b; }
    static const char*& GetSaved(ConstString& key) { return const_cast<const char*&>(key.m_pText); }
};

template <> struct atMapKey<atString> {
    using Stored = atString;
    static uint32_t Hash(const char* key) { return ComputeHash(key); }
    static uint32_t Hash(const atString& key) { return ComputeHash(key.c_str()); }
    static bool AreEqual(const char* a, const atString& b) { return strcmp(a, b.c_str()) == 0; }
    static atString& GetSaved(atString& key) { return key; }
};

/**
 * 8 bytes. The buckets are allocated with the first entry, unless their number
 * is set before.
 *
 * Functions of the original for the maps with a name as the key and a pointer
 * as the value: Clear @ 0x8234C0E0, AllocateBuckets @ 0x8221CAB8 and Rehash
 * @ 0x8241D940. With a name in a ConstString: Find @ 0x820CF950 and Insert
 * @ 0x82380610. With a plain text: Find @ 0x8234C208 and Insert @ 0x8221C980
 * (@ 0x821E7550 together with AllocateBuckets).
 *
 * With an atString as the key and a pointer as the value: Insert @ 0x823065B8, Rehash @ 0x82306758, Find @ 0x82165268,
 * Remove @ 0x82163080 and Clear @ 0x82165140.
 */
template <class Key, class Value> class atMap {
    using KeyTraits = atMapKey<Key>;

public:
    struct Entry {
        Entry(const typename KeyTraits::Stored& key, const Value& value, Entry* next)
            : m_key(key), m_value(value), m_next(next) {}

        typename KeyTraits::Stored m_key;
        Value m_value;
        Entry* m_next;
    };

    /** Walks over all entries, in the order of the buckets. */
    class Iterator {
    public:
        explicit Iterator(const atMap& map) : m_map(map) {
            while (m_entry == nullptr && m_bucket < m_map.m_bucketCount) {
                m_entry = m_map.m_buckets[m_bucket];
                if (m_entry == nullptr) {
                    ++m_bucket;
                }
            }
        }

        bool IsAtEnd() const { return m_entry == nullptr; }
        Entry* operator->() const { return m_entry; }
        Entry* Get() const { return m_entry; }

        void Next() {
            if (m_entry == nullptr) {
                return;
            }
            m_entry = m_entry->m_next;
            while (m_entry == nullptr && m_bucket + 1 < m_map.m_bucketCount) {
                m_entry = m_map.m_buckets[++m_bucket];
            }
        }

    private:
        int m_bucket = 0;           // +0x00
        Entry* m_entry = nullptr;   // +0x04
        const atMap& m_map;         // +0x08
    };

    atMap() = default;
    /** For a map in a resource file. The functions restore the key and the value of an entry. */
    atMap(const ResourceMap& map, void (*restoreKey)(const ResourceMap&, Key&),
          void (*restoreValue)(const ResourceMap&, Value&))
        : m_buckets(m_buckets), m_bucketCount(m_bucketCount), m_count(m_count) {
        RelocateHashMap(m_buckets, m_bucketCount, map, [&](Entry* entry) {
            restoreKey(map, KeyTraits::GetSaved(entry->m_key));
            restoreValue(map, entry->m_value);
        });
    }
    atMap(const atMap&) = delete;
    atMap& operator=(const atMap&) = delete;
    ~atMap() { Clear(); }

    /** Frees the entries and the buckets. */
    void Clear() {
        for (uint32_t i = 0; i < m_bucketCount; ++i) {
            for (Entry* entry = m_buckets[i]; entry != nullptr;) {
                Entry* const next = entry->m_next;
                delete entry;
                entry = next;
            }
        }
        delete[] m_buckets;
        m_buckets = nullptr;
        m_count = 0;
        m_bucketCount = 0;
    }

    /** Null if there is none. A name can be a plain text or a ConstString. */
    template <class Name> Value* Find(const Name& key) const {
        if (m_bucketCount == 0) {
            return nullptr;
        }
        for (Entry* entry = m_buckets[KeyTraits::Hash(key) % m_bucketCount]; entry != nullptr; entry = entry->m_next) {
            if (KeyTraits::AreEqual(key, entry->m_key)) {
                return &entry->m_value;
            }
        }
        return nullptr;
    }

    /** Does not look for an entry with the same key. The new one is found first. */
    template <class Name> Entry* Insert(const Name& key, const Value& value) { return Add<const Name&>(key, value); }
    Entry* Insert(const char* key, const Value& value) { return Add<const char*>(key, value); }

    /** Deletes the first entry with this key, but not what a pointer as the value refers to. False if there is none. */
    template <class Name> bool Remove(const Name& key) {
        if (m_bucketCount == 0) {
            return false;
        }
        for (Entry** link = &m_buckets[KeyTraits::Hash(key) % m_bucketCount]; *link != nullptr;
             link = &(*link)->m_next) {
            if (KeyTraits::AreEqual(key, (*link)->m_key)) {
                Entry* const entry = *link;
                *link = entry->m_next;
                delete entry;
                --m_count;
                return true;
            }
        }
        return false;
    }

    /** The value of a key; a new entry has the value 0. With a plain text and a number: @ 0x8241D760 */
    Value& operator[](Key key) {
        if (m_bucketCount == 0) {
            AllocateBuckets();
        }
        uint32_t bucket = KeyTraits::Hash(key) % m_bucketCount;
        for (Entry* entry = m_buckets[bucket]; entry != nullptr; entry = entry->m_next) {
            if (KeyTraits::AreEqual(key, entry->m_key)) {
                return entry->m_value;
            }
        }
        ++m_count;
        if (m_count == m_bucketCount) {
            Rehash(atHashMap_ChooseBucketCount(m_bucketCount));
            bucket = KeyTraits::Hash(key) % m_bucketCount;
        }
        m_buckets[bucket] = new Entry(key, Value(), m_buckets[bucket]);
        return m_buckets[bucket]->m_value;
    }

    int GetCount() const { return m_count; }
    int GetBucketCount() const { return m_bucketCount; }

    /** The map must not have any yet. */
    void AllocateBuckets(uint16_t bucketCount = 11) {
        m_bucketCount = bucketCount;
        m_buckets = new Entry*[m_bucketCount];
        for (uint32_t i = 0; i < m_bucketCount; ++i) {  // no check for a failed allocation, as in the original
            m_buckets[i] = nullptr;
        }
    }

    /** Moves the entries to a new array of buckets. */
    void Rehash(uint16_t bucketCount) {
        Entry** const buckets = new Entry*[bucketCount];
        for (uint32_t i = 0; i < bucketCount; ++i) {
            buckets[i] = nullptr;
        }
        for (uint32_t i = 0; i < m_bucketCount; ++i) {
            for (Entry* entry = m_buckets[i]; entry != nullptr;) {
                Entry* const next = entry->m_next;
                Entry*& bucket = buckets[KeyTraits::Hash(entry->m_key) % bucketCount];
                entry->m_next = bucket;
                bucket = entry;
                entry = next;
            }
        }
        m_bucketCount = bucketCount;
        delete[] m_buckets;
        m_buckets = buckets;
    }

private:
    template <class Name> Entry* Add(Name key, const Value& value) {
        if (m_bucketCount == 0) {
            AllocateBuckets();
        }
        ++m_count;
        if (m_count == m_bucketCount) {
            Rehash(atHashMap_ChooseBucketCount(m_bucketCount));
        }
        Entry*& bucket = m_buckets[KeyTraits::Hash(key) % m_bucketCount];
        bucket = new Entry(key, value, bucket);
        return bucket;
    }

    Entry** m_buckets = nullptr;    // +0x00
    uint16_t m_bucketCount = 0;     // +0x04
    uint16_t m_count = 0;           // +0x06
};

} // namespace rage
