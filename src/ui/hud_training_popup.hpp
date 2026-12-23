/**
 * hud_training_popup.hpp — the menu of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "hud.hpp"

class pongTrainingDrill;

/** The parts of gmLogicSwingPractice that the menu uses. The object is *0x8260639C. */
class TrainingLogic {
public:
    enum { DRILL_COUNT = 11 };
    enum DrillResult { RESULT_NONE = 0, RESULT_PASSED = 1, RESULT_FAILED = 2 };

    virtual ~TrainingLogic() = 0;       // [0]
    virtual void vfn_1() = 0;           // [1]
    virtual void vfn_2() = 0;           // [2]
    virtual void vfn_3() = 0;           // [3]
    virtual void Update() = 0;          // [4]

    /** How the drill has ended. @ 0x82102D58 */
    DrillResult GetDrillResult() const;

    uint8_t m_unk04[0x24];                      // +0x04
    pongTrainingDrill* m_pDrills[DRILL_COUNT];  // +0x28  by pongDrillType
    int32_t m_drill;                            // +0x54  a pongDrillType, -1 = none
};

/** Shows the drills, and the result after each one.  [vtables 0x820619B4 / 0x820619DC] 0x7154 bytes */
class hudTrainingPopUp : public hudFlashBase {
public:
    enum { TEXT_SIZE = 0x20, LONG_TEXT_SIZE = 0x200 };

    hudTrainingPopUp();             //     @ 0x82317EB8
    ~hudTrainingPopUp() override;   // [0] @ 0x82318540
    void Update() override;         // [2] @ 0x82318B80
    void OnEnter() override;        // [5] @ 0x823185B0

    /** Reads the numbers of the states from the movie. @ 0x82319C58 */
    void ReadStates();
    void LoadTexts();               //     @ 0x82319ED0
    /** Shows which drills are locked and how good the gamer was. @ 0x82318E28 */
    void Restart();

    bool m_isFinished;              // +0x0060  the game goes on
    TrainingLogic* m_pLogic;        // +0x0064
    bool m_isListOutdated;          // +0x0068
    bool m_isPictureUnlocked;       // +0x0069  the drill has unlocked a gamer picture

    // Values of the movie's variable "STATE_CURRENT", -1 if the movie does not have the state.
    int32_t m_stateExit;                    // +0x006C  "TM_BEGIN_EXIT"
    int32_t m_statesBegin[TrainingLogic::DRILL_COUNT];  // +0x0070
    int32_t m_stateRetry;                   // +0x009C  "TM_BEGIN_RETRY"
    int32_t m_stateMain;                    // +0x00A0  "TM_MAIN"
    int32_t m_stateComplete;                // +0x00A4  "TM_COMPLETE"
    int32_t m_stateFail;                    // +0x00A8  "TM_FAIL"
    int32_t m_stateTipComplete;             // +0x00AC  "TM_TIP_COMPLETE"
    int32_t m_stateTipFail;                 // +0x00B0  "TM_TIP_FAIL"

    // Texts that the movie uses.
    enum { TEXTS_SIZE = 0x51E0, BRIEF_COUNT = 12 };
    char m_texts[TEXTS_SIZE];               // +0x00B4  see kTexts, one after the other
    char m_completeText[LONG_TEXT_SIZE];    // +0x5294
    char m_helpTipTitle[TEXT_SIZE];         // +0x5494
    char m_helpTip[LONG_TEXT_SIZE];         // +0x54B4
    char m_briefs[BRIEF_COUNT][LONG_TEXT_SIZE];     // +0x56B4  see kBriefs
    char m_nextPage[TEXT_SIZE];             // +0x6EB4
    char m_previousPage[TEXT_SIZE];         // +0x6ED4
    char m_startDrill[TEXT_SIZE];           // +0x6EF4
    char m_defaultControls[TEXT_SIZE];      // +0x6F14
    char m_unlock[TEXT_SIZE];               // +0x6F34
    char m_unlockText[LONG_TEXT_SIZE];      // +0x6F54

private:
    /** Writes the last two elements of a line of the menu. */
    static void SetLine(rage::swfBASE& line, const rage::swfVALUE& length, int status, int rank);
    /** Chooses the text for the drill that has ended. */
    void LoadHelpTip(int drill);
};
