/**
 * hud_training.hpp — the screen over the game in the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../game/match/pong_context.hpp"
#include "hud.hpp"

/** [vtables @ 0x8205CB50, 0x8205CB78 (+0x04), 0x8205CB88 (+0x60)], 0x294 bytes. Shows the "TrainingHUD" movie. */
class hudTrainingHUD : public hudFlashBase, public pongMessageSink {
public:
    enum { kDrillCount = 11, kTextCount = 13, kTextSize = 0x20 };

    hudTrainingHUD();                                   //     @ 0x822F9EA8
    ~hudTrainingHUD() override;                         // [0] @ 0x822FA110; second base @ 0x822FB250
    void Update() override;                             // [2] @ 0x822FA340
    void OnEnter() override;                            // [5] @ 0x822FA1B0
    void Process(const pongMessage* message) override;    // sink [1] @ 0x822FA518

    /** Loads the movie and sends it its texts. @ 0x822FA5F8 */
    void LoadMovie();

    /** Shows the serve meter with the spin of the active player, or takes it away
     * after `hideDelay` seconds (at once when that is not positive). @ 0x822FA950 */
    void ShowServeMeter(bool show, float hideDelay);
    /** Selects the texts of one drill, -1 for none. "training_state" @ 0x822FA718 */
    void SetDrill(int drillType);
    /** Tries that are left. "possible" @ 0x822FA7B8 */
    void SetTriesLeft(int tries);
    /** "completed" @ 0x822FA818 */
    void SetSuccesses(int successes);
    /** Marks the clock as urgent. "time_low" @ 0x822FA878 */
    void SetTimeLow(bool isLow);
    /** Shows no arrow whatever the argument is; the callers pass 0. "arrow_direction" @ 0x822FA8F0 */
    void ShowArrow(int unused);
    /** Full charges so far. "charging_score" @ 0x822FAC08 */
    void SetFullCharges(int count);
    /** Number of the spin to play. "currentSpin" @ 0x822FAC68 */
    void SetCurrentSpin(int spin);

    // The two below are expanded inline by the drills in the original.

    /** Sets one int variable of the movie under the movie lock. */
    void SetValue(const char* name, int value);
    /** Text of the clock, minutes and seconds rounded up. */
    void SetClock(float seconds);

private:
    void ReadDrillStates(rage::swfCONTEXT* movie);      // @ 0x822FACC8
    void ReadArrowDirections(rage::swfCONTEXT* movie);  // @ 0x822FAE80
    void LoadTexts(rage::swfCONTEXT* movie);            // @ 0x822FAF58

    // Values that the movie gives its states and directions.
    int32_t m_drillType = -1;                   // +0x64  pongDrillType
    int32_t m_drillStates[kDrillCount];         // +0x68  "training_state" for each drill
    int32_t m_noDrillState = -1;                // +0x94  the same when there is no drill
    char    m_clockText[0x20];                  // +0x98
    int32_t m_noArrow = -1;                     // +0xB8
    int32_t m_upArrow = -1;                     // +0xBC
    int32_t m_downArrow = -1;                   // +0xC0
    int32_t m_leftArrow = -1;                   // +0xC4
    int32_t m_rightArrow = -1;                  // +0xC8
    float   m_serveMeterTimer = 0.0f;           // +0xCC  until the serve meter goes
    char    m_characterName[0x20];              // +0xD0
    float   m_reservedBeforeTexts = 0.0f;       // +0xF0  purpose unknown
    char    m_texts[kTextCount][kTextSize];     // +0xF4  the movie keeps them
};

extern hudTrainingHUD* g_pTrainingHud;          // @ 0x82606614
