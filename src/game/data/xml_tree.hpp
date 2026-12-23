/**
 * xml_tree.hpp — the XML reader that fills xmlDataNode objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "xml_data_node.hpp"

struct XmlTree;

/** An element name and the function that creates the object for it. */
struct XmlNodeType {
    using CreateFn = xmlNode* (*)(xmlNode* parent, XmlTree* tree, const char* name);

    char* m_pName = nullptr;        // +0x00  owned
    CreateFn m_pCreate;             // +0x04
    void* m_unk08 = nullptr;        // +0x08  only ever cleared

    ~XmlNodeType();
    void SetName(const char* name);
};

struct XmlNodeTypeArray {
    XmlNodeType* m_pElements = nullptr;     // +0x00
    uint16_t m_count = 0;                   // +0x04
    uint16_t m_capacity = 0;                // +0x06

    ~XmlNodeTypeArray();
    XmlNodeType* Append(int growBy);        // @ 0x821A8588
};

/** Creates the object for an XML element; one copy for each class in the original. */
template <typename Node>
xmlNode* CreateXmlNode(xmlNode*, XmlTree*, const char*) {
    return new Node;
}

// ─────────────────────────────────────────────────────────────────────────────
// XmlTree — rage::xmlTree  [vtable @ 0x8203A928], 0x10 bytes
//
// A document and the classes to create for its elements. Elements without a
// class become xmlNodeString objects.
// ─────────────────────────────────────────────────────────────────────────────
struct XmlTree {
    xmlNode* m_pRoot = nullptr;             // +0x04  owned
    XmlNodeTypeArray m_nodeTypes;           // +0x08

    XmlTree() = default;
    XmlTree(const XmlTree&) = delete;
    XmlTree& operator=(const XmlTree&) = delete;

    virtual ~XmlTree();                                             // [0]  @ 0x821A8070 (deleting: 0x821A8020)
    virtual bool Load(const char* name, int unused, int isReadOnly);        // [1]  @ 0x821A8180
    virtual xmlNode* CreateStringNode(xmlNode* parent, const char* name);   // [2]  @ 0x821A82E8
    virtual void Remove(xmlNode* node);                             // [3]  @ 0x821A83D8
    virtual void InsertFirst(xmlNode* parent, xmlNode* node);       // [4]  @ 0x821A8508
    virtual xmlNode* LoadInto(xmlNode* parent, const char* name);   // [5]  @ 0x821A84A8
    virtual void InsertLast(xmlNode* parent, xmlNode* node);        // [6]  @ 0x821A8450
    virtual void InsertAfter(xmlNode* sibling, xmlNode* node);      // [7]  @ 0x821A83E0
    virtual void vfn_8() {}                                         // [8]
    virtual XmlNodeType* FindNodeType(const char* name);            // [9]  @ 0x821A8268
    virtual xmlNode* CreateNode(xmlNode* parent, const char* name); // [10] @ 0x821A8360
    virtual const char* GetNodeName(xmlNode* node);                 // [11] @ 0x821A8570

    void AddNodeType(const char* name, XmlNodeType::CreateFn create);   // @ 0x821A8218

    template <typename Node>
    void AddNodeType(const char* name) {
        AddNodeType(name, CreateXmlNode<Node>);
    }
};
