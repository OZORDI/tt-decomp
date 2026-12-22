/**
 * xml_tree.hpp — the XML reader that fills xmlDataNode objects
 */
#pragma once

#include <cstdint>

#include "xml_data_node.hpp"

/** An element name and the function that creates the object for it. */
struct XmlNodeType {
    char* m_pName;
    xmlDataNode* (*m_pCreate)();
    void* m_unk08;
};

/** rage::xmlTree  [vtable @ 0x8203A928] */
struct XmlTree {
    void* m_pVtable;
    xmlDataNode* m_pRoot;           // +0x04
    XmlNodeType* m_pNodeTypes;      // +0x08
    uint16_t m_nodeTypeCount;       // +0x0C
    uint16_t m_nodeTypeCapacity;    // +0x0E
};

extern "C" void xmlTree_Destroy(void* tree);                                    // @ 0x821A8070
extern bool xmlTree_Load(XmlTree* tree, const char* name, void* unk, int unk2); // @ 0x821A8180
extern XmlNodeType* xmlTree_AddNodeType(XmlNodeType** array, uint32_t growBy);  // @ 0x821A8588
