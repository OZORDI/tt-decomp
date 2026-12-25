/**
 * gd_unlock_conditions.hpp — the conditions a rule of tune/unlockables/rules.xml
 * can have
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each class is one XML element and its attributes are the fields. Slot 23 is
 * the test: `event` tells which statistics have just changed, `player` is the
 * player of the match. Conditions about saved statistics look at the profile of
 * the controller that player uses.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_enum_types.hpp"
#include "xml_data_node.hpp"

/** What has just ended when the rules are looked at. */
enum gdUnlockEvent : int32_t {
    UNLOCK_EVENT_NONE = 0,
    UNLOCK_EVENT_POINT = 1,
    UNLOCK_EVENT_GAME = 2,
    UNLOCK_EVENT_MATCH = 3,
    UNLOCK_EVENT_TOURNAMENT = 4,
    UNLOCK_EVENT_TRAINING = 5,
};

// Type ids, see xml_data_node.hpp.
enum : uint32_t {
    TYPE_CONDITION_WIN_TOURNAMENT = 0x825C5A64,
    TYPE_CONDITION_WIN_MATCH = 0x825C5A68,
    TYPE_CONDITION_SETTINGS = 0x825C5AB0,
    TYPE_CONDITION_CPU_MATCH_WINS = 0x825C5AB4,
    TYPE_CONDITION_CHAR_MATCH_COUNT = 0x825C5AB8,
    TYPE_CONDITION_MATCH_TIME = 0x825C5ABC,
    TYPE_CONDITION_TOURNAMENT_TIME = 0x825C5AC0,
    TYPE_CONDITION_FINAL_HIT = 0x825C5AF0,
    TYPE_CONDITION_MULTI_BOUNCE = 0x825C5AF4,
    TYPE_CONDITION_NET_HIT = 0x825C5AF8,
    TYPE_CONDITION_SKUNK = 0x825C5AFC,
    TYPE_CONDITION_GAME_DEFICIT = 0x825C5B00,
    TYPE_CONDITION_POINT_DEFICIT = 0x825C5B04,
    TYPE_CONDITION_LEVEL = 0x825C5B08,
    TYPE_CONDITION_CHAR = 0x825C5B0C,
    TYPE_CONDITION_VERSUS = 0x825C5B10,
    TYPE_CONDITION_ACE = 0x825C5B14,
    TYPE_CONDITION_RALLY_COUNT = 0x825C5B18,
    TYPE_CONDITION_BEAT_TRAINING = 0x825C5B1C,
    TYPE_CONDITION_BEAT_ALL_TOURNEYS = 0x825C5B20,
    TYPE_CONDITION_PLAY_TIME = 0x825C5B24,
    TYPE_CONDITION_UNLOCKED_GROUP = 0x825C5B28,
    TYPE_CONDITION_RANKED_SKUNKS = 0x825C5B2C,
    TYPE_CONDITION_RANKED_TOURNEY_WINS = 0x825C5B30,
    TYPE_CONDITION_RANKED_WIN_STREAK = 0x825C5B34,
    TYPE_CONDITION_SPECTATED_MATCH = 0x825C5B38,
    TYPE_CONDITION_HIGHEST_SKILL = 0x825C5B3C,
    TYPE_CONDITION_ONLINE_MATCHES = 0x825C5B40,
};

/**
 * What the conditions have in common. The RTTI of the original does not name
 * such a class: every condition derives from rage::xmlNodeStruct directly and
 * the rules call slot 23 without checking the type.
 */
struct gdUnlockCondition : public rage::xmlNodeStruct {
    void AddValues() override {}               // [21] empty when there are no attributes
    virtual bool IsFulfilled(int event, int player) = 0;    // [23]
};

/** The player has won a tournament.  [vtable @ 0x8204AF04] */
struct gdUnlockConditionWinTournamentData : public gdUnlockCondition {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x822194B0
    const char* GetTypeName() const override;       // [22] @ 0x822137C0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x822194F8
};

/** The player has won a match.  [vtable @ 0x8204AF6C] */
struct gdUnlockConditionWinMatchData : public gdUnlockCondition {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219580
    const char* GetTypeName() const override;       // [22] @ 0x82213850
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x822195C8
};

/** The match had these settings; -1 allows any.  [vtable @ 0x8204AFD4] */
struct gdUnlockConditionSettingsData : public gdUnlockCondition {
    class xmlNodeStructDifficulty;
    class xmlNodeStructGameType;
    class xmlNodeStructPointsPerGame;
    class xmlNodeStructGamesPerMatch;

    bool m_bAllowHigherDifficulty = false;  // +0x10  "AllowHigherDifficulty"
    int32_t m_difficulty = -1;              // +0x14  "Difficulty"
    int32_t m_gameType = -1;                // +0x18  "Game_Type"
    int32_t m_pointsPerGame = -1;           // +0x1C  "Points_Per_Game"
    int32_t m_gamesPerMatch = -1;           // +0x20  "Games_Per_Match"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219630
    void AddValues() override;                 // [21] @ 0x82219728
    const char* GetTypeName() const override;       // [22] @ 0x822138E0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219678
};
XML_ENUM_FIELD_TYPE(gdUnlockConditionSettingsData::xmlNodeStructDifficulty, g_difficultyFieldType, 4);  // @ 0x825CB66C, vtable @ 0x8204CA44
XML_ENUM_FIELD_TYPE(gdUnlockConditionSettingsData::xmlNodeStructGameType, g_gameTypeFieldType, 6);  // @ 0x825CB670, vtable @ 0x8204CA6C
XML_ENUM_FIELD_TYPE(gdUnlockConditionSettingsData::xmlNodeStructPointsPerGame, g_pointsPerGameFieldType, 4);  // @ 0x825CB674, vtable @ 0x8204CA94
XML_ENUM_FIELD_TYPE(gdUnlockConditionSettingsData::xmlNodeStructGamesPerMatch, g_gamesPerMatchFieldType, 3);  // @ 0x825CB678, vtable @ 0x8204CABC

/** Number of matches won against the CPU.  [vtable @ 0x8204B03C] */
struct gdUnlockConditionCPUMatchWinsData : public gdUnlockCondition {
    int32_t m_count = -1;                   // +0x10  "Count"

    void PostLoadProperties() override;             // [2]  @ 0x822198E0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x822197F0
    void AddValues() override;                 // [21] @ 0x8221ABB8
    const char* GetTypeName() const override;       // [22] @ 0x82213988
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219838
};

/** Number of matches with the present character.  [vtable @ 0x8204B0A4] */
struct gdUnlockConditionCharMatchCountData : public gdUnlockCondition {
    int32_t m_count = -1;                   // +0x10  "Count"

    void PostLoadProperties() override;             // [2]  @ 0x82219A48
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219928
    void AddValues() override;                 // [21] @ 0x8221ABB8, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82213A20
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219970
};

/** The match took more or less than some seconds.  [vtable @ 0x8204B10C] */
struct gdUnlockConditionMatchTimeData : public gdUnlockCondition {
    int32_t m_over = -1;                    // +0x10  "Over"
    int32_t m_under = -1;                   // +0x14  "Under"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219A90
    void AddValues() override;                 // [21] @ 0x82219B70
    const char* GetTypeName() const override;       // [22] @ 0x82213AB8
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219AD8
};

/** The same for a whole tournament.  [vtable @ 0x8204B174] */
struct gdUnlockConditionTourneyTimeData : public gdUnlockCondition {
    int32_t m_over = -1;                    // +0x10  "Over"
    int32_t m_under = -1;                   // +0x14  "Under"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219BE0
    void AddValues() override;                 // [21] @ 0x82219B70, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82213B50
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219C28
};

/** The last hit of the player was of this kind.  [vtable @ 0x8204B1DC] */
struct gdUnlockConditionFinalHitData : public gdUnlockCondition {
    class xmlNodeStructSpinType;
    class xmlNodeStructHitType;
    class xmlNodeStructSwingType;

    /** gdUnlockConditionFinalHitData::xmlNodeStructHitType */
    enum HitType {
        HIT_PUSH = 0,
        HIT_FOREHAND = 1,
        HIT_BACKHAND = 2,
        HIT_LUNGE = 3,
        HIT_SLAM = 4,
        HIT_SCOOP = 5,
        HIT_OTT = 6,
        HIT_SOT = 7,
        HIT_JIT = 8,
    };
    /** gdUnlockConditionFinalHitData::xmlNodeStructSwingType */
    enum UnlockSwingType {
        SWING_SOFT = 0,
        SWING_ITZ = 1,
    };

    int32_t m_spinType = -1;                // +0x10  "Spin_Type"
    int32_t m_hitType = -1;                 // +0x14  "Hit_Type"
    int32_t m_swingType = -1;               // +0x18  "Swing_Type"
    float m_speedOver = -1.0f;              // +0x1C  "SpeedOver"
    float m_speedUnder = -1.0f;             // +0x20  "SpeedUnder"

    void PostLoadProperties() override;             // [2]  @ 0x82219F88
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82219CF0
    void AddValues() override;                 // [21] @ 0x82219EB8
    const char* GetTypeName() const override;       // [22] @ 0x82213BE8
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x82219D38

private:
    bool MatchesHitType(int hit) const;             // @ 0x8221A008
    bool MatchesSwingType(int swing) const;         // expanded inline
};
XML_ENUM_FIELD_TYPE(gdUnlockConditionFinalHitData::xmlNodeStructSpinType, g_spinTypeFieldType, 4);  // @ 0x825CB67C, vtable @ 0x8204CAE4
XML_ENUM_FIELD_TYPE(gdUnlockConditionFinalHitData::xmlNodeStructHitType, g_hitTypeFieldType, 9);  // @ 0x825CB680, vtable @ 0x8204CB0C
XML_ENUM_FIELD_TYPE(gdUnlockConditionFinalHitData::xmlNodeStructSwingType, g_unlockSwingTypeFieldType, 2);  // @ 0x825CB684, vtable @ 0x8204CB34

/** The ball bounced more than once.  [vtable @ 0x8204B244] */
struct gdUnlockConditionMultiBounce : public gdUnlockCondition {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A170
    const char* GetTypeName() const override;       // [22] @ 0x82213C98
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A1B8
};

/** The last hit of the opponent went into the net.  [vtable @ 0x8204B2AC] */
struct gdUnlockConditionNetHit : public gdUnlockCondition {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A1F0
    const char* GetTypeName() const override;       // [22] @ 0x82213D28
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A238
};

/** Games won without a point for the opponent.  [vtable @ 0x8204B314] */
struct gdUnlockConditionSkunk : public gdUnlockCondition {
    int32_t m_times = 0;                    // +0x10  "Times"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A268
    void AddValues() override;                 // [21] @ 0x8221B188
    const char* GetTypeName() const override;       // [22] @ 0x82213DB8
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A2B0
};

/** Has been this many games behind.  [vtable @ 0x8204B37C] */
struct gdUnlockConditionGameDeficit : public gdUnlockCondition {
    int32_t m_games = -1;                   // +0x10  "Games"

    void PostLoadProperties() override;             // [2]  @ 0x8221A3E8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A318
    void AddValues() override;                 // [21] @ 0x8221A3C8
    const char* GetTypeName() const override;       // [22] @ 0x82213E48
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A360
};

/** Has been this many points behind.  [vtable @ 0x8204B3E4] */
struct gdUnlockConditionPointDeficit : public gdUnlockCondition {
    int32_t m_points = -1;                  // +0x10  "Points"

    void PostLoadProperties() override;             // [2]  @ 0x8221A508
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A438
    void AddValues() override;                 // [21] @ 0x8221A4E8
    const char* GetTypeName() const override;       // [22] @ 0x82213EE0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A480
};

/** Played in this arena.  [vtable @ 0x8204B44C] */
struct gdUnlockConditionLevel : public gdUnlockCondition {
    char* m_pName = nullptr;                // +0x10  "Name", owned

    ~gdUnlockConditionLevel() override;             // [0]  @ 0x821D05D8, shared code
    void PostLoadProperties() override;             // [2]  @ 0x8221A650
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A558
    void AddValues() override;                 // [21] @ 0x821DCE60, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82213F78
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A5A0
};

/** Played with this character.  [vtable @ 0x8204B4B4] */
struct gdUnlockConditionChar : public gdUnlockCondition {
    char* m_pName = nullptr;                // +0x10  "Name", owned

    ~gdUnlockConditionChar() override;              // [0]  @ 0x821D05D8, shared code
    void PostLoadProperties() override;             // [2]  @ 0x8221A760
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A698
    void AddValues() override;                 // [21] @ 0x821DCE60, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82214008
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A6E0
};

/** Played against this opponent.  [vtable @ 0x8204B51C] */
struct gdUnlockConditionVersus : public gdUnlockCondition {
    int32_t m_cpu = 0;                      // +0x10  "CPU", not 0: only when the CPU plays
    char* m_pName = nullptr;                // +0x14  "Name", owned; none for any character

    ~gdUnlockConditionVersus() override;            // [0]  @ 0x8240E948, shared code
    void PostLoadProperties() override;             // [2]  @ 0x8221A950
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A7D0
    void AddValues() override;                 // [21] @ 0x8221A8E8
    const char* GetTypeName() const override;       // [22] @ 0x82214098
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A818
};

/** Aces in the match.  [vtable @ 0x8204B584] */
struct gdUnlockConditionAce : public gdUnlockCondition {
    int32_t m_count = 1;                    // +0x10  "Count"
    int32_t m_atLeastDiff;                // +0x14  "AtLeastDiff", not initialised in the original

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221A9B0
    void AddValues() override;                 // [21] @ 0x8221AA78
    const char* GetTypeName() const override;       // [22] @ 0x82214130
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221A9F8
};

/** Longest rally of the match.  [vtable @ 0x8204B5EC] */
struct gdUnlockConditionRallyCount : public gdUnlockCondition {
    int32_t m_count = 1;                    // +0x10  "Count"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221AAE0
    void AddValues() override;                 // [21] @ 0x8221ABB8, shared code
    const char* GetTypeName() const override;       // [22] @ 0x822141C8
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221AB28
};

/** All drills but the first have this many stars.  [vtable @ 0x8204B654] */
struct gdUnlockConditionBeatTraining : public gdUnlockCondition {
    int32_t m_minStars = 0;                 // +0x10  "MinStars"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221ABD8
    void AddValues() override;                 // [21] @ 0x8221ACD0
    const char* GetTypeName() const override;       // [22] @ 0x82214260
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221AC20
};

/** Every character has won a tournament of this difficulty.  [vtable @ 0x8204B6BC] */
struct gdUnlockConditionBeatAllTourneys : public gdUnlockCondition {
    int32_t m_minDifficulty = 0;            // +0x10  "MinDifficulty"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221ACF0
    void AddValues() override;                 // [21] @ 0x8221AE00
    const char* GetTypeName() const override;       // [22] @ 0x822142F0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221AD38
};

/** Time played offline or online.  [vtable @ 0x8204B724] */
struct gdUnlockConditionPlayTime : public gdUnlockCondition {
    int32_t m_offline = 1;                  // +0x10  "Offline"
    float m_atLeast = 0.0f;                 // +0x14  "AtLeast"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221AE20
    void AddValues() override;                 // [21] @ 0x8221AF58
    const char* GetTypeName() const override;       // [22] @ 0x82214380
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221AE68
};

/** Nothing in this group is locked any more.  [vtable @ 0x8204B78C] */
struct gdUnlockConditionUnlockedGroup : public gdUnlockCondition {
    int32_t m_group = 0;                    // +0x10  "Group"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221AFC0
    void AddValues() override;                 // [21] @ 0x8221B080
    const char* GetTypeName() const override;       // [22] @ 0x82214420
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B008
};

/** The conditions below only hold in matches against other consoles. [vtable @ 0x8204B7F4] */
struct gdUnlockConditionRankedSkunks : public gdUnlockCondition {
    int32_t m_times = 0;                    // +0x10  "Times"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B0A0
    void AddValues() override;                 // [21] @ 0x8221B188, shared code
    const char* GetTypeName() const override;       // [22] @ 0x822144B0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B0E8
};

/** [vtable @ 0x8204B85C] */
struct gdUnlockConditionRankedTourneyWins : public gdUnlockCondition {
    int32_t m_atLeast = 0;                  // +0x10  "AtLeast"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B1A8
    void AddValues() override;                 // [21] @ 0x8221B4C0, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82214540
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B1F0
};

/** [vtable @ 0x8204B8C4] */
struct gdUnlockConditionRankedWinStreak : public gdUnlockCondition {
    int32_t m_atLeast = 0;                  // +0x10  "AtLeast"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B290
    void AddValues() override;                 // [21] @ 0x8221B4C0, shared code
    const char* GetTypeName() const override;       // [22] @ 0x82214620
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B2D8
};

/** [vtable @ 0x8204B92C] */
struct gdUnlockConditionOnlineMatches : public gdUnlockCondition {
    uint32_t m_total = 0;                   // +0x10  "Total"
    uint32_t m_wins = 0;                    // +0x14  "Wins"
    uint32_t m_losses = 0;                  // +0x18  "Losses"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B4E0
    void AddValues() override;                 // [21] @ 0x8221B610
    const char* GetTypeName() const override;       // [22] @ 0x822146B0
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B528
};

/** A match of others has been watched to the end.  [vtable @ 0x8204B994] */
struct gdUnlockConditionSpectatedMatch : public gdUnlockCondition {
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B378
    const char* GetTypeName() const override;       // [22] @ 0x82214748
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B3C0
};

/** Skill of the player on Xbox Live.  [vtable @ 0x8204B9FC] */
struct gdUnlockConditionHighestSkill : public gdUnlockCondition {
    int32_t m_atLeast = 0;                  // +0x10  "AtLeast"

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8221B410
    void AddValues() override;                 // [21] @ 0x8221B4C0, shared code
    const char* GetTypeName() const override;       // [22] @ 0x822147D8
    bool IsFulfilled(int event, int player) override;   // [23] @ 0x8221B458
};
