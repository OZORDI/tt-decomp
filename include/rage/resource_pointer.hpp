/**
 * resource_pointer.hpp — pointers of objects that can be part of a resource file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Their default constructors find out by themselves whether they run over an object that was just loaded. If so they
 * turn the saved address into the real one, otherwise the pointer becomes null. The original has a copy of each
 * constructor for every type; the names of the classes are ours.
 */
#pragma once

#include <new>

#include "rage/data/resource_map.hpp"

namespace rage {

/** Pointer to something that belongs to another object of the resource. */
template <class T> class ResourcePointer {
public:
    ResourcePointer() { ResourceMap::PlacePointer(m_pObject); }    // @ 0x82121B00
    ResourcePointer(T* pObject) : m_pObject(pObject) {}

    T* operator->() const { return m_pObject; }
    operator T*() const { return m_pObject; }

private:
    T* m_pObject;
};

/** Calls the constructor for resources. Types that need something else have an overload. */
template <class T> void ConstructInResource(T* pObject, const ResourceMap& map) {
    new (pObject) T(map);
}

/**
 * Pointer to an object of its own. The constructor also calls that of the object for resources. Nothing is deleted
 * automatically.
 *
 * Copies: grcVertexBuffer 0x820EECA8, grcIndexBuffer 0x820EEDD8, grmGeometryBuffers 0x820EEB18, grmShaderGroup
 * 0x8225CD18, AnimSkeletonData 0x8225CE48, grmEdgeModel 0x8225CF78, rmcLod 0x8225DB10, grmModel 0x8225DC40,
 * grbBlendShape 0x8225D0B8, grbMorphable 0x8241F7D8, grbTarget 0x8241F448, grcFvf 0x82157DF0.
 */
template <class T> class ResourceOwner {
public:
    // Not inline: for a new object the compiler would know that the pointer has no value yet.
    [[gnu::noinline]] ResourceOwner() {
        if (!ResourceMap::IsLoading(m_pObject)) {
            m_pObject = nullptr;
            return;
        }
        ResourceMap::GetCurrent()->Fixup(m_pObject);
        if (m_pObject != nullptr) {
            ConstructInResource(m_pObject, *ResourceMap::GetCurrent());
        }
    }
    ResourceOwner(T* pObject) : m_pObject(pObject) {}

    T* operator->() const { return m_pObject; }
    operator T*() const { return m_pObject; }

private:
    T* m_pObject;
};

/** For the elements of an atArray that was loaded. */
template <class T> void PlaceElement(ResourcePointer<T>& element) {
    new (&element) ResourcePointer<T>;
}
template <class T> void PlaceElement(ResourceOwner<T>& element) {
    new (&element) ResourceOwner<T>;
}

}  // namespace rage
