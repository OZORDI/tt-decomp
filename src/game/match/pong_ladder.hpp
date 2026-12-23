/**
 * pong_ladder.hpp — the offline tournament that is being played
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The matches of a ladder form three tournaments: regional, national, world.
 */
#pragma once

#include "game/data/gd_ladder.hpp"

/** Object at *0x8271A334, 0x88 bytes. */
class pongLadder {
public:
    enum { MAX_MATCHES = 10 };

    /** What ComputeLadder has chosen for a match. */
    struct Match {
        int32_t m_opponent = -1;            // position in gdCharDataMgr
        int32_t m_level = -1;               // position in gdLevelDataManager
    };

    ~pongLadder();                                  // @ 0x82114108

    void Load();                                    // @ 0x82114510
    void Unload();                                  // @ 0x82114368
    void Reset();                                   // @ 0x82115178
    /** Starts a tournament: chooses the opponents and the arenas for a character. @ 0x821152E8 */
    void ComputeLadder(int32_t character);

    /** The matches for the character and the chosen difficulty. @ 0x82115280 */
    const gdDifficultyLadder* GetLadder() const;
    /** Whether a tournament ends with the current match. @ 0x821157A0 */
    bool IsTourneyFinal() const;
    /** Number of tournaments in the ladder. @ 0x82115848 */
    int32_t GetTourneyCount() const;
    /** Level and type of a tournament, by its first match; of the current match for a negative number. @ 0x821158B0 */
    bool GetTourney(int32_t& level, int32_t& type, int32_t tourney) const;
    /** About the current tournament: its matches, those before the current one, and its number. @ 0x82115988 */
    bool GetProgress(int32_t& matchCount, int32_t& matchesWon, int32_t& tourney) const;

    /** The current match for a negative number. */
    const Match& GetMatch(int32_t match) const { return m_matches[match >= 0 ? match : m_currentMatch]; }

    XmlTree m_commonTree = MakeXmlTree();   // +0x00
    xmlArray<XmlTree*> m_characterTrees;    // +0x10  null for no file of its own; the last is the default ladder
    gdLadderCommonData* m_pCommonData = nullptr;    // +0x18
    xmlArray<xmlArray<int32_t>> m_shuffledTiers;    // +0x1C  characters of each tier in random order
    xmlArray<int32_t> m_nextOfTier;         // +0x24  how many of each tier have been used
    int32_t m_matchCount = 0;               // +0x2C
    Match m_matches[MAX_MATCHES];           // +0x30
    int32_t m_currentMatch = -1;            // +0x80
    int32_t m_character = -1;               // +0x84  the player's

private:
    void ShuffleTier(int tier);                     // @ 0x821155F0
    void DeleteTrees();                             // expanded inline
};

extern pongLadder* g_pTournamentData;       // @ 0x8271A334
