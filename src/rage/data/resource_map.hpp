/**
 * resource_map.hpp - pointers of objects that were loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A resource file is an image of finished objects. After loading, a constructor
 * that takes a ResourceMap runs over each object; it sets the vtable, turns the
 * saved pointers into real ones and keeps the other values.
 */
#pragma once

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

#include "platform/host_address.h"

extern "C" void* KeTlsGetValue(uint32_t dwTlsIndex);  // @ 0x8258621C
extern "C" uint32_t KeTlsAlloc();                     // @ 0x8258623C
extern "C" uint32_t g_currentResourceMapSlot;         // @ 0x825F5AA8  0 = not allocated yet

namespace rage {

/** Says where the segments of a resource were loaded. */
struct ResourceMap {
    /** For a resource in one segment. It is the current one of this thread as long as it exists. @ 0x82188190 */
    ResourceMap(void* resource, uint32_t fileBase, uint32_t size);
    ~ResourceMap();    // @ 0x82188220
    ResourceMap(const ResourceMap&) = delete;
    ResourceMap& operator=(const ResourceMap&) = delete;

    uint32_t m_begin;        // +0x00  where the resource is now
    uint32_t m_fileBase;     // +0x04  address the file was saved for
    uint32_t m_offsets[16];  // +0x08  per segment: what to add to an address
    uint32_t m_size;         // +0x48
    uint32_t m_segmentSize;  // +0x4C
    ResourceMap* m_previous;  // +0x50  the one that was current before

    /** The resource that this thread is loading, or null. */
    static const ResourceMap* GetCurrent() {
        return static_cast<const ResourceMap*>(KeTlsGetValue(GetCurrentSlot()));
    }
    static uint32_t GetCurrentSlot() {
        if (g_currentResourceMapSlot == 0) {
            g_currentResourceMapSlot = KeTlsAlloc();
        }
        return g_currentResourceMapSlot;
    }

    bool Contains(const void* pointer) const {
        const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
        return address >= m_begin && address <= m_begin + m_size;
    }

    /** Whether a pointer is a part of the resource that this thread is loading, and not null. */
    template <class T>
    static bool IsLoading(T* const& pointer) {
        return GetCurrent() != nullptr && pointer != nullptr && GetCurrent()->Contains(&pointer);
    }

    /** Constructor of a pointer in a file, see RelocateOrClear. */
    template <class T>
    static void PlacePointer(T*& pointer);
    /** The same for a pointer to an object, whose constructor for objects in a file is called. */
    template <class T>
    static void PlaceObject(T*& pointer) {
        if (!IsLoading(pointer)) {
            pointer = nullptr;
            return;
        }
        GetCurrent()->Fixup(pointer);
        const ResourceMap& map = *GetCurrent();
        if (pointer != nullptr) {
            new (pointer) T(map);
        }
    }

    uint32_t GetOffset(uint32_t address) const { return m_offsets[(address - m_fileBase) / m_segmentSize]; }

    /** Turns the saved address in a pointer into the one where the object is now. */
    template <class T>
    void Fixup(T*& pointer) const {
        if (pointer != nullptr) {
            const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
            pointer = static_cast<T*>(HostPointer(address + GetOffset(address)));
        }
    }
    /**
     * Relocates a pointer and restores the object it leads to. Out of line only for the root of a registered clip:
     * ResourceMap::RestoreObject<rage::mfRegisteredRoot> @ 0x8222D398
     */
    template <class T>
    void RestoreObject(T*& pointer) const {
        Fixup(pointer);
        if (pointer != nullptr) {
            new (pointer) T(*this);
        }
    }
    /** The name that the Flash code uses. */
    template <class T>
    void Fix(T*& pointer) const { Fixup(pointer); }
};

template <typename T>
void Relocate(T*& pointer, const ResourceMap& map) {
    map.Fixup(pointer);
}

/** The same for a pointer that is declared as its 32-bit address. */
inline void Relocate(uint32_t& address, const ResourceMap& map) {
    if (address != 0) {
        address += map.GetOffset(address);
    }
}

/** Relocates a pointer and restores the object it leads to. */
template <typename T>
void RelocateObject(T*& pointer, const ResourceMap& map) {
    map.RestoreObject(pointer);
}

/**
 * Relocates the buckets and the links of a hash map with chained nodes.
 * restoreNode has to restore the key and the value of a node.
 */
template <typename Node, typename RestoreNode>
void RelocateHashMap(Node**& buckets, uint32_t bucketCount, const ResourceMap& map, RestoreNode restoreNode) {
    Relocate(buckets, map);
    for (uint32_t i = 0; i < bucketCount; ++i) {
        Relocate(buckets[i], map);
        for (Node* node = buckets[i]; node != nullptr; node = node->m_next) {
            Relocate(node->m_next, map);
            restoreNode(node);
        }
    }
}

/** The three pointers of a vector: its begin, its end and the end of the storage. */
struct SavedVector {
    void* m_begin;
    void* m_end;
    void* m_storageEnd;

    void Relocate(const ResourceMap& map);  // @ 0x8222CCF8
};

/** The vector that was saved at the place of `saved`; to be used as the initialiser of that same member. */
template <typename T>
std::vector<T> RestoreVector(std::vector<T>& saved, const ResourceMap& map) {
    static_assert(sizeof(std::vector<T>) == sizeof(SavedVector), "std::vector");
    reinterpret_cast<SavedVector&>(saved).Relocate(map);
    SavedVector pointers;  // the result can be at the place of `saved`
    std::memcpy(static_cast<void*>(&pointers), static_cast<const void*>(&saved), sizeof(pointers));
    std::vector<T> result;
    std::memcpy(static_cast<void*>(&result), static_cast<const void*>(&pointers), sizeof(pointers));
    return result;
}

}  // namespace rage

/**
 * Constructor of a pointer that can be a part of a resource (rage's name for
 * the class is not known). Such a pointer is relocated through the map of the
 * current thread; one that is not in the resource being loaded becomes null.
 * @ 0x82121B00
 * Only for an address of 32 bits: the parameter keeps out a pointer of the host, half of which would be lost.
 */
void FixupResourcePointer(uint32_t* pointer);

namespace rage {

template <typename T>
void RelocateOrClear(T*& pointer) {
    if constexpr (sizeof(pointer) == sizeof(uint32_t)) {
        FixupResourcePointer(reinterpret_cast<uint32_t*>(&pointer));
    } else if (ResourceMap::IsLoading(pointer)) {
        ResourceMap::GetCurrent()->Fixup(pointer);
    } else {
        pointer = nullptr;
    }
}

template <typename T>
void ResourceMap::PlacePointer(T*& pointer) {
    RelocateOrClear(pointer);
}

}  // namespace rage
