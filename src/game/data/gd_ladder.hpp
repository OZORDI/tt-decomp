/**
 * gd_ladder.hpp — opponents of the offline tournaments
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * ladder_common_data.xml holds the rival of every character and the tiers,
 * lists of characters of about the same strength. A ladder file says for each
 * difficulty which matches are played: "<character>_ladder.xml", or
 * char_default_ladder.xml for characters without one of their own.
 */
#pragma once

#include <cstdint>

#include "xml_node_types.hpp"

/** The rival of one character.  [vtable @ 0x82042DF4], 0x1C bytes */
struct gdRivalryData : public rage::xmlNodeStruct {
    char* m_pCharacterName = nullptr;       // +0x10  "CharacterName"
    char* m_pRivalName = nullptr;           // +0x14  "RivalName"
    int32_t m_rival = -1;                   // +0x18  position in gdCharDataMgr

    ~gdRivalryData() override;                      // [0]  @ 0x821D0168, shared code
    void PostLoadProperties() override;             // [2]  @ 0x821F07A8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F0650
    void AddValues() override;                 // [21] @ 0x821F0738
    const char* GetTypeName() const override;       // [22] @ 0x821F0698
};

/** The rivals of all characters.  [vtable @ 0x820325AC], 0x18 bytes */
struct gdRivalry : public rage::xmlNodeStruct {
    xmlArray<gdRivalryData*> m_rivals;      // +0x10  in the order of gdCharDataMgr; not freed

    ~gdRivalry() override { m_rivals.Clear(); }  // [0]  @ 0x82115088; body @ 0x821F0968
    void PostLoadChildren() override;               // [3]  @ 0x821F09D0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F0888
    void AddValues() override {}               // [21] empty
    const char* GetTypeName() const override;       // [22] @ 0x821F08D0
};

/** [vtable @ 0x82042E5C], 0x18 bytes */
struct gdTierMember : public rage::xmlNodeStruct {
    char* m_pCharacterName = nullptr;       // +0x10  "CharacterName"
    int32_t m_character = -1;               // +0x14  position in gdCharDataMgr

    ~gdTierMember() override;                       // [0]  @ 0x821D05D8, shared code
    void PostLoadProperties() override;             // [2]  @ 0x821F0C88
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F0B88
    void AddValues() override;                 // [21] @ 0x821F0C68
    const char* GetTypeName() const override;       // [22] @ 0x821F0BD0
};

/** Characters of about the same strength.  [vtable @ 0x82032614], 0x1C bytes */
struct gdTier : public rage::xmlNodeStruct {
    char* m_pTierName = nullptr;                // +0x10  "TierName"
    xmlArray<gdTierMember*> m_members;      // +0x14  not freed

    ~gdTier() override;                             // [0]  @ 0x821150D8, body 0x821F0E10
    void PostLoadProperties() override;             // [2]  @ 0x821F0EA0
    void PostLoadChildren() override;               // [3]  @ 0x821F0F10
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F0D28
    void AddValues() override;                 // [21] @ 0x821F0E80
    const char* GetTypeName() const override;       // [22] @ 0x821F0D70
};

/** What all ladders share.  [vtable @ 0x82042EC4], 0x1C bytes */
struct gdLadderCommonData : public rage::xmlNodeStruct {
    gdRivalry* m_pRivalry = nullptr;        // +0x10
    xmlArray<gdTier*> m_tiers;              // +0x14  not freed

    ~gdLadderCommonData() override { m_tiers.Clear(); }  // [0]  @ 0x821F1118; body @ 0x821F1168
    void PostLoadChildren() override;               // [3]  @ 0x821F11D0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F1030
    void AddValues() override {}               // [21] empty
    const char* GetTypeName() const override;       // [22] @ 0x821F1078
};

/** One match of a tournament.  [vtable @ 0x82042F2C], 0x4C bytes */
struct gdLadderMatch : public rage::xmlNodeStruct {
    enum OpponentType { OPPONENT_RIVAL, OPPONENT_TIER, OPPONENT_CHARACTER };
    enum ArenaType {
        ARENA_HOME,         // where the character of the player plays tournaments
        ARENA_RIVAL,        // the same of the rival
        ARENA_LEVEL,
        ARENA_OPPONENT,     // the same of the opponent in one of the matches
    };
    enum TourneyLevel { TOURNEY_REGIONAL, TOURNEY_NATIONAL, TOURNEY_WORLD };
    enum TourneyType { TOURNEY_PLAYOFFS, TOURNEY_QUARTERFINALS, TOURNEY_SEMIFINALS, TOURNEY_CHAMPIONSHIPS };

    char* m_pOpponentName = nullptr;        // +0x10  "Opponent": "Rival", a tier or a character
    char* m_pArenaName = nullptr;           // +0x14  "Arena": "Home", "Rival", a level or the number of a match
    char* m_pTourneyLevelName = nullptr;    // +0x18  "TourneyLevel"
    char* m_pTourneyTypeName = nullptr;     // +0x1C  "TourneyType"
    char* m_pCrowdSizeName = nullptr;       // +0x20  "CrowdSize": "Small" or "Large"
    char* m_pCrowdRowdinessName = nullptr;  // +0x24  "CrowdRowdiness": "Normal" or "Rowdy"
    int32_t m_opponentType = -1;            // +0x28
    int32_t m_opponent = -1;                // +0x2C  position of the tier or the character
    int32_t m_arenaType = -1;               // +0x30
    int32_t m_arena = -1;                   // +0x34  position of the level or the match
    int32_t m_tourneyLevel = -1;            // +0x38
    int32_t m_tourneyType = -1;             // +0x3C
    int32_t m_crowdSize = -1;               // +0x40  1 = large
    int32_t m_crowdRowdiness = -1;          // +0x44  1 = rowdy
    int32_t m_difficulty;                   // +0x48  "Difficulty", which every match in the files has: no value before

    gdLadderMatch() {}                              // leaves m_difficulty unset, as the original does
    ~gdLadderMatch() override;                      // [0]  @ 0x821F14A0 (body 0x82115028)
    void PostLoadProperties() override;             // [2]  @ 0x821F15F0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F1390
    void AddValues() override;                 // [21] @ 0x821F14F0
    const char* GetTypeName() const override;       // [22] @ 0x821F13D8

private:
    void FindOpponent();                            // expanded inline
    void FindArena();                               // expanded inline
};

/** The matches at one difficulty.  [vtable @ 0x82042F94], 0x1C bytes */
struct gdDifficultyLadder : public rage::xmlNodeStruct {
    int32_t m_level = 0;                    // +0x10  "Level", see gdOptionsValues
    xmlArray<gdLadderMatch*> m_matches;     // +0x14  not freed

    ~gdDifficultyLadder() override { m_matches.Clear(); }  // [0]  @ 0x821F1C58; body @ 0x821F1CA8
    void PostLoadProperties() override;             // [2]  @ 0x821F1D30
    void PostLoadChildren() override;               // [3]  @ 0x821F1D80
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F1B70
    void AddValues() override;                 // [21] @ 0x821F1D10
    const char* GetTypeName() const override;       // [22] @ 0x821F1BB8
};

/** [vtable @ 0x8203267C], 0x18 bytes */
struct gdLadder : public rage::xmlNodeStruct {
    enum { DIFFICULTY_COUNT = 4 };

    xmlArray<gdDifficultyLadder*> m_ladders;    // +0x10  not freed

    ~gdLadder() override { m_ladders.Clear(); }  // [0]  @ 0x82115128; body @ 0x821F1F80
    void PostLoadChildren() override;               // [3]  @ 0x821F1FE8
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x821F1EA0
    void AddValues() override {}               // [21] empty
    const char* GetTypeName() const override;       // [22] @ 0x821F1EE8
};
