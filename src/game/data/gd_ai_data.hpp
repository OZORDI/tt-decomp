/**
 * gd_ai_data.hpp — game data classes: computer player tuning
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Elements of aidata.xml, see gd_ai_data_mgr.hpp. The names of the fields are
 * those of the attributes.
 */
#pragma once

#include <stdint.h>

#include "xml_data_node.hpp"

/** Base of the two entry kinds listed in a gdaiComeBackLogic: gdaiDeficit and gdaiLead. */
struct gdaiScoreGapNode : public rage::xmlNodeStruct {
    int32_t m_currentGap = 4;                   // +0x10  "CurrentDeficit", "CurrentLead"
    int32_t m_previousGap = 3;                  // +0x14  "PreviousDeficit", "PreviousLead"
    float m_difficultyOffset = -1.0f;           // +0x18  "DifficultyOffset"
    int32_t m_listIndex;                        // +0x1C  position in the owner's list
};

/** [vtable @ 0x8204215C] */
struct gdaiComeBackLogic : public rage::xmlNodeStruct {
    struct NodeList {
        gdaiScoreGapNode** m_ppNodes = nullptr;
        uint16_t m_count = 0;
        uint16_t m_capacity = 0;
    };

    NodeList m_leads;                           // +0x10
    NodeList m_deficits;                        // +0x18
    int32_t m_listIndex = 0;                    // +0x20  position in the list of gdaiDataMgr

    static constexpr uint32_t kTypeId = 0x825C60C8;

    ~gdaiComeBackLogic() override;                  // [0]  @ 0x821EA040
    void PostLoadChildren() override;               // [3]  @ 0x821EA1B8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821EA0C8
    void AddValues() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x821EA110

    /** Fills both lists with one default entry. @ 0x821EA368 */
    void CreateDefaults();
    /** Sets the difficulty after a point from the scores (own, other) before and after it. @ 0x821EA4B8 */
    void OnScoreChanged(int previousOwn, int previousOther, int own, int other) const;
};

/** How the computer player uses its focus meter.  [vtable @ 0x82041E84] */
struct gdaiMeterLogic : public rage::xmlNodeStruct {
    float m_awareness = 0.0f;                   // +0x10  "Awareness"
    float m_chargeMeter = 0.0f;                 // +0x14  "ChargeMeter"
    float m_conserveMeter = 0.0f;               // +0x18  "ConserveMeter"
    float m_doFocusShot = 0.0f;                 // +0x1C  "DoFocusShot"
    float m_learningModifier;                   // +0x20  "LearningModifier"

    static constexpr uint32_t kTypeId = 0x825C60B4;

    void PostLoadProperties() override;             // [2]  @ 0x821E9370
    // destructor                                   // [0]  @ 0x821E9160, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E91C0
    void AddValues() override;                 // [21] @ 0x821E92B0
    const char* GetTypeName() const override;       // [22] @ 0x821E9208
};

/** Which entry of the difficulty list belongs to each setting.  [vtable @ 0x82041D4C] */
struct gdaiData : public rage::xmlNodeStruct {
    int32_t m_exhibitionEasy = 0;               // +0x10  "ExhibitionEasy"
    int32_t m_exhibitionMedium = 0;             // +0x14  "ExhibitionMedium"
    int32_t m_exhibitionHard = 0;               // +0x18  "ExhibitionHard"
    int32_t m_exhibitionAllStar = 0;            // +0x1C  "ExhibitionAllStar"
    float m_tournamentEasyMin = 0.0f;           // +0x20  "TournamentEasyMin"
    float m_tournamentEasyMax = 0.0f;           // +0x24  "TournamentEasyMax"
    float m_tournamentMediumMin = 0.0f;         // +0x28  "TournamentMediumMin"
    float m_tournamentMediumMax = 0.0f;         // +0x2C  "TournamentMediumMax"
    float m_tournamentHardMin = 0.0f;           // +0x30  "TournamentHardMin"
    float m_tournamentHardMax = 0.0f;           // +0x34  "TournamentHardMax"
    float m_tournamentAllStarMin = 0.0f;        // +0x38  "TournamentAllStarMin"
    float m_tournamentAllStarMax = 0.0f;        // +0x3C  "TournamentAllStarMax"

    static constexpr uint32_t kTypeId = 0x825C60A8;

    // destructor                                   // [0]  @ 0x821E88F0, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E8950
    void AddValues() override;                 // [21] @ 0x821E8BC0
    const char* GetTypeName() const override;       // [22] @ 0x821E8998

    /** Difficulty for a setting of 0 to 3; in game mode 3 that of the next tournament opponent. @ 0x821E8A60 */
    float GetDifficulty(int setting, int gameMode) const;
};

/** Where the computer player stands while it defends.  [vtable @ 0x82041DB4] */
struct gdaiDefPos : public rage::xmlNodeStruct {
    float m_awareness = 0.0f;                   // +0x10  "Awareness"
    float m_reservedAfterAwareness = 0.0f;      // +0x14  not in the file, purpose unknown
    float m_favorMyStrongHand = 0.0f;           // +0x18  "FavorMyStrongHand"
    float m_reservedAfterStrongHand = 0.0f;     // +0x1C  not in the file, purpose unknown
    float m_spinAdjustment = 0.0f;              // +0x20  "SpinAdjustment"
    float m_learningModifier = 0.0f;            // +0x24  "LearningModifier"
    float m_defendSlam = 0.0f;                  // +0x28  "DefendSlam"

    static constexpr uint32_t kTypeId = 0x825C60AC;

    // destructor                                   // [0]  @ 0x821E8D50, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E8DB0
    void AddValues() override;                 // [21] @ 0x821E8EA8
    const char* GetTypeName() const override;       // [22] @ 0x821E8DF8
};

/** Where the computer player stands while it attacks.  [vtable @ 0x82041E1C] */
struct gdaiOffPos : public rage::xmlNodeStruct {
    float m_awareness = 0.0f;                   // +0x10  "Awareness"
    float m_favorMyStrongHand = 0.0f;           // +0x14  "FavorMyStrongHand"
    float m_spinAdjustment = 0.0f;              // +0x18  "SpinAdjustment"
    float m_chooseBestPosition = 0.0f;          // +0x1C  "ChooseBestPosition"

    static constexpr uint32_t kTypeId = 0x825C60B0;

    // destructor                                   // [0]  @ 0x821E8F68, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E8FC8
    void AddValues() override;                 // [21] @ 0x821E90B8
    const char* GetTypeName() const override;       // [22] @ 0x821E9010
};

/** How the computer player chooses its shots.  [vtable @ 0x82041EEC] */
struct gdaiShotSelection : public rage::xmlNodeStruct {
    float m_awareness = 0.0f;                   // +0x10  "Awareness"
    float m_charging = 0.0f;                    // +0x14  "Charging"
    float m_useTargetCounter = 0.0f;            // +0x18  "UseTargetCounter"
    float m_useSpinCounter = 0.0f;              // +0x1C  "UseSpinCounter"
    float m_attackOpenSide = 0.0f;              // +0x20  "AttackOpenSide"
    float m_combineSpin = 0.0f;                 // +0x24  "CombineSpin"
    float m_attackWeakSide = 0.0f;              // +0x28  "AttackWeakSide"
    float m_attackShort = 0.0f;                 // +0x2C  "AttackShort"
    float m_attackLong = 0.0f;                  // +0x30  "AttackLong"
    float m_defendSoftShot = 0.0f;              // +0x34  "DefendSoftShot"
    float m_attackWide = 0.0f;                  // +0x38  "AttackWide"
    float m_aimForEdge = 0.0f;                  // +0x3C  "AimForEdge"
    float m_useTouch = 0.0f;                    // +0x40  "UseTouch"
    float m_mixUpTargets = 0.0f;                // +0x44  "MixUpTargets"
    float m_useKillShot = 0.0f;                 // +0x48  "UseKillShot"
    float m_learningModifier = 0.0f;            // +0x4C  "LearningModifier"

    static constexpr uint32_t kTypeId = 0x825C60B8;

    // destructor                                   // [0]  @ 0x821E9378, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E93D8
    void AddValues() override;                 // [21] @ 0x821E94F8
    const char* GetTypeName() const override;       // [22] @ 0x821E9420
};

/** What the computer player is able to do, 1 being perfect.  [vtable @ 0x82041F54] */
struct gdaiSkillSet : public rage::xmlNodeStruct {
    float m_shotTiming = 0.0f;                  // +0x10  "ShotTiming"
    float m_positioning = 0.0f;                 // +0x14  "Positioning"
    float m_reactionTime = 0.0f;                // +0x18  "ReactionTime"
    float m_decisiveness = 0.0f;                // +0x1C  "Decisiveness"
    float m_precision = 0.0f;                   // +0x20  "Precision"
    float m_accuracy = 0.0f;                    // +0x24  "Accuracy"
    float m_topSpeed = 0.0f;                    // +0x28  "TopSpeed"
    float m_intelligence = 0.0f;                // +0x2C  "Intelligence"

    static constexpr uint32_t kTypeId = 0x825C60BC;

    // destructor                                   // [0]  @ 0x821E96F0, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E9750
    void AddValues() override;                 // [21] @ 0x821E9850
    const char* GetTypeName() const override;       // [22] @ 0x821E9798
};

/** One level of the computer player.  [vtable @ 0x82041FBC] */
struct gdaiDifficulty : public rage::xmlNodeStruct {
    gdaiDefPos* m_pDefPos = nullptr;            // +0x10
    gdaiOffPos* m_pOffPos = nullptr;            // +0x14
    gdaiMeterLogic* m_pMeterLogic = nullptr;    // +0x18
    gdaiShotSelection* m_pShotSelection = nullptr;// +0x1C
    gdaiSkillSet* m_pSkillSet = nullptr;        // +0x20
    int32_t m_listIndex;                        // +0x24

    static constexpr uint32_t kTypeId = 0x825C60C0;

    void PostLoadChildren() override;               // [3]  @ 0x821E9AB0
    // destructor                                   // [0]  @ 0x821E9968, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E99C8
    void AddValues() override {}               // [21]
    const char* GetTypeName() const override;       // [22] @ 0x821E9A10

    void CreateShotSelection();                     // @ 0x821E9CD0
};

/** How far off the weakest computer player is; a skill of 1 takes the error away.  [vtable @ 0x82042024] */
struct gdaiSkillStats : public rage::xmlNodeStruct {
    float m_worstShotTiming = 0.0f;             // +0x10  "WorstShotTiming"
    float m_worstPositioning = 0.0f;            // +0x14  "WorstPositioning"
    float m_worstReactionTime = 0.0f;           // +0x18  "WorstReactionTime"
    float m_worstPrecision = 0.0f;              // +0x1C  "WorstPrecision"
    float m_worstAccuracy = 0.0f;               // +0x20  "WorstAccuracy"
    float m_safeZoneX = 0.0f;                   // +0x24  "SafeZoneX"
    float m_safeZoneZ = 0.0f;                   // +0x28  "SafeZoneZ"
    float m_minTopSpeed = 0.0f;                 // +0x2C  "MinTopSpeed"
    float m_maxTopSpeed = 0.0f;                 // +0x30  "MaxTopSpeed"
    int32_t m_listIndex;                        // +0x34

    static constexpr uint32_t kTypeId = 0x825C60C4;

    // destructor                                   // [0]  @ 0x821E9DB0, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821E9E10
    void AddValues() override;                 // [21] @ 0x821E9F10
    const char* GetTypeName() const override;       // [22] @ 0x821E9E58
};

/** An entry for a computer player that is behind.  [vtable @ 0x8204208C] */
struct gdaiDeficit : public gdaiScoreGapNode {
    static constexpr uint32_t kTypeId = 0x825C60CC;

    // destructor                                   // [0]  @ 0x821EA670, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821EA6D0
    void AddValues() override;                 // [21] @ 0x821EA7C0
    const char* GetTypeName() const override;       // [22] @ 0x821EA718
};

/** An entry for a computer player that is ahead.  [vtable @ 0x820420F4] */
struct gdaiLead : public gdaiScoreGapNode {
    static constexpr uint32_t kTypeId = 0x825C60D0;

    // destructor                                   // [0]  @ 0x821EA850, made by the compiler
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821EA8B0
    void AddValues() override;                 // [21] @ 0x821EA9A0
    const char* GetTypeName() const override;       // [22] @ 0x821EA8F8
};
