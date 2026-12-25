/**
 * gm_scene_graph.cpp — the scene graph of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "gm_scene_graph.hpp"

#include "game/ball/pong_ball.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/replay_director.hpp"
#include "game/data/player_slots.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/match/gm_logic_node.hpp"
#include "game/network/pong_network_props.hpp"
#include "graphics/fx_ambient_mgr.hpp"
#include "graphics/fx_special_fx.hpp"
#include "scene/sg_drawable.hpp"

/** gmSceneGraph::AddNodeTypes @ 0x823D7930 | size: 0x320 (was atSingleton_vfn_12_7930_1) */
void gmSceneGraph::AddNodeTypes() {
    AddNodeType<sgNode>("sgNode");                              // CreateXmlNode<sgNode> @ 0x8212B2B0
    AddNodeType<sgRMDrawable>("sgRMDrawable");                  // CreateXmlNode<sgRMDrawable> @ 0x823D8D28
    AddNodeType<gmLogicNode>("gmLogicNode");                    // CreateXmlNode<gmLogicNode> @ 0x82101E48
    AddNodeType<gmBallNode>("gmBallNode");                      // CreateXmlNode<gmBallNode> @ 0x82280950
    AddNodeType<pongCameraMgr>("pongCameraMgr");                // CreateXmlNode<pongCameraMgr> @ 0x82165840
    AddNodeType<lvlLevelMgr>("lvlLevelMgr");                    // CreateXmlNode<lvlLevelMgr> @ 0x8223FDC0
    AddNodeType<plrPlayerMgr>("plrPlayerMgr");                  // CreateXmlNode<plrPlayerMgr> @ 0x82188B80
    AddNodeType<fxSpecialFx>("fxSpecialFx");                    // CreateXmlNode<fxSpecialFx> @ 0x82426F50
    AddNodeType<fxAmbientMgr>("fxAmbientMgr");                  // CreateXmlNode<fxAmbientMgr> @ 0x8237DB58
    AddNodeType<pongCSReplayDirector>("pongCSReplayDirector");  // CreateXmlNode<pongCSReplayDirector> @ 0x824223C0
    AddNodeType<plrPropMgr>("plrPropMgr");                      // CreateXmlNode<plrPropMgr> @ 0x823D4678
    AddNodeType<pongInlineCinematics>("pongInlineCinematics");  // CreateXmlNode<pongInlineCinematics> @ 0x821694C0
}
