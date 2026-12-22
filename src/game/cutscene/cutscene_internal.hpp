/**
 * cutscene_internal.hpp — declarations shared by the cut scene files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/gd_shot_data.hpp"
#include "game/data/xml_tree.hpp"
#include "game/random_order.hpp"

extern void rage_debugLog(const void* fmt, ...);            // @ 0x8240E6D0, no-op in the shipped game
extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0
extern "C" void rage_free(void* block);                     // @ 0x820C00C0

extern void* lbl_8203A928[];            // @ 0x8203A928  vtable of rage::xmlTree
extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotListsView
extern int32_t g_cutSceneShotSetIndex;  // @ 0x825C46C4  which shot set is "CutScene"; -1 until it is found

/** The shots cut scenes choose from. */
inline gdShotSet* GetCutSceneShotSet() {
    gdNamedShot* const set = static_cast<const gdShotListsView*>(g_pShotDataMgr)->m_ppShotSets[g_cutSceneShotSetIndex];
    return reinterpret_cast<gdShotSet*>(set);
}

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
