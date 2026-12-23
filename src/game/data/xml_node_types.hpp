/**
 * xml_node_types.hpp — helpers for the classes that are read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "xml_tree.hpp"

extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0
extern "C" void rage_free(void* block);                     // @ 0x820C00C0
extern void* lbl_8203A928[];                                // @ 0x8203A928  vtable of rage::xmlTree

/** An array that is allocated once for a known number of entries. */
template <typename T>
struct xmlArray {
    T*       m_pData = nullptr;     // +0x00
    uint16_t m_count = 0;           // +0x04
    uint16_t m_capacity = 0;        // +0x06

    xmlArray() = default;
    xmlArray(const xmlArray&) = delete;
    xmlArray& operator=(const xmlArray&) = delete;
    ~xmlArray() { delete[] m_pData; }

    /** For pointers this is @ 0x820C8E30, which is often expanded inline. The count stays as it is. */
    void Allocate(uint32_t capacity) {
        m_pData = capacity != 0 ? new T[capacity] : nullptr;
        m_capacity = static_cast<uint16_t>(capacity);
    }
    /** The entries are allocated only once. @ 0x8240A250 for 32-bit entries */
    void SetCount(uint32_t count) {
        if (m_capacity == 0) {
            Allocate(count);
        }
        m_count = static_cast<uint16_t>(count);
    }
    void Clear() {
        delete[] m_pData;
        m_pData = nullptr;
        m_count = 0;
        m_capacity = 0;
    }
    void Append(const T& value) { m_pData[m_count++] = value; }
    T& operator[](int index) { return m_pData[index]; }
    const T& operator[](int index) const { return m_pData[index]; }
};

/** Creates the object for an XML element; one copy for each class in the original. */
template <typename Node>
xmlDataNode* CreateXmlNode() {
    return new Node;
}

/** Tells the XML reader about an element. Expanded inline in the original. */
template <typename Node>
void AddXmlNodeType(XmlTree& tree, const char* elementName) {
    XmlNodeType* const type = xmlTree_AddNodeType(&tree.m_pNodeTypes, 16);
    char* const name = rage_strDuplicate(elementName);
    rage_free(type->m_pName);
    type->m_pName = name;
    type->m_pCreate = CreateXmlNode<Node>;
    type->m_unk08 = nullptr;
}

/** An empty document. */
inline XmlTree MakeXmlTree() {
    return {lbl_8203A928, nullptr, nullptr, 0, 0};
}
