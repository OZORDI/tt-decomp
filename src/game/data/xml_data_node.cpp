/**
 * xml_data_node.cpp — base class of the game data read from XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "xml_data_node.hpp"

#include "rage/data/resource_map.hpp"

#include <new>

extern "C" void xmlNodeStruct_BaseInitialize(void* node);   // @ 0x821A8988
namespace rage {
void ReleaseSingleton(void* object);                        // @ 0x821A9420  rage::xmlNode destructor body
}

xmlDataNode::~xmlDataNode() {
    rage::ReleaseSingleton(this);
}

void xmlDataNode::PostLoadProperties() {
    xmlNodeStruct_BaseInitialize(this);
}

/**
 * rage::xmlNodeStruct::GetName @ 0x821AA2B0 | size: 0x14
 *
 * Calls slot 12 (0x821A9038) with level 0, which returns the element name.
 */
const char* xmlDataNode::GetName() const {
    return GetTypeName();
}

/** xmlRoot::Restore @ 0x820CFB88 | size: 0x60 */
void xmlRoot::Restore(const rage::ResourceMap& map, xmlDataNode*& root) {
    rage::Relocate(root, map);
    if (root)
        new (root) xmlRoot;
}
