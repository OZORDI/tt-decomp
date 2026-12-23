/**
 * sg_node.hpp — sgNode, the base of everything in the scene graph
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/data/xml_data_node.hpp"

/** Type ids of the scene graph's classes, see xml_data_node.hpp. */
enum : uint32_t {
    TYPE_SG_NODE            = 0x825C93D0,
    TYPE_SG_RM_DRAWABLE     = 0x825C2D78,
    TYPE_SG_PHYSICAL_OBJECT = 0x825C2D74,
};

/**
 * sgNode — [vtable @ 0x8203338C], 0x10 bytes
 *
 * The scene graph calls these functions for all of its nodes, see sgSceneGraph.
 */
class sgNode : public xmlDataNode {
public:
    sgNode() = default;
    /** For an object in a resource file. @ 0x8212B3B0 */
    explicit sgNode(const rage::ResourceMap& map) : xmlDataNode(map) {}
    ~sgNode() override {}                               // [0]  @ 0x8212B350

    bool IsType(uint32_t typeId) const override;        // [20] @ 0x8212B330
    void RegisterFields() override {}                   // [21]
    const char* GetTypeName() const override;           // [22] @ 0x8212B2A0
    virtual void Initialize() {}                        // [23]
    virtual void Terminate() {}                         // [24]
    virtual void Reset() {}                             // [25]
    virtual void Restart() {}                           // [26]
    virtual void Update() {}                            // [27]
    virtual void PostUpdate() {}                        // [28]
    virtual void Draw() {}                              // [29]
    virtual void DrawDebug() {}                         // [30]
};
static_assert(sizeof(void*) != 4 || sizeof(sgNode) == 0x10, "sgNode");
