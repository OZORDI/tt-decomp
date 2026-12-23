/**
 * sg_node.cpp — sgNode, the base of everything in the scene graph
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "sg_node.hpp"

/** sgNode::IsType @ 0x8212B330 | size: 0x20 */
bool sgNode::IsType(uint32_t typeId) const {
    return typeId == TYPE_SG_NODE;
}

/** sgNode::GetTypeName @ 0x8212B2A0 | size: 0xC */
const char* sgNode::GetTypeName() const {
    return "sgNode";
}
