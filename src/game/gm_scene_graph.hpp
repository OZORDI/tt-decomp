/**
 * gm_scene_graph.hpp — the scene graph of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "scene/sg_scene_graph.hpp"

/** gmSceneGraph — knows the nodes of the game [vtable @ 0x82059254 is that of atSingleton<gmSceneGraph>] */
class gmSceneGraph : public sgSceneGraph {
public:
    void AddNodeTypes() override;       // [12] @ 0x823D7930
};
