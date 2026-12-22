/**
 * pong_camera_graph.cpp — The graph of shots that the replay and inline cinematics walk
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Guest-memory overlays: pointers are 32-bit guest addresses. CameraGraph is
 * pongCameraState and CameraGraphSet is pongCamGovernor (see pong_camera.hpp). Names
 * describe how the functions below use each field.
 */

#include <cstddef>
#include <cstdint>
#include <cstring>

extern uint8_t  g_cameraResetFlag;       // @ 0x8260641A
extern int32_t  g_cameraOnceTimerState;  // @ 0x826064C0
extern int32_t  g_cameraHitCount;        // @ 0x826064C4
extern float    g_cameraTransitionTime;  // @ 0x826064BC
extern uint32_t g_cameraShotMasks;       // @ 0x826064D0
extern uint32_t g_pReplayMgr;            // @ 0x8271A2EC — guest address of the game data block

// Not decompiled.
extern uint8_t pongCameraMgr_C450_g(void* node);                     // @ 0x8220C450 — is the node usable
extern void    pongCameraMgr_7EA8_g(void* graph, void* graphs, int immediate);  // @ 0x82167EA8 — follows a transition
extern void    game_85F0(void* graph, void* graphs);                 // @ 0x821685F0 — starts the current node's shot
extern int     pg_2C08_g(void* shuffle);                             // @ 0x821B2C08 — next index of a shuffled order
extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key);  // @ 0x821DC2A0 (was pg_C2A0_g) — record of the current match
extern void*   g_pLevelDataManager;                                  // registry
extern void*   g_pGameData;                                          // @ 0x825EAB28

void CameraGraph_SetCurrentNode(void* graph, void* graphs, int index);
void pongCameraMgr_8CB0_2hr(void* graphs);

namespace {

template <typename T>
T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

// The graph a node links to, as it is described in the camera data.
struct CameraNodeLink {
    uint8_t  _pad_0x00[0x10];
    int32_t  graphIndex;  // +0x10  index into CameraGraphSet::graphs
    uint8_t  _pad_0x14[8];
    int32_t  isRandom;    // +0x1C  > 0 = start at a random node
    uint8_t  _pad_0x20[4];
    uint32_t shot;        // +0x24  guest CameraShotData*, in what a leaf node points to
    uint32_t condition;   // +0x28  see IsAllowedNow
    uint8_t  _pad_0x2C[4];
    uint32_t nodes;       // +0x30  guest CameraNode**
    uint16_t nodeCount;   // +0x34
};
static_assert(offsetof(CameraNodeLink, nodes) == 0x30, "CameraNodeLink::nodes");

// The shot of a leaf node.
struct CameraShotData {
    uint8_t  _pad_0x00[0x3C];
    uint32_t condition;  // +0x3C  see IsAllowedNow
};

struct CameraNode {
    uint8_t  _pad_0x00[0x10];
    int32_t  index;  // +0x10  this node's index in its graph
    uint8_t  _pad_0x14[8];
    uint8_t  isLeaf;  // +0x1C  0 = the node links to another graph
    uint8_t  _pad_0x1D[3];
    uint32_t transitions;      // +0x20  guest CameraTransition**
    uint16_t transitionCount;  // +0x24
    uint8_t  _pad_0x26[2];
    uint32_t link;  // +0x28  guest CameraNodeLink*
};
static_assert(offsetof(CameraNode, isLeaf) == 0x1C, "CameraNode::isLeaf");
static_assert(offsetof(CameraNode, link) == 0x28, "CameraNode::link");

struct CameraTransition {
    uint8_t  _pad_0x00[0x34];
    uint32_t target;  // +0x34  guest CameraNode*
};

struct CameraNodeTable {
    uint8_t  _pad_0x00[0x30];
    uint32_t nodes;  // +0x30  guest CameraNode**
};

struct CameraGraph {
    uint8_t  _pad_0x00[4];
    uint32_t nodeTable;     // +0x04  guest CameraNodeTable*
    int32_t  currentIndex;  // +0x08
    int32_t  startIndex;    // +0x0C  set by PickStartNode
    uint32_t shuffle;       // +0x10  guest object; the shuffled node order starts at +0x04

    CameraNode* NodeAt(int index) const {
        const uint32_t nodes = GuestPtr<const CameraNodeTable>(nodeTable)->nodes;
        return GuestPtr<CameraNode>(GuestPtr<const uint32_t>(nodes)[index]);
    }
};

struct CameraGraphSet {
    uint8_t  _pad_0x00[4];
    uint32_t rootGraph;  // +0x04  guest CameraGraph*
    uint8_t  _pad_0x08[8];
    int32_t  field_0x10[3];  // +0x10  reset to -1
    uint8_t  _pad_0x1C[4];
    uint32_t graphs;  // +0x20  guest CameraGraph**

    CameraGraph* LinkedGraph(const CameraNode& node) const {
        const int index = GuestPtr<const CameraNodeLink>(node.link)->graphIndex;
        return GuestPtr<CameraGraph>(GuestPtr<const uint32_t>(graphs)[index]);
    }
};
static_assert(offsetof(CameraGraphSet, graphs) == 0x20, "CameraGraphSet::graphs");

// Offsets inside the game data block.
constexpr uint32_t kElapsedTimeOffset = 0x68CE4;
constexpr uint32_t kField68CECOffset  = 0x68CEC;
constexpr uint32_t kField68D04Offset  = 0x68D04;
constexpr uint32_t kResetParamsOffset = 0x68D24;

void ResetTransitionGlobals() {
    g_cameraOnceTimerState = 0;
    g_cameraHitCount       = 0;
    g_cameraTransitionTime = *GuestPtr<const float>(g_pReplayMgr + kElapsedTimeOffset);
    g_cameraShotMasks      = 0;
}

/**
 * pg_78A0_fw @ 0x821678A0 | size: 0xAC
 *
 * Shots can be limited to matches whose record has the flag at +0x20 set, or not set.
 */
bool IsAllowedNow(const CameraNode* node) {
    const uint32_t matchKey = *reinterpret_cast<const uint32_t*>(static_cast<const char*>(g_pGameData) + 0x28);
    const bool flag = static_cast<const uint8_t*>(xmlNodeStruct_GetChild(g_pLevelDataManager, matchKey))[0x20] != 0;

    const CameraNodeLink* link = GuestPtr<const CameraNodeLink>(node->link);
    const uint32_t condition =
        node->isLeaf != 0 ? GuestPtr<const CameraShotData>(link->shot)->condition : link->condition;
    switch (condition) {
        case 0:  return true;
        case 1:  return flag;
        case 2:  return !flag;
        default: return false;
    }
}

/**
 * pg_7CE0 @ 0x82167CE0 | size: 0x10C
 *
 * If the graph, or the first one below it that is random, starts at a random node:
 * draws the next node of its shuffled order, and moves on from nodes whose shot is not
 * allowed now.
 */
void PickStartNode(const CameraGraphSet* graphs, const CameraNodeLink* link) {
    while (link->isRandom <= 0) {
        const CameraNode* first = GuestPtr<const CameraNode>(*GuestPtr<const uint32_t>(link->nodes));
        if (first->isLeaf != 0) return;
        link = GuestPtr<const CameraNodeLink>(first->link);
    }

    CameraGraph* graph = GuestPtr<CameraGraph>(GuestPtr<const uint32_t>(graphs->graphs)[link->graphIndex]);
    int index = pg_2C08_g(GuestPtr<void>(graph->shuffle + 4));

    // The first node is where the shuffled order is entered from, so it only leads to
    // the others, through its transitions.
    const CameraNode* first = GuestPtr<const CameraNode>(*GuestPtr<const uint32_t>(link->nodes));
    const uint32_t* transitions = GuestPtr<const uint32_t>(first->transitions);
    const auto isAllowed = [&](int i) {
        return IsAllowedNow(GuestPtr<const CameraNode>(GuestPtr<const CameraTransition>(transitions[i])->target));
    };
    if (!isAllowed(index)) {
        const int choices = link->nodeCount - 1;
        for (int tries = 0; tries < choices - 1; ++tries) {
            index = (index + 1) % choices;
            if (isAllowed(index)) break;
        }
    }
    graph->startIndex = index;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_77E8_w  @ 0x821677E8 | size: 0xB8
// Follows links from the current node. Returns 1 on reaching a leaf node; returns 0
// if a node has transitions of its own or fails the C450 check.
// ─────────────────────────────────────────────────────────────────────────────
int pongCameraMgr_77E8_w(void* selfPtr, void* statePtr) {
    const CameraGraph*    graph  = static_cast<const CameraGraph*>(selfPtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    for (;;) {
        CameraNode* node = graph->NodeAt(graph->currentIndex);
        if (!pongCameraMgr_C450_g(node)) return 0;
        if (node->transitionCount != 0) return 0;
        if (node->isLeaf != 0) return 1;
        graph = graphs->LinkedGraph(*node);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_7C18  @ 0x82167C18 | size: 0xC4
// Makes nodePtr the graph's current node and resets the transition globals.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_7C18(void* selfPtr, void* nodePtr, void* statePtr, uint8_t immediateFlag) {
    const CameraNode*     node   = static_cast<const CameraNode*>(nodePtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    ResetTransitionGlobals();
    CameraGraph_SetCurrentNode(selfPtr, statePtr, node->index);

    if (immediateFlag != 0) {
        pongCameraMgr_7EA8_g(selfPtr, statePtr, 0);
    } else if (node->isLeaf == 0) {
        pongCameraMgr_7EA8_g(graphs->LinkedGraph(*node), statePtr, 1);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// CameraGraph_SetCurrentNode  @ 0x82167DF0 (was pongCameraMgr_7DF0_2hr) | size: 0xB4
// Sets the graph's current node, resets any linked graph to its first node, and
// prepares the graphs that the node's transitions lead to.
// ─────────────────────────────────────────────────────────────────────────────
void CameraGraph_SetCurrentNode(void* selfPtr, void* statePtr, int index) {
    CameraGraph*          graph  = static_cast<CameraGraph*>(selfPtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    graph->currentIndex    = index;
    const CameraNode* node = graph->NodeAt(index);

    if (node->isLeaf == 0) CameraGraph_SetCurrentNode(graphs->LinkedGraph(*node), statePtr, 0);

    for (int i = 0; i < node->transitionCount; ++i) {
        const uint32_t transition = GuestPtr<const uint32_t>(node->transitions)[i];
        const CameraNode* target =
            GuestPtr<const CameraNode>(GuestPtr<const CameraTransition>(transition)->target);
        if (target->isLeaf == 0) PickStartNode(graphs, GuestPtr<const CameraNodeLink>(target->link));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_8C10  @ 0x82168C10 | size: 0xA0
// Restarts the root graph from its first node.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_8C10(void* selfPtr) {
    CameraGraphSet* graphs = static_cast<CameraGraphSet*>(selfPtr);

    g_cameraResetFlag = 0;
    for (int32_t& field : graphs->field_0x10) field = -1;
    ResetTransitionGlobals();

    CameraGraph_SetCurrentNode(GuestPtr<void>(graphs->rootGraph), selfPtr, 0);
    pongCameraMgr_7EA8_g(GuestPtr<void>(graphs->rootGraph), selfPtr, 1);
    pongCameraMgr_8CB0_2hr(selfPtr);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_8CB0_2hr  @ 0x82168CB0 | size: 0x88
// If a reset is pending, restores default values in the game data block, then
// starts the shot of the root graph's current node.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_8CB0_2hr(void* selfPtr) {
    if (g_cameraResetFlag != 0) {
        static const float kDefaults[7] = {0.5f, 0.0f, 20.0f, 1.0f, 1.0f, 2.0f, 1.0f};
        std::memcpy(GuestPtr<void>(g_pReplayMgr + kResetParamsOffset), kDefaults,
                    sizeof(kDefaults));
        *GuestPtr<float>(g_pReplayMgr + kField68CECOffset) = 1.0f;
        g_cameraResetFlag = 0;
    }
    *GuestPtr<float>(g_pReplayMgr + kField68D04Offset) = 0.8f;

    game_85F0(GuestPtr<void>(static_cast<const CameraGraphSet*>(selfPtr)->rootGraph), selfPtr);
}
