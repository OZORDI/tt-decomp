/**
 * swing_practice.hpp — gmLogicSwingPractice, the rules of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/ball/gm_ball_robot.hpp"
#include "game/data/xml_tree.hpp"
#include "game/drill/practice_target.hpp"
#include "gm_logic.hpp"

class pongTrainingDrill;

/**
 * gmLogicSwingPractice — vtable @ 0x820303F4. The robot serves balls and the
 * player tries to do what one of the drills asks for.
 */
class gmLogicSwingPractice final : public gmLogic {
public:
    enum StateIndex : int {
        kPreInit = 0,
        kInit = 1,
        kMainMenu = 2,
        kAim = 3,
        kShoot = 4,
        kAwaitReturnHit = 5,
        kReturnHit = 6,
        kPostPoint = 7,
        kStateCount = 8,
    };
    enum { kDrillCount = 11 };
    enum DrillResult { RESULT_NONE = 0, RESULT_PASSED = 1, RESULT_FAILED = 2 };

    /** Inlined in gmLogicNode::Initialize. The fourth component of the position is not set. */
    gmLogicSwingPractice() { m_playerPosition[0] = m_playerPosition[1] = m_playerPosition[2] = 0.0f; }
    ~gmLogicSwingPractice() override;                       // [0]  @ 0x82101F80, body 0x82101FD0
    void CreateStates(void* argument) override;                           // [8]  @ 0x821020D8
    void onReset() override;                                // [10] @ 0x82102A58
    void OnBeforeUpdate() override;                         // [11] @ 0x82102A90
    bool onIsStateChangeOK(int state) override;             // [13] @ 0x82102B60
    void Draw() override;                                   // [15] @ 0x82102BC0  shows the target
    void OnMessage(const pongMessage* message) override;    // [18] @ 0x82102BF0
    gameLogicType GetType() const override { return GAME_LOGIC_TRAINING; }  // [19] @ 0x8210CBD0
    virtual void OnDrillChanged() {}                        // [23] empty in the original, no caller known, so the name is a guess

    /** Reads training_drills.xml and gives each drill its settings. */
    void LoadDrills();                                      // @ 0x82102F58
    /** How the drill has ended. RESULT_NONE while it goes on. */
    DrillResult GetDrillResult() const;                     // @ 0x82102D58
    /** Starts the drill that has been chosen in the menu. */
    void BeginDrill();                                      // @ 0x82102DF0

    bool HasDrill() const { return m_drill > -1 && m_drill < kDrillCount; }
    /** Null when none has been chosen. */
    pongTrainingDrill* GetDrill() const { return HasDrill() ? m_pDrills[m_drill] : nullptr; }
    float GetAimDelay() const;
    float GetPostPointDelay() const;
    /** Whether the drill is over. Without a drill it always is, and counts as passed. */
    bool IsDrillFinished(uint8_t* pPassed) const;

    XmlTree m_tuning;                               // +0x18
    pongTrainingDrill* m_pDrills[kDrillCount] = {}; // +0x28  by pongDrillType
    int32_t m_drill = -1;                           // +0x54  a pongDrillType, -1 = none
    bool    m_showsTarget = false;                  // +0x58
    bool    m_isPlayerMoved = false;                // +0x59  to m_playerPosition before each ball
    float   m_aimDelay = 0.0f;                      // +0x5C  seconds; of the current drill
    float   m_postPointDelay = 0.0f;                // +0x60
    alignas(16) float m_playerPosition[4];          // +0x70  the middle of his area
    // The next six are set at the start and never read; their purpose is unknown.
    float   m_reservedAfterPosition = 0.0f;         // +0x80  0.1
    float   m_reservedBeforeFlags = 0.0f;           // +0x84  0.2
    bool    m_reservedFlagSet = false;              // +0x88  true
    bool    m_reservedFlagClear = false;            // +0x89
    float   m_reservedAfterFlags = 0.0f;            // +0x8C
    float   m_reservedBeforeRobot = 0.0f;           // +0x90
    gmBallRobot*      m_pRobot = nullptr;           // +0x94
    gmPracticeTarget* m_pTarget = nullptr;          // +0x98
    bool    m_keepsDrill = false;                   // +0x9C  the drill starts again without the menu

private:
    class stateBase;
    class statePreInit;
    class stateInit;
    class stateMainMenu;
    class stateAim;
    class stateShoot;
    class stateAwaitReturnHit;
    class stateReturnHit;
    class statePostPoint;
};

extern float g_swingPracticeFadeTime;  // @ 0x825C9A28
