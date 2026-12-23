/** rm_ptx_keys.hpp — arrays of keys that are sorted by time, for the particle effects */
#pragma once

#include "rm_ptx.hpp"

inline float rmPtxGetTime(const rmPtxKey& key) { return key.m_sprite.m_time; }
inline float rmPtxGetTime(const rmPtxRateKey& key) { return key.m_time; }

/**
 * The key with this time. A new one is put in its place, and the caller fills it.
 *
 * Only a key behind all others makes the array grow. Another one is written behind the array's memory when that is
 * full, as in the original.
 */
template <class Key>
Key& rmPtxFindOrInsertKey(atArray<Key>& keys, float time) {
    for (int i = 0; i < keys.GetCount(); ++i) {
        if (rmPtxGetTime(keys[i]) == time) {
            return keys[i];
        }
        if (rmPtxGetTime(keys[i]) > time) {
            keys.Append();
            for (int j = keys.GetCount() - 1; j > i; --j) {
                keys[j] = keys[j - 1];
            }
            return keys[i];
        }
    }
    return keys.Append(16);
}

/** The last key that is not after a time. Behind the last key it is the first one, as in the original. */
template <class Key>
int rmPtxFindKey(const atArray<Key>& keys, float time) {
    for (int i = 1; i < keys.GetCount(); ++i) {
        if (rmPtxGetTime(keys[i]) >= time) {
            return i - 1;
        }
    }
    return 0;
}
