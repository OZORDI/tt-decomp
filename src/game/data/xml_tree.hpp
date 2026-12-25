/**
 * xml_tree.hpp — the XML reader that fills xmlNodeStruct objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"
#include "xml_data_node.hpp"

namespace rage { class xmlTree; }
using XmlTree = rage::xmlTree;     // the name that the project uses

/** Element of a list that a node type can own. The game never makes one, so its meaning is not known. */
struct XmlNodeTypeItem {
    virtual ~XmlNodeTypeItem() = default;

    uint32_t m_reservedAtStart;     // +0x04  purpose unknown
    XmlNodeTypeItem* m_pNext;       // +0x08
};

/** An element name and the function that creates the object for it. */
struct XmlNodeType {
    using CreateFn = xmlNode* (*)(xmlNode* parent, XmlTree* tree, const char* name);

    ConstString m_name;                     // +0x00
    CreateFn m_pCreate;                     // +0x04
    XmlNodeTypeItem* m_pItems = nullptr;    // +0x08  owned; a copy shares them

    XmlNodeType() = default;
    XmlNodeType(const XmlNodeType&) = delete;
    XmlNodeType& operator=(const XmlNodeType&) = default;
    ~XmlNodeType();                         // @ 0x821A8118
};

/** Creates the object for an XML element; one copy for each class in the original. */
template <typename Node>
xmlNode* CreateXmlNode(xmlNode*, XmlTree*, const char*) {
    return new Node;
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// xmlTree  [vtable @ 0x8203A928], 0x10 bytes
//
// A document and the classes to create for its elements. Elements without a
// class become xmlNodeString objects.
// ─────────────────────────────────────────────────────────────────────────────
class xmlTree : public datBase {
public:
    xmlNode* m_pRoot = nullptr;             // +0x04  owned
    atArray<XmlNodeType> m_nodeTypes;       // +0x08  atArray<XmlNodeType>::Append @ 0x821A8588

    xmlTree() = default;
    xmlTree(const xmlTree&) = delete;
    xmlTree& operator=(const xmlTree&) = delete;

    ~xmlTree() override;                                            // [0]  @ 0x821A8070 (deleting: 0x821A8020)
    virtual bool Load(const char* name, int unused, bool isReadOnly);       // [1]  @ 0x821A8180
    virtual xmlNode* CreateStringNode(xmlNode* parent, const char* name);   // [2]  @ 0x821A82E8
    virtual void Remove(xmlNode* node);                             // [3]  @ 0x821A83D8
    virtual void InsertFirst(xmlNode* parent, xmlNode* node);       // [4]  @ 0x821A8508
    virtual xmlNode* LoadInto(xmlNode* parent, const char* name);   // [5]  @ 0x821A84A8
    virtual void InsertLast(xmlNode* parent, xmlNode* node);        // [6]  @ 0x821A8450
    virtual void InsertAfter(xmlNode* sibling, xmlNode* node);      // [7]  @ 0x821A83E0
    virtual void OnReservedAfterInsertAfter() {}                    // [8] no caller found, purpose unknown
    virtual XmlNodeType* FindNodeType(const char* name);            // [9]  @ 0x821A8268
    virtual xmlNode* CreateNode(xmlNode* parent, const char* name); // [10] @ 0x821A8360
    virtual const char* GetNodeName(xmlNode* node);                 // [11] @ 0x821A8570

    void AddNodeType(const char* name, XmlNodeType::CreateFn create);   // @ 0x821A8218

    template <typename Node>
    void AddNodeType(const char* name) {
        AddNodeType(name, CreateXmlNode<Node>);
    }

    /** Registers the class of `node` under the name of its element. The original has that name as a constant here. */
    template <typename Node>
    void AddNodeType(const Node& node) {
        AddNodeType(node.Node::GetTypeName(), CreateXmlNode<Node>);     // the class is exact, so no virtual call
    }
};

}  // namespace rage
