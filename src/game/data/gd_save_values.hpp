/**
 * gd_save_values.hpp — the tournament and the results of the training in the saved game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../match/pong_context.hpp"
#include "../match/pong_ladder.hpp"
#include "../save/mc_file_segment.hpp"

namespace rage {
class parStructure;
}

/** A tournament that can be continued.  [vtable @ 0x82041754], 0x7C bytes */
struct gdTourneySaveValues {
    gdTourneySaveValues() { Clear(); }                  //     @ 0x821E81D0

    virtual rage::parStructure* GetStructure() const;   // [0] @ 0x821E7FF8
    static void RegisterStructure();                    //     @ 0x821E8008

    void Clear();                                       // expanded inline

    int32_t m_difficulty;               // +0x04  "Difficulty", this and the next three as in gdOptionsValues
    int32_t m_pointsPerGame;            // +0x08  "PointsPerGame"
    int32_t m_gamesPerMatch;            // +0x0C  "GamesPerMatch"
    int32_t m_pointsPerServe;           // +0x10  "PointsPerServe"
    int32_t m_character;                // +0x14  "CharacterID", the player's
    int32_t m_variation;                // +0x18  "VariationID", his outfit
    int32_t m_nextMatch;                // +0x1C  "LadderNum"
    int32_t m_opponents[pongLadder::MAX_MATCHES];   // +0x20  "Ladder"
    int32_t m_levels[pongLadder::MAX_MATCHES];      // +0x48  "LevelIDs"
    int32_t m_matchCount;               // +0x70  "NumMatches", 0 if there is no tournament
    float m_elapsedTime;                // +0x74  "ElapsedRallyTime"
    bool m_bCanStore = true;            // +0x78  false if the gamer has changed during a match
};

/** rage::atSingleton<gdTourneySaveData>, object at *0x8271A348  [vtable @ 0x82041760, sink @ 0x82041778], 0x1F8 bytes */
class gdTourneySaveData : public mcFileSegment, public msgMsgSink {
public:
    enum { kProfileCount = 4 };

    gdTourneySaveData();                                //     @ 0x821E8250
    ~gdTourneySaveData() override {}                    // [0] @ 0x821CACD8, of atSingleton @ 0x821CAC78; second base @ 0x821CAD60, shared code; of atSingleton @ 0x821CAC18; second base @ 0x821CAD50

    int AddProfileTo(rage::parRTStructure* list, int controller) override;     // [3] @ 0x821E8430
    void Process(const pongMessage* message) override;    // sink [1] @ 0x821E8358

    /** Forgets the tournament of a controller. @ 0x821E84B0 */
    void Clear(int controller);
    /** Keeps the current tournament, to be continued with the next match. @ 0x821E8540 */
    void Store(int controller);
    /** Whether there is a tournament and all its values are possible. @ 0x821E8790 */
    bool CanContinue(int controller) const;

    gdTourneySaveValues m_values[kProfileCount];        // +0x08
};

/** [vtable @ 0x8204A870], 0x30 bytes */
struct gdTrainingSaveValues {
    enum { kDrillCount = 11 };

    virtual rage::parStructure* GetStructure() const;   // [0] @ 0x82212E78
    static void RegisterStructure();                    //     @ 0x82212E88

    int32_t m_highestRanks[kDrillCount] = {};           // +0x04  "HighestRanks", by pongDrillType
};

/** rage::atSingleton<gdTrainingSaveData>, object at *0x8271A35C  [sink vtable @ 0x8203CFCC], 0xC8 bytes */
class gdTrainingSaveData : public mcFileSegment, public msgMsgSink {
public:
    enum { kProfileCount = 4 };

    ~gdTrainingSaveData() override {}                   // [0] @ 0x821CACD8

    int AddProfileTo(rage::parRTStructure* list, int controller) override;     // [3] @ 0x82212FF0
    void Process(const pongMessage* message) override;    // sink [1] @ 0x82213078

    gdTrainingSaveValues m_values[kProfileCount];       // +0x08
};

extern gdTourneySaveData* g_pTourneySaveData;  // @ 0x8271A348  a gdTourneySaveData
extern gdTrainingSaveData* g_pTrainingSaveData;  // @ 0x8271A35C  a gdTrainingSaveData
