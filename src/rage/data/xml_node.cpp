/**
 * xml_node.cpp — rage::xmlNode tree links
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A node keeps its first child and its next sibling, so a parent's children
 * form a singly linked list. Most of the game's data classes derive from it.
 */

#include <cstdint>

namespace {

/** Guest layout of rage::xmlNode (vtable @ 0x8203AB8C). */
struct XmlNode {
    uint32_t m_vtable;       // +0x00
    uint32_t m_parent;       // +0x04
    uint32_t m_nextSibling;  // +0x08
    uint32_t m_firstChild;   // +0x0C
};
static_assert(sizeof(XmlNode) == 0x10, "XmlNode size mismatch");

template <typename T>
T* GuestPointer(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

/**
 * xmlTree_9EC0_g @ 0x821A9EC0 | size: 0x48
 *
 * Takes a node out of its parent's list of children.
 */
void Unlink(XmlNode* node) {
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    if (node->m_parent != 0) {
        uint32_t* link = &GuestPointer<XmlNode>(node->m_parent)->m_firstChild;
        while (*link != address) {
            link = &GuestPointer<XmlNode>(*link)->m_nextSibling;
        }
        *link = node->m_nextSibling;
    }
    node->m_nextSibling = 0;
    node->m_parent = 0;
}

}  // namespace

namespace rage {

/**
 * rage::ReleaseSingleton @ 0x821A9420 | size: 0x7C
 *
 * Really the body of rage::xmlNode's destructor: unlinks the node, then
 * deletes its children. Each child unlinks itself, which advances the list.
 */
void ReleaseSingleton(void* object) {
    auto* node = static_cast<XmlNode*>(object);
    node->m_vtable = 0x8203AB8C;
    Unlink(node);
    while (node->m_firstChild != 0) {
        auto* child = GuestPointer<XmlNode>(node->m_firstChild);
        using DestroyFn = void (*)(void* self, int flags);
        const auto* vtable = GuestPointer<const uint32_t>(child->m_vtable);
        reinterpret_cast<DestroyFn>(static_cast<uintptr_t>(vtable[0]))(child, 1);
    }
    node->m_vtable = 0x820276C4;
}

}  // namespace rage
