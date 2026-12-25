/**
 * xml_node.cpp — nodes of an XML document
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstring>

#include "../../game/data/xml_data_node.hpp"
#include "platform/host_address.h"
#include "rage/memory/alternate_allocator.hpp"
#include "rage/rage_allocator.h"
#include "rage/rage_string.h"

namespace {

/** Replaces an owned string by a copy of another one. */
void ReplaceString(char*& string, const char* text) {
    char* const copy = rage_strDuplicate(text);
    rage_free(string);
    string = copy;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// xmlNode
// ─────────────────────────────────────────────────────────────────────────────

/**
 * xmlNode::~xmlNode @ 0x821A9420 | size: 0x7C (deleting destructor: 0x822145D0)
 *
 * Each child unlinks itself when it is deleted, which advances the list.
 */
xmlNode::~xmlNode() {
    Unlink();
    while (m_pFirstChild != nullptr) {
        delete m_pFirstChild;
    }
}

/** xmlNode::Unlink @ 0x821A9EC0 | size: 0x48 — takes the node out of its parent's list. */
void xmlNode::Unlink() {
    if (m_pParent != nullptr) {
        xmlNode** link = &m_pParent->m_pFirstChild;
        while (*link != this) {
            link = &(*link)->m_pNextSibling;
        }
        *link = m_pNextSibling;
    }
    m_pNextSibling = nullptr;
    m_pParent = nullptr;
}

/** xmlNode::AppendTo @ 0x821A9F08 | size: 0x54 — makes the node the last child of `parent`. */
void xmlNode::AppendTo(xmlNode* parent) {
    if (parent == this) {
        return;
    }
    Unlink();
    m_pParent = parent;
    xmlNode** link = &parent->m_pFirstChild;
    while (*link != nullptr) {
        link = &(*link)->m_pNextSibling;
    }
    *link = this;
}

/** xmlNode::FindPropertyValue @ 0x821A9F60 | size: 0xC4 — null when there is no such property. */
const char* xmlNode::FindPropertyValue(const char* name) const {
    for (int i = 0; i < GetNumProperties(); ++i) {
        if (strcmp(name, GetPropertyName(i)) == 0) {
            return GetPropertyValue(i);
        }
    }
    return nullptr;
}

/** xmlNodeString::GetName @ 0x821AA2B0 | size: 0x14, also in the table of xmlNodeStruct */
const char* xmlNodeString::GetName() const {
    return GetPropertyName(0);
}

/** xmlNode::IsType @ 0x821A9400 | size: 0x20 */
bool xmlNode::IsType(uint32_t typeId) const {
    return typeId == TYPE_XML_NODE_BASE_B;
}

// ─────────────────────────────────────────────────────────────────────────────
// xmlNodeString
// ─────────────────────────────────────────────────────────────────────────────

/** Inlined in the array delete. */
xmlNodeString::Property::~Property() {
    rage_free(m_pValue);
    rage_free(m_pName);
}

void xmlNodeString::Property::Set(const char* name, const char* value) {
    ReplaceString(m_pName, name);
    ReplaceString(m_pValue, value);
}

/** xmlNodeString::xmlNodeString @ 0x821AA060 | size: 0x5C */
xmlNodeString::xmlNodeString(const char* name) {
    xmlNodeString::SetPropertyValue(name, nullptr);
}

/** xmlNodeString::~xmlNodeString @ 0x821AA0C0 | size: 0x74 (deleting destructor) */
xmlNodeString::~xmlNodeString() = default;

xmlNodeString::PropertyArray::~PropertyArray() {
    if (m_capacity != 0) {
        delete[] m_pElements;       // @ 0x821AA680, made by the compiler
    }
}

/** @ 0x8215DD58 | size: 0x8 — grcRenderTargetXenon and others share the code. */
int xmlNodeString::GetNumProperties() const {
    return m_properties.m_count;
}

/** xmlNodeString::GetPropertyName @ 0x821AA138 | size: 0x10 */
const char* xmlNodeString::GetPropertyName(int index) const {
    return m_properties.m_pElements[index].m_pName;
}

/** xmlNodeString::GetPropertyValue @ 0x821AA148 | size: 0x14 */
const char* xmlNodeString::GetPropertyValue(int index) const {
    return m_properties.m_pElements[index].m_pValue;
}

/**
 * xmlNodeString::SetPropertyValue @ 0x821AA160 | size: 0xD0
 *
 * Always adds a property, even when there is one of that name.
 */
void xmlNodeString::SetPropertyValue(const char* name, const char* value) {
    AlternateAllocatorScope alternateAllocator;
    m_properties.Append(16)->Set(name, value);
}

/** xmlNodeString::SetText @ 0x821AA230 | size: 0x4C */
void xmlNodeString::SetText(const char* text) {
    ReplaceString(m_properties.m_pElements[0].m_pValue, text);
}

/** xmlNodeString::RemoveProperty @ 0x821AA280 | size: 0x14 — the name of the element stays. */
void xmlNodeString::RemoveProperty(int index) {
    if (index != 0) {
        m_properties.RemoveAt(index);
    }
}

/** xmlNodeString::InsertProperty @ 0x821AA298 | size: 0x14 */
void xmlNodeString::InsertProperty(int index) {
    if (index != 0) {
        m_properties.InsertAt(index);
    }
}

/** PropertyArray::Append @ 0x821AA2C8 | size: 0x1B4 — a new property at the end; grows by `growBy` when full. */
xmlNodeString::Property* xmlNodeString::PropertyArray::Append(int growBy) {
    if (m_count == m_capacity) {
        m_capacity = static_cast<uint16_t>(m_capacity + growBy);
        Property* const grown = new Property[m_capacity];
        for (int i = 0; i < m_count; ++i) {
            grown[i].Set(m_pElements[i].m_pName, m_pElements[i].m_pValue);
        }
        delete[] m_pElements;
        m_pElements = grown;
    }
    return &m_pElements[m_count++];
}

/**
 * PropertyArray::InsertAt @ 0x821AA480 | size: 0x100
 *
 * Moves the properties from `index` on up by one. The new property keeps the
 * old strings. As in the original, there is no check for a full array.
 */
xmlNodeString::Property* xmlNodeString::PropertyArray::InsertAt(int index) {
    for (int i = m_count; i > index; --i) {
        m_pElements[i].Set(m_pElements[i - 1].m_pName, m_pElements[i - 1].m_pValue);
    }
    ++m_count;
    return &m_pElements[index];
}

/** PropertyArray::RemoveAt @ 0x821AA580 | size: 0x100 */
void xmlNodeString::PropertyArray::RemoveAt(int index) {
    for (int i = index; i < m_count - 1; ++i) {
        m_pElements[i].Set(m_pElements[i + 1].m_pName, m_pElements[i + 1].m_pValue);
    }
    --m_count;
}

/** xmlNodeString::IsType @ 0x821AA028 | size: 0x38 */
bool xmlNodeString::IsType(uint32_t typeId) const {
    return typeId == TYPE_XML_NODE_STRING || typeId == TYPE_XML_NODE_BASE_B;
}

// ─────────────────────────────────────────────────────────────────────────────
// xmlRoot
// ─────────────────────────────────────────────────────────────────────────────

/** xmlRoot::GetPropertyName @ 0x82227AC0 | size: 0xC, also used for GetName */
const char* xmlRoot::GetPropertyName(int index) const {
    (void)index;
    return "root";
}

/** xmlRoot::GetPropertyValue @ 0x82227AB0 | size: 0xC */
const char* xmlRoot::GetPropertyValue(int index) const {
    (void)index;
    return "";
}

/** xmlRoot::IsType @ 0x82227B50 | size: 0x38 */
bool xmlRoot::IsType(uint32_t typeId) const {
    return typeId == TYPE_XML_ROOT || typeId == TYPE_XML_NODE_BASE_B;
}

// ─────────────────────────────────────────────────────────────────────────────
// Nodes in guest layout
//
// Some game classes still embed a node as raw bytes with 32-bit addresses.
// This is ~xmlNode for them; it goes away when they derive from xmlNode.
// ─────────────────────────────────────────────────────────────────────────────
namespace {

/** Guest layout of rage::xmlNode (vtable @ 0x8203AB8C). */
struct GuestXmlNode {
    uint32_t m_vtable;       // +0x00
    uint32_t m_parent;       // +0x04
    uint32_t m_nextSibling;  // +0x08
    uint32_t m_firstChild;   // +0x0C
};
static_assert(sizeof(GuestXmlNode) == 0x10, "GuestXmlNode size mismatch");

template <typename T>
T* GuestPointer(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
}

void UnlinkGuestNode(GuestXmlNode* node) {
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    if (node->m_parent != 0) {
        uint32_t* link = &GuestPointer<GuestXmlNode>(node->m_parent)->m_firstChild;
        while (*link != address) {
            link = &GuestPointer<GuestXmlNode>(*link)->m_nextSibling;
        }
        *link = node->m_nextSibling;
    }
    node->m_nextSibling = 0;
    node->m_parent = 0;
}

}  // namespace

namespace rage {

/** ~xmlNode for a node in guest layout; see the note above. */
void ReleaseSingleton(void* object) {
    auto* node = static_cast<GuestXmlNode*>(object);
    node->m_vtable = 0x8203AB8C;
    UnlinkGuestNode(node);
    while (node->m_firstChild != 0) {
        auto* child = GuestPointer<GuestXmlNode>(node->m_firstChild);
        using DestroyFn = void (*)(void* self, int flags);
        const auto* vtable = GuestPointer<const uint32_t>(child->m_vtable);
        reinterpret_cast<DestroyFn>(static_cast<uintptr_t>(vtable[0]))(child, 1);
    }
    node->m_vtable = 0x820276C4;
}

}  // namespace rage
