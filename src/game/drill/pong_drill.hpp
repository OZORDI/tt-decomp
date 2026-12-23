/**
 * pong_drill.hpp — training drills
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A drill gives the player a number of tries, decides which of them succeed
 * and rates the result from 1 to 5. A ball robot plays the other side; before
 * each of its shots it asks the drill for speed, spin and target.
 *
 * Names taken from debug strings of the original: IncreaseNumTries,
 * IncreaseNumSuccesses, SetUpBallSpin, ChooseRobotTarget and Process. The other
 * method names describe what the functions do. Slot numbers are those of the
 * original vtable, which has 33 slots in every drill.
 */
#pragma once

#include <cstdint>

#include "game/drill/drill_config.hpp"

/** What the drill decides about the robot's next shot. Partial layout. */
struct pongDrillShot {
    uint8_t     m_pad000[0x30];     // +0x000
    int32_t     m_kickPitchOffset;  // +0x030
    uint8_t     m_pad034[0x0C];     // +0x034
    float       m_spin[4];          // +0x040  x top/back spin, y left/right spin
    uint8_t     m_pad050[0x30];     // +0x050
    float       m_speed;            // +0x080
    uint8_t     m_pad084[0x7C];     // +0x084
    drillTarget m_target;           // +0x100
};

/** Values of pongTrainingDrill::GetType. Also the index of the saved ratings. */
enum pongDrillType : int32_t {
    DRILL_MOVEMENT     = 0,
    DRILL_SERVE_METER  = 1,
    DRILL_SERVE_AIM    = 2,
    DRILL_RETURN       = 3,
    DRILL_PLACEMENT    = 4,
    DRILL_SOFT_SHOT    = 5,
    DRILL_CHARGING     = 6,
    DRILL_SPIN         = 7,
    DRILL_FOCUS_SHOT   = 8,
    DRILL_COUNTER_SPIN = 9,
    DRILL_SMASH        = 10,
};

/** Progress of the current try. */
enum pongDrillTryState : int32_t {
    TRY_WAITING   = -1,     // the player has not hit a ball that counts
    TRY_HIT       = 0,      // such a ball is in the air
    TRY_SUCCEEDED = 1,
};

/** Direction of a spin, as the drills number them. */
enum pongDrillSpinGoal : int32_t {
    SPIN_NONE       = -1,
    SPIN_X_NEGATIVE = 0,    // x is top/back spin; which sign is which is not known
    SPIN_X_POSITIVE = 1,
    SPIN_Y_POSITIVE = 2,    // y is left/right spin
    SPIN_Y_NEGATIVE = 3,
    SPIN_GOAL_COUNT = 4,
};

/** Base class. [vtable 0x82031C3C], 0x24 bytes */
class pongTrainingDrill {
public:
    virtual ~pongTrainingDrill() {}                         // [0]  @ 0x82111750
    virtual void SetConfig(gdTrainingDrillData* pConfig);   // [1]  @ 0x8210CDA0
    virtual void CallInit();                                // [2]  @ 0x8210CDA8
    virtual void Reset();                                   // [3]  @ 0x8210CDB8  clears the counters (was Init)
    virtual void Begin();                                   // [4]  @ 0x8210CDE8
    virtual void End(pongDrillShot* pShot);                 // [5]  @ 0x8210CFF0
    virtual void Update(float seconds);                     // [6]  @ 0x8210D098
    virtual bool IsFinished(uint8_t* pPassed);              // [7]  @ 0x8210D0E8  sets *pPassed when true
    virtual void Process(const uint16_t* pEvent) = 0;       // [8]  events of the game, see pongDrillEvent
    virtual void IncreaseNumTries(int count);               // [9]  @ 0x8210D128  starts the next try
    virtual void SetUpBallHitData(pongDrillShot* pShot);    // [10] @ 0x8210D290 (was SetUpShot)
    virtual void StartShortTimer();                         // [11] @ 0x8210D310
    virtual bool HasTableTargets();                         // [12] @ 0x8210D320
    virtual float GetAimDelay();                            // [13] @ 0x8210D340
    virtual float GetPostPointDelay();                      // [14] @ 0x8210D350
    virtual int GetUnk15();                                 // [15] @ 0x8210CC70  returns 5 in every drill
    virtual const char* GetUnlockDrillName();               // [16] @ 0x8210D360
    virtual int GetType() = 0;                              // [17] a pongDrillType
    virtual const char* GetName() = 0;                      // [18]
    virtual bool UsesRobot();                               // [19] @ 0x8210CBD0  whether the robot holds the ball
    virtual bool GetUnk20();                                // [20] @ 0x8210CBD0
    virtual bool IsTryCounting();                           // [21] @ 0x8210CBD0  true from TRY_HIT on
    virtual bool IsTryOver();                               // [22] @ 0x8210CAF8
    virtual int GetRating();                                // [23] @ 0x8210CBD8
    virtual bool IsReticleEnabled();                        // [24] @ 0x8210D370
    virtual void SetUpTableTargets();                       // [25] @ 0x8210D380
    virtual void IncreaseNumSuccesses(int count);           // [26] @ 0x8210D400
    virtual void UpdateRating(bool save);                   // [27] @ 0x8210D488
    virtual void UnlockReward();                            // [28] @ 0x8210D5D0
    virtual void SetUpBallSpeed(pongDrillShot* pShot);      // [29] @ 0x8210D660
    virtual void SetUpBallSpin(pongDrillShot* pShot);       // [30] @ 0x8210D738
    virtual void ChooseRobotTarget(pongDrillShot* pShot);   // [31] @ 0x8210D8B0
    virtual bool GetUnk32();                                // [32] @ 0x8210CBD0  picks the events of a new try

protected:
    // The bodies of these are repeated in the original's functions.
    void ReportMiss();
    void SendTimerEventWhenDue(float seconds);
    void ShowTriesLeft();
    void SaveRatingIfBetter();
    void UseRobotTarget(pongDrillShot* pShot, int index);
    void ProcessShotEvent(const uint16_t* pEvent, int32_t& tryState, bool hitCounts, bool reportOtherShots);
    void HideReticle();

    int32_t m_numTries = 0;                     // +0x04
    int32_t m_numSuccesses = 0;                 // +0x08
    int32_t m_successesAtTryStart = 0;          // +0x0C
    int32_t m_rating = 0;                       // +0x10  0, or 1 to 5
    float   m_timer = -1.0f;                    // +0x14  seconds, -1 when not running
    bool    m_isMissReported = false;           // +0x18
    int32_t m_targetIndex = -1;                 // +0x1C  robot target used last
    gdTrainingDrillData* m_pConfig = nullptr;   // +0x20
};

/** Moving to targets on the floor before the time is up. [vtable 0x82031CCC], 0x3C bytes */
class pongDrillMovement : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210DAE0
    void Reset() override;                                  // [3]  @ 0x8210DB48 (was Init)
    void Begin() override;                                  // [4]  @ 0x8210DBA0
    void End(pongDrillShot* pShot) override;                // [5]  @ 0x8210DC48
    void Update(float seconds) override;                    // [6]  @ 0x8210DC78
    bool IsFinished(uint8_t* pPassed) override;             // [7]  @ 0x8210DE88
    void Process(const uint16_t* pEvent) override;          // [8]  empty in the original
    void IncreaseNumTries(int count) override;              // [9]  @ 0x8210DEC0
    bool HasTableTargets() override;                        // [12] always true
    int GetType() override;                                 // [17] @ 0x8210CAF8
    const char* GetName() override;                         // [18] @ 0x8210CBE0
    bool GetUnk20() override;                               // [20] @ 0x8210CAF8
    bool IsTryOver() override;                              // [22] @ 0x8210CBF0
    bool IsReticleEnabled() override;                       // [24] always false
    void UpdateRating(bool save) override;                  // [27] @ 0x8210E208
    bool GetUnk32() override;                               // [32] @ 0x8210CAF8

private:
    // Side of the player on which the last target was put.
    enum TargetSide : int32_t {
        SIDE_NONE  = 0,
        SIDE_MIN_Z = 1,
        SIDE_MAX_Z = 2,
        SIDE_MIN_X = 3,
        SIDE_MAX_X = 4,
    };

    void UpdateClock();                                     // @ 0x8210E378

    bool       m_isTimeUp = false;                  // +0x24
    float      m_timeLeft = 0.0f;                   // +0x28
    float      m_targetHitTimer = 0.0f;             // +0x2C  until the next target appears
    TargetSide m_targetSide = SIDE_NONE;            // +0x30
    bool       m_isTimeLowShown = false;            // +0x34
    gdDrillMovementData* m_pMovementConfig = nullptr;   // +0x38
};

/** What the two serve drills share. The original repeats the functions in both vtables. */
class pongDrillServeBase : public pongTrainingDrill {
public:
    void Reset() override;                                  // [3]  @ 0x8210E4F8 (was Init)
    void Update(float seconds) override;                    // [6]  @ 0x8210E538
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x8210E658
    void IncreaseNumTries(int count) override;              // [9]  @ 0x8210E918
    bool UsesRobot() override;                              // [19] @ 0x8210CAF8
    bool GetUnk20() override;                               // [20] @ 0x8210CAF8
    bool IsTryCounting() override;                          // [21] @ 0x8210CC20
    bool IsTryOver() override;                              // [22] @ 0x8210CBF0
    void SetUpTableTargets() override;                      // [25] @ 0x8210E9C8

protected:
    enum ServeState : int32_t {
        SERVE_WAITING   = -1,
        SERVE_HIT       = 0,
        SERVE_BOUNCED   = 1,    // on the own side
        SERVE_SUCCEEDED = 2,
    };

    bool       m_isTryOver = false;                 // +0x24
    float      m_tryTimer = -1.0f;                  // +0x28  -1 when not running
    bool       m_areTargetsPending = false;         // +0x2C  shown once the screen fade is over
    ServeState m_serveState = SERVE_WAITING;        // +0x30
    gdDrillServeDataBase* m_pServeConfig = nullptr; // +0x34
};

/** [vtable 0x82031D5C], 0x38 bytes */
class pongDrillServeMeter : public pongDrillServeBase {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210E490
    int GetType() override;                                 // [17] @ 0x8210CBD0
    const char* GetName() override;                         // [18] @ 0x8210CBF8
    void UpdateRating(bool save) override;                  // [27] @ 0x8210F148
};

/** [vtable 0x82031DEC], 0x38 bytes */
class pongDrillServing : public pongDrillServeBase {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210EA00
    int GetType() override;                                 // [17] @ 0x8210CC08
    const char* GetName() override;                         // [18] @ 0x8210CC10
};

/** [vtable 0x82031E7C], 0x2C bytes */
class pongDrillReturn : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210EA68
    void Reset() override;                                  // [3]  @ 0x8210EAD0 (was Init)
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x8210EB08
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82111A60
    int GetType() override;                                 // [17] @ 0x8210CC40
    const char* GetName() override;                         // [18] @ 0x8210CC48
    bool IsTryCounting() override;                          // [21] @ 0x8210CD80

private:
    int32_t m_tryState = TRY_WAITING;               // +0x24
    gdDrillReturnData* m_pReturnConfig = nullptr;   // +0x28
};

/** [vtable 0x82031F0C], 0x2C bytes. Shares most functions with pongDrillReturn in the original. */
class pongDrillPlacement : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210ED38
    void Reset() override;                                  // [3]  @ 0x8210EAD0 (was Init)
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x8210EB08
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82111A60
    int GetType() override;                                 // [17] @ 0x8210CC58
    const char* GetName() override;                         // [18] @ 0x8210CC60
    bool IsTryCounting() override;                          // [21] @ 0x8210CD80

private:
    int32_t m_tryState = TRY_WAITING;                   // +0x24
    gdDrillPlacementData* m_pPlacementConfig = nullptr; // +0x28
};

/** Soft shots at balls without spin. [vtable 0x82031F9C], 0x3C bytes */
class pongDrillSoftShot : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210EDA0
    void Reset() override;                                  // [3]  @ 0x8210EE08 (was Init)
    void Begin() override;                                  // [4]  @ 0x8210EE50
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x8210EE88
    void IncreaseNumTries(int count) override;              // [9]  @ 0x8210F110
    int GetType() override;                                 // [17] @ 0x8210CC70
    const char* GetName() override;                         // [18] @ 0x8210CC78
    bool IsTryCounting() override;                          // [21] @ 0x8210CC88
    void UpdateRating(bool save) override;                  // [27] @ 0x8210F148
    void SetUpBallSpin(pongDrillShot* pShot) override;      // [30] @ 0x8210F240

private:
    int32_t m_spinGoal = SPIN_NONE;                 // +0x24  spin of the robot's shot
    int32_t m_previousSpinGoal = SPIN_NONE;         // +0x28
    int32_t m_spinShotsLeft = 0;                    // +0x2C
    int32_t m_sameShotCount = 0;                    // +0x30  shots in a row with, or without, spin
    int32_t m_tryState = TRY_WAITING;               // +0x34
    gdDrillSoftShotData* m_pSoftShotConfig = nullptr;   // +0x38
};

/** As many full charges as possible before the time is up. [vtable 0x8203202C], 0x40 bytes */
class pongDrillCharging : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x8210F600
    void Reset() override;                                  // [3]  @ 0x8210F668 (was Init)
    void Begin() override;                                  // [4]  @ 0x8210F6C0
    void Update(float seconds) override;                    // [6]  @ 0x8210F718
    bool IsFinished(uint8_t* pPassed) override;             // [7]  @ 0x8210FA20
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x8210FA68
    void IncreaseNumTries(int count) override;              // [9]  @ 0x8210FC70
    float GetPostPointDelay() override;                     // [14] @ 0x8210FCB0
    int GetType() override;                                 // [17] @ 0x8210CCA8
    const char* GetName() override;                         // [18] @ 0x8210CCB0
    bool IsTryCounting() override;                          // [21] @ 0x8210CCC0
    void IncreaseNumSuccesses(int count) override;          // [26] @ 0x8210FCD8
    void UpdateRating(bool save) override;                  // [27] @ 0x8210FED8

private:
    void UpdateClock();                                     // @ 0x82110060

    float   m_timeLeft = 0.0f;                      // +0x24
    float   m_charge = 0.0f;                        // +0x28  percent, what the last good shot reached
    float   m_pendingCharge = 0.0f;                 // +0x2C  the same with the shot being charged
    int32_t m_fullCharges = 0;                      // +0x30
    bool    m_isTimeLowShown = false;               // +0x34
    int32_t m_tryState = TRY_WAITING;               // +0x38
    gdDrillChargingData* m_pChargingConfig = nullptr;   // +0x3C
};

/** Shots with a given spin. [vtable 0x820320BC], 0x30 bytes */
class pongDrillSpin : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x82110178
    void Reset() override;                                  // [3]  @ 0x821101E0 (was Init)
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x82110218
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82110530
    int GetType() override;                                 // [17] @ 0x8210CCE0
    const char* GetName() override;                         // [18] @ 0x8210CCE8
    bool IsTryCounting() override;                          // [21] @ 0x8210CD10

private:
    int32_t m_spinGoal = SPIN_NONE;                 // +0x24  spin the player has to use
    int32_t m_tryState = TRY_WAITING;               // +0x28
    gdDrillSpinData* m_pSpinConfig = nullptr;       // +0x2C
};

/** [vtable 0x8203214C], 0x30 bytes */
class pongDrillFocusShot : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x82110720
    void Reset() override;                                  // [3]  @ 0x821101E0 (was Init)
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x82110788
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82110A08
    int GetType() override;                                 // [17] @ 0x8210CCF8
    const char* GetName() override;                         // [18] @ 0x8210CD00
    bool IsTryCounting() override;                          // [21] @ 0x8210CD10

private:
    int32_t m_spinGoal = SPIN_NONE;                 // +0x24  only shown; any focus shot counts
    int32_t m_tryState = TRY_WAITING;               // +0x28
    gdDrillFocusShotData* m_pFocusShotConfig = nullptr; // +0x2C
};

/** Returning spin with a given spin. [vtable 0x820321DC], 0x50 bytes */
class pongDrillCounterSpin : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x82110C60
    void Reset() override;                                  // [3]  @ 0x82110CC8 (was Init)
    void End(pongDrillShot* pShot) override;                // [5]  @ 0x82110D18
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x82110D68
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82111080
    int GetType() override;                                 // [17] @ 0x8210CD30
    const char* GetName() override;                         // [18] @ 0x8210CD38
    bool IsTryCounting() override;                          // [21] @ 0x8210CD48
    void SetUpBallSpin(pongDrillShot* pShot) override;      // [30] @ 0x82111738

private:
    alignas(16) float m_robotSpin[4] = {};        // +0x30
    int32_t m_spinGoal = SPIN_NONE;                 // +0x40  main spin, robot's and player's
    int32_t m_secondarySpin = SPIN_Y_POSITIVE;      // +0x44  second part of the robot's spin
    int32_t m_tryState = TRY_WAITING;               // +0x48
    gdDrillCounterSpinData* m_pCounterSpinConfig = nullptr; // +0x4C
};

/** [vtable 0x8203226C], 0x2C bytes */
class pongDrillSmash : public pongTrainingDrill {
public:
    void SetConfig(gdTrainingDrillData* pConfig) override;  // [1]  @ 0x82111798
    void Reset() override;                                  // [3]  @ 0x8210EAD0 (was Init)
    void Process(const uint16_t* pEvent) override;          // [8]  @ 0x82111800
    void IncreaseNumTries(int count) override;              // [9]  @ 0x82111A60
    int GetType() override;                                 // [17] @ 0x8210CD68
    const char* GetName() override;                         // [18] @ 0x8210CD70
    bool IsTryCounting() override;                          // [21] @ 0x8210CD80
    void ChooseRobotTarget(pongDrillShot* pShot) override;  // [31] @ 0x82111A98

private:
    int32_t m_tryState = TRY_WAITING;               // +0x24
    gdDrillSmashData* m_pSmashConfig = nullptr;     // +0x28
};
