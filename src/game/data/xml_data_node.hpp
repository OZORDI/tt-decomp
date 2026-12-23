/**
 * xml_data_node.hpp — base class of the game data read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The XML reader creates one object per element, asks it to register its
 * fields, fills them in and then calls the "loaded" hooks. The original base
 * class is rage::xmlNodeStruct.
 */
#pragma once

#include <cstdint>

#include "rage/data/resource_map.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// xmlDataNode — the parts of rage::xmlNodeStruct these classes use
//
// Only the virtuals that are called or overridden here are declared, so the
// slot numbers in the comments are those of the original vtable, not of this
// class.
// ─────────────────────────────────────────────────────────────────────────────
struct xmlDataNode {
    void* m_pParent = nullptr;        // +0x04
    xmlDataNode* m_pNextSibling = nullptr;   // +0x08
    xmlDataNode* m_pFirstChild = nullptr;    // +0x0C

    /** Makes a node the last child, taking it from its old parent. Always inlined. */
    void AppendChild(xmlDataNode* child) {
        if (child == this)
            return;
        if (child->m_pParent != nullptr) {
            xmlDataNode** link = &static_cast<xmlDataNode*>(child->m_pParent)->m_pFirstChild;
            while (*link != child)
                link = &(*link)->m_pNextSibling;
            *link = child->m_pNextSibling;
        }
        child->m_pNextSibling = nullptr;
        child->m_pParent = this;
        xmlDataNode** link = &m_pFirstChild;
        while (*link != nullptr)
            link = &(*link)->m_pNextSibling;
        *link = child;
    }

    virtual ~xmlDataNode();                         // [0]  @ 0x822145D0 (body 0x821A9420)
    virtual void PostLoadProperties();              // [2]  @ 0x821A8988 (was OnFieldsLoaded)
    virtual void PostLoadChildren() {}              // [3]  empty in the base (was OnChildrenLoaded)
    virtual const char* GetName() const;            // [19] @ 0x821AA2B0
    virtual bool IsType(uint32_t typeId) const = 0; // [20]
    virtual void RegisterFields() = 0;              // [21]
    virtual const char* GetTypeName() const = 0;    // [22] name of the XML element (was GetKey)
};

/** The node "root" of an XML file, without fields of its own (vtable @ 0x8204E28C). */
struct xmlRoot : xmlDataNode {
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x82227B50  TODO: not written yet
    void RegisterFields() override {}             // [21]
    const char* GetTypeName() const override;     // [12] @ 0x82227AC0  "root"  TODO: not written yet

    /** Finds a root node again in a loaded resource; its children are lost. @ 0x820CFB88 */
    static void Restore(const rage::ResourceMap& map, xmlDataNode*& root) {
        rage::Relocate(root, map);
        if (root != nullptr)
            new (root) xmlRoot;
    }
};

// Field type descriptors for RegisterSerializedField, passed by address.
extern void* g_boolFieldType;       // @ 0x825CAF80
extern void* g_stringFieldType;     // @ 0x825CAF88
extern void* g_xmlType_Int;         // @ 0x825CAF90
extern void* g_floatFieldType;      // @ 0x825CAF94

// Tells the XML reader where to store an attribute. @ 0x821A8F58
void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

// Type ids are variables that hold their own address, so the game compares
// against these constants.
enum : uint32_t {
    TYPE_XML_NODE_BASE_A = 0x825C803C,  // the two base classes, xmlNodeStruct
    TYPE_XML_NODE_BASE_B = 0x825C8038,  // and xmlNode; order not determined
};

// What every IsType override does.
inline bool IsTypeOrBase(uint32_t typeId, uint32_t ownTypeId) {
    return typeId == ownTypeId || typeId == TYPE_XML_NODE_BASE_A || typeId == TYPE_XML_NODE_BASE_B;
}
