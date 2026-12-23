/**
 * at_map.hpp — chained hash map with numbers or names as keys
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "rage/data/resource_map.hpp"

extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);   // @ 0x8223A710
extern "C" char* rage_strDuplicate(const char* text);                   // @ 0x820C29E0
extern "C" void rage_free(void* memory);                                // @ 0x820C00C0

namespace rage {

uint32_t ComputeHash(const char* text);     // @ 0x8223A818

/** What atMap does with its keys. */
template <class Key> struct atMapKey {
    static uint32_t Hash(Key key) { return static_cast<uint32_t>(key); }
    static bool AreEqual(Key a, Key b) { return a == b; }
    static Key Copy(Key key) { return key; }
    static void Free(Key) {}
};

/** Names are copied. */
template <> struct atMapKey<const char*> {
    static uint32_t Hash(const char* key) { return ComputeHash(key); }
    static bool AreEqual(const char* a, const char* b) { return strcmp(a, b) == 0; }
    static const char* Copy(const char* key) { return rage_strDuplicate(key); }
    static void Free(const char* key) { rage_free(const_cast<char*>(key)); }
};

/**
 * 8 bytes. The buckets are allocated with the first entry, unless their number
 * is set before.
 *
 * Functions of the original for the maps with a name as the key and a pointer
 * as the value: Clear @ 0x8234C0E0, Find @ 0x8234C208 (@ 0x820CF950 for a key
 * in a string object), Insert @ 0x8221C980, AllocateBuckets @ 0x8221CAB8 and
 * Rehash @ 0x8241D940.
 */
template <class Key, class Value> class atMap {
    using KeyTraits = atMapKey<Key>;

public:
    struct Entry {
        Key m_key;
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
            restoreKey(map, entry->m_key);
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
                KeyTraits::Free(entry->m_key);
                delete entry;
                entry = next;
            }
        }
        delete[] m_buckets;
        m_buckets = nullptr;
        m_count = 0;
        m_bucketCount = 0;
    }

    /** Null if there is none. */
    Value* Find(Key key) const {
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
    Entry* Insert(Key key, const Value& value) {
        if (m_bucketCount == 0) {
            AllocateBuckets();
        }
        ++m_count;
        if (m_count == m_bucketCount) {
            Rehash(atHashMap_ChooseBucketCount(m_bucketCount));
        }
        Entry*& bucket = m_buckets[KeyTraits::Hash(key) % m_bucketCount];
        bucket = new Entry{KeyTraits::Copy(key), value, bucket};
        return bucket;
    }

    /** The value of a key; a new entry has the value 0. */
    Value& operator[](Key key) {
        Value* const value = Find(key);
        return value != nullptr ? *value : Insert(key, Value())->m_value;
    }

    int GetCount() const { return m_count; }
    int GetBucketCount() const { return m_bucketCount; }

    /** The map must not have any yet. */
    void AllocateBuckets(uint16_t bucketCount = 11) {
        m_bucketCount = bucketCount;
        m_buckets = new Entry*[m_bucketCount]();
    }

    /** Moves the entries to a new array of buckets. */
    void Rehash(uint16_t bucketCount) {
        Entry** const buckets = new Entry*[bucketCount]();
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
    Entry** m_buckets = nullptr;    // +0x00
    uint16_t m_bucketCount = 0;     // +0x04
    uint16_t m_count = 0;           // +0x06
};

} // namespace rage
