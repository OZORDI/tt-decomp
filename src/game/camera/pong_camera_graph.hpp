/**
 * pong_camera_graph.hpp — what chooses the shots of replays and of cinematics during play
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The graphs are described in game/data/gd_clip_data.hpp.
 */
#pragma once

#include <cstdint>

#include "game/random_order.hpp"
#include "pong_camera_conditions.hpp"

struct gdCamData;
struct gdCameraDef;
struct gdCameraInst;
class pongCamGovernor;

/** pongRandomizer — vtable @ 0x8203607C, the order of the nodes of a "PickOneOf" graph. */
class pongRandomizer : public aRandomizer {              // +0x04
public:
    explicit pongRandomizer(int32_t count) { Init(count, false, false); }
    virtual ~pongRandomizer() = default;                  // [0]  @ 0x82166E40
};

/** pongCameraState — vtable @ 0x82036058, a graph of cameras and the node it is at. */
class pongCameraState {
public:
    explicit pongCameraState(gdCameraDef* pDef);
    virtual ~pongCameraState();                           // [0]  @ 0x82167770

    /** Follows graphs in graphs. True at a shot that is left when it is over and has no way out. @ 0x821677E8 */
    bool IsAtFinalShot(const pongCamGovernor* pGovernor) const;

    /** Goes to a node, and to the first node of the graph it shows, if any. @ 0x82167DF0 */
    void SetCurrentNode(pongCamGovernor* pGovernor, int32_t node);

    /** Goes to a node, then looks whether that one can be left at once. @ 0x82167C18 */
    void TakeTransition(const gdCameraInst* pTarget, pongCamGovernor* pGovernor, bool isFirst);

    /**
     * Takes the first way out of the current node whose condition is met. Returns whether there was one.
     * isFirst is false in the search that follows a transition; that one may not use the same condition again.
     * @ 0x82167EA8
     */
    bool FollowTransitions(pongCamGovernor* pGovernor, bool isFirst);

    /** Shows the shot of the current node. @ 0x821685F0 */
    void StartShot(pongCamGovernor* pGovernor);

    const gdCameraInst* GetCurrentNode() const;

    gdCameraDef*    m_pDef;                               // +0x04
    int32_t         m_currentNode = 0;                    // +0x08
    int32_t         m_pickedNode = -1;                    // +0x0C  in a "PickOneOf" graph, its random choice
    pongRandomizer* m_pRandomizer = nullptr;              // +0x10  null in other graphs
};

/** pongCamGovernor — vtable @ 0x82036064, the states of all graphs and the time they are at. */
class pongCamGovernor {
public:
    virtual ~pongCamGovernor();                           // [0]  @ 0x82168890, body 0x821688E0

    void CreateStates();                                  // @ 0x821689F0

    /** Whether the entry condition of the root graph is met. @ 0x82168B78 */
    bool CanStart() const;
    void Restart();                                       // @ 0x82168C10
    void StartCurrentShot();                              // @ 0x82168CB0

    /** Steps the time on. Expanded inline in the original. */
    void SetTime(float time);

    /** The state of the graph that a node shows. */
    pongCameraState* GetLinkedState(const gdCameraInst* pNode) const;

    pongCameraState*  m_pRootState = nullptr;             // +0x04
    EventQuery        m_query = {0.0f, 0.0f};             // +0x08  the time and the step to it
    // About the camera of the shot, kept only if m_keepsShotInfo is set; -1: not set yet
    int32_t           m_isTracking = -1;                  // +0x10
    int32_t           m_isAnimated = -1;                  // +0x14  false for ANIM_STRAIGHT
    int32_t           m_side = -1;                        // +0x18  1: the side of negative z
    bool              m_keepsShotInfo = false;            // +0x1C  set for replays
    pongCameraState** m_ppStates = nullptr;               // +0x20
    uint16_t          m_stateCount = 0;                   // +0x24
    uint16_t          m_stateCapacity = 0;                // +0x26
};

/** pongCineCamMgr — vtable @ 0x82036070, runs the cameras of replays and of cinematics during play. */
class pongCineCamMgr {
public:
    // The names of requests and states are not in the image.
    enum Request : int32_t {
        kNoRequest = 0,
        kPlayReplay = 1,
        kRestartReplay = 2,
        kPlayInline = 3,
        kStop = 4,
    };
    enum State : int32_t {
        kIdle = 0,
        kReplay = 1,
        kInlineWaiting = 2,     // for the entry condition
        kInline = 3,
    };
    enum Governor {
        kReplayGovernor = 0,
        kInlineGovernor = 1,
        kGovernorCount = 2,
    };

    pongCineCamMgr();                                     //      @ 0x82166EA0
    virtual ~pongCineCamMgr();                            // [0]  @ 0x82166FD8, body 0x82167028

    void SetRequest(Request request);                     // @ 0x821670B0
    void StartReplay();                                   // @ 0x82167110
    void UpdateState();                                   // @ 0x82167180
    void UpdateShot();                                    // @ 0x82167558

    /** Moves the time to where the replay's entry condition is met, and selects its graph. @ 0x821676A8 */
    void FindReplayStart(float* pTime);

    Request          m_request = kNoRequest;              // +0x04
    State            m_state = kIdle;                     // +0x08
    bool             m_isInlineMissing = false;           // +0x0C  the data has no graph for it
    pongCamGovernor* m_pGovernors[kGovernorCount];        // +0x10

private:
    void StartInline();
};

/** The camera of a node in the set of shots "Replay", or null. @ 0x82167950 */
const gdCamData* GetReplayCamera(const gdCameraInst* pNode);

extern uint8_t g_isFinishedShotLeft;  // @ 0x82606419  set when a transition follows a finished shot
extern const char* g_lastCameraCondition;  // @ 0x82606420  the condition that was just used, see pong_camera_graph.cpp
