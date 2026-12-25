/**
 * gd_stats.hpp — groups of player statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each group is a list of typed values the statistics screens read by index. The names of the values
 * come from where gdStatsMgr counts them.
 */
#pragma once

#include <cstdint>

/** One statistic. 8 bytes. */
struct gdStatValue {
    enum Type : int32_t {
        TYPE_INT = 1,
        TYPE_FLOAT = 2,
    };
    enum Operation {
        OP_ADD = 1,     // saturates at the limits of the type
        OP_MAX = 2,
        OP_MIN = 3,
        OP_SET = 4,
    };

    union {
        int32_t m_int;
        float m_float;
    };                          // +0x00
    int32_t m_type;             // +0x04

    gdStatValue() : m_type(0) {}        // no value yet
    explicit gdStatValue(int32_t value) : m_int(value), m_type(TYPE_INT) {}
    explicit gdStatValue(float value) : m_float(value), m_type(TYPE_FLOAT) {}

    void Reset() {
        if (m_type == TYPE_INT) {
            m_int = 0;
        } else if (m_type == TYPE_FLOAT) {
            m_float = 0.0f;
        }
    }
    void Increment() { ApplyInt(1, OP_ADD); }
    // Works on the integer whatever the type is.
    void ApplyInt(int operand, int operation);  // @ 0x821F2FC0
    // Works on the float whatever the type is.
    void ApplyFloat(float operand, int operation) {
        if (operation >= OP_ADD && operation <= OP_SET) {
            ApplyFloatCase(operand, operation - OP_ADD);
        }
    }

private:
    void ApplyFloatCase(float operand, int operationIndex);     // @ 0x821F3078
};

/** How GetText shows a value. Anything else prints the number. */
enum gdStatFormat {
    STAT_FORMAT_NUMBER = 0,
    STAT_FORMAT_TIME = 1,       // seconds as days, h:mm:ss
    STAT_FORMAT_SPEED = 2,      // m/s as km/h or mph
    STAT_FORMAT_CHARACTER = 3,  // character index as localized name
    STAT_FORMAT_CIRCUIT = 4,    // circuit index as localized name
};

/** Base class (RTTI name gdStatsGroup). */
class gdStatsGroup {
public:
    virtual void Reset() = 0;                           // [0]
    virtual const char* GetName() const = 0;            // [1]
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual gdStatValue* GetValue(int index) = 0;       // [3]  same code as slot 2
    virtual const gdStatValue* GetValue(int index) const = 0;   // [2]
    virtual int GetValueCount() const = 0;              // [4]
    virtual void GetText(char* text, int textSize, int index);  // [5]  @ 0x822193F0 (plain numbers)

protected:
    ~gdStatsGroup() = default;

    // @ 0x821F3130. Leaves the text alone when the value has no known type.
    void FormatValue(char* text, int textSize, const gdStatValue* value, int format);
};

/** Group whose values follow the vtable directly. Slots 2 and 3 are 0x821F2ED0. */
template <int Count>
class gdStatsArrayGroup : public gdStatsGroup {
public:
    const gdStatValue* GetValue(int index) const override { return &m_values[index]; }
    gdStatValue* GetValue(int index) override { return &m_values[index]; }
    int GetValueCount() const override { return Count; }

    gdStatValue m_values[Count];    // +0x04

protected:
    /** All values are numbers until the class says otherwise. */
    gdStatsArrayGroup() {
        for (gdStatValue& value : m_values) {
            value = gdStatValue(0);
        }
    }
    void ResetValues() {
        for (gdStatValue& value : m_values) {
            value.Reset();
        }
    }
};

/** [vtable @ 0x8204382C] */
class gdStatsGame : public gdStatsArrayGroup<5> {
public:
    gdStatsGame();                                      //      inlined in 0x821F2AC0
    virtual ~gdStatsGame() {}                           // [6]  @ 0x821F2D90
    void Reset() override;                              // [0]  @ 0x821F2DD8
    const char* GetName() const override;               // [1]  @ 0x821F2D80

    /** 0x28 bytes */
    struct Hit {
        float   m_speed;            // +0x00
        int32_t m_spin;             // +0x04   gdUnlockConditionFinalHitData::xmlNodeStructSpinType, -1 = none
        int32_t m_type;             // +0x08   0 push, 1..8 forehands, 9..16 backhands, -1 = missed
        int32_t m_swing;            // +0x0C   pongBallHitData::xmlNodeStructSwingType
        int32_t m_opponentSwing;    // +0x10   the swing of the hit before, -1 = none
        bool    m_bNet;             // +0x14   touched the net
        int32_t m_bounces;          // +0x18   on the other side of the table
        bool    m_bForcedWide;      // +0x1C   far from the middle of the table
        bool    m_bForcedBySpin;    // +0x1D   and to the side that the side spin of the hit before goes to
        float   m_focus;            // +0x20   how full the focus meter was, 0 to 1
        float   m_aimDistance;      // +0x24   from the target that the player started with
    };

    enum ServeResult : int32_t {
        SERVE_GOOD = 0,
        SERVE_FAULT_NET = 1,        // did not clear the net
        SERVE_FAULT_OTHER = 2,
    };
    enum { kMaxServes = 8, kMaxHits = 8 };

    enum Value {
        VALUE_POINT_DEFICIT = 0,    // most points behind
        VALUE_FORCED_WIDE = 1,      // points lost after a shot that forced him away from the middle
        VALUE_TOO_FAR = 2,          // points lost because the ball bounced more than once behind his half
        VALUE_RALLY_LENGTH = 3,     // hits in the rally
        VALUE_RALLY_START = 4,      // time of the serve
    };

    /** Both lists lose their oldest entry when they have 7. */
    void AddServeResult(ServeResult result);            //      @ 0x821F2EE0
    /** The new entry is not filled. */
    Hit& AddHit();                                      //      @ 0x821F2F40

    // The newest entry of both lists is the first one.
    int32_t m_serveResults[kMaxServes];     // +0x2C
    int32_t m_serveCount = 0;       // +0x4C
    Hit     m_hits[kMaxHits];       // +0x50   without the serve
    int32_t m_hitCount = 0;         // +0x190
};

/** [vtable @ 0x8204C678]. GetValueCount is 0x822193E8. */
class gdStatsMatch : public gdStatsArrayGroup<30> {
public:
    enum Value {
        VALUE_ACES = 0,
        VALUE_SERVE_WINNERS = 1,        // points of the server without another hit of his
        VALUE_FOCUS_SHOTS = 2,
        VALUE_FOCUS_SHOT_POINTS = 3,
        VALUE_FOCUS_SHOTS_IN = 4,       // that hit the table
        VALUE_FOREHANDS = 5,
        VALUE_FOREHAND_POINTS = 6,
        VALUE_BACKHANDS = 7,            // and every other hit that is no forehand
        VALUE_BACKHAND_POINTS = 8,
        VALUE_SPECIAL_SHOTS = 9,        // pongBallHitData::xmlNodeStructSwingType 6 and 11
        VALUE_SLAM_POINTS = 10,
        VALUE_STRETCHED_HITS = 11,      // lunges and shots from too close, too far or too late
        VALUE_STRETCHED_HIT_POINTS = 12,
        VALUE_SOFT_SHOTS = 13,
        VALUE_SOFT_SHOT_POINTS = 14,
        VALUE_SOFT_SHOTS_IN = 15,
        VALUE_DEUCES = 16,
        VALUE_LONGEST_RALLY = 17,       // that the player won
        VALUE_POINT_LEAD_LOST = 18,     // most points behind
        VALUE_POINT_DEFICIT_WON = 19,   // most points behind in a game that he won
        VALUE_FOCUS_METER_FILLS = 20,
        VALUE_BAD_SOFT_SHOTS = 21,      // pongPlayer::m_isSoftShotReleased was set for a hit
        VALUE_FAULTS = 22,
        VALUE_LETS = 23,
        VALUE_POINTS_BY_SPIN = 24,      // four, for the last hit; see gdStatsGame::Hit::m_spin
        VALUE_SKUNKS = 28,              // games without a point for the opponent
        VALUE_GAME_DEFICIT = 29,        // most games behind
    };

    gdStatsMatch();                                     //      @ 0x822190E0
    void Reset() override;                              // [0]  @ 0x82219280
    const char* GetName() const override;               // [1]  @ 0x822190D0
};

/** Eight values for every character.  [vtable @ 0x8204C61C] */
class gdStatsOfflineCharacter : public gdStatsGroup {
public:
    enum { VALUES_PER_CHARACTER = 8 };
    enum Value {
        VALUE_CHOSEN = 0,
        VALUE_MATCHES_WON = 1,
        VALUE_MATCHES_LOST = 2,
        VALUE_BEST_CIRCUIT = 3,         // index of the hardest circuit won, -1 = none
        VALUE_CIRCUITS_WON = 4,         // four
    };

    gdStatsOfflineCharacter();                          //      @ 0x82218A28
    virtual ~gdStatsOfflineCharacter();                 // [6]  @ 0x82218B68
    void Reset() override;                              // [0]  @ 0x82218BD8
    const char* GetName() const override;               // [1]  @ 0x82218A18
    const gdStatValue* GetValue(int index) const override;  // [2]  @ 0x82218D80
    gdStatValue* GetValue(int index) override;          // [3]  @ 0x82218D80
    int GetValueCount() const override;                 // [4]  @ 0x82218DE0
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x82218DF0

    /** The character that a value of GetValue belongs to. */
    int GetCharacter(int index) const;                  //      @ 0x82218E60

    typedef gdStatValue CharacterValues[VALUES_PER_CHARACTER];
    CharacterValues* m_pCharacters = nullptr;           // +0x04
    uint16_t m_characterCount = 0;                      // +0x08
    uint16_t m_characterCapacity = 0;                   // +0x0A
};

/** Two values for each of the four circuits.  [vtable @ 0x8204C650] */
class gdStatsOfflineCircuit : public gdStatsArrayGroup<8> {
public:
    enum { VALUES_PER_CIRCUIT = 2 };
    enum Value {
        VALUE_WINS = 0,
        VALUE_BEST_TIME = 1,            // seconds, 0 = none
    };

    gdStatsOfflineCircuit();                            //      inlined in 0x82217FC0
    void Reset() override;                              // [0]  @ 0x82218F08
    const char* GetName() const override;               // [1]  @ 0x82218EF8
    const gdStatValue* GetValue(int index) const override;  // [2]  @ 0x82218F70
    gdStatValue* GetValue(int index) override;          // [3]  @ 0x82218F70
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x82218FD0

    int GetCircuit(int index) const;                    //      @ 0x82219040
};

/** [vtable @ 0x8204CD34]. GetValueCount is 0x8221CDF8. */
class gdStatsOfflineGeneral : public gdStatsArrayGroup<34> {
public:
    enum Value {
        VALUE_PLAY_TIME = 0,
        VALUE_POINTS_WON = 1,
        VALUE_POINTS_LOST = 2,
        VALUE_HITS = 3,
        VALUE_FASTEST_HIT = 4,
        // hits with each spin and points won with them; see gdStatsGame::Hit::m_spin
        VALUE_HITS_TOPSPIN = 5,
        VALUE_POINTS_TOPSPIN = 6,
        VALUE_HITS_BACKSPIN = 7,
        VALUE_POINTS_BACKSPIN = 8,
        VALUE_HITS_SIDESPIN_RIGHT = 9,
        VALUE_POINTS_SIDESPIN_RIGHT = 10,
        VALUE_HITS_SIDESPIN_LEFT = 11,
        VALUE_POINTS_SIDESPIN_LEFT = 12,
        VALUE_FOCUS_SHOTS = 13,
        VALUE_FOCUS_SHOT_POINTS = 14,
        VALUE_SOFT_SHOTS = 15,
        VALUE_SOFT_SHOT_POINTS = 16,
        VALUE_SOFT_SHOT_POINTS_LOST = 17,
        VALUE_SPECIAL_SHOTS = 18,
        VALUE_SLAM_POINTS = 19,
        VALUE_SLAM_POINTS_LOST = 20,
        VALUE_STRETCHED_HITS = 21,
        VALUE_STRETCHED_HIT_POINTS = 22,
        VALUE_PLAY_TIME_ON_FIRE = 23,   // with one of gdGameData::m_onFire set
        VALUE_POINTS_ON_FIRE = 24,      // same
        VALUE_LETS = 25,
        VALUE_FAULTS = 26,
        VALUE_RETURNS_OUT = 27,
        VALUE_RETURNS_NET = 28,
        VALUE_RETURNS_NET_GRAZE = 29,
        // characters, -1 = none
        VALUE_MOST_CHOSEN = 30,
        VALUE_MOST_MATCHES_WON = 31,
        VALUE_MOST_MATCHES_LOST = 32,
        VALUE_FIRST_SERVE_TIPS = 33,
    };

    gdStatsOfflineGeneral();                            //      @ 0x8221CB60
    void Reset() override;                              // [0]  @ 0x8221CD40
    const char* GetName() const override;               // [1]  @ 0x8221CB50
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221CE00
};

/** Matches against another human, or against the computer.  [vtable @ 0x8204CD68] */
class gdStatsOfflineHumanCPU : public gdStatsArrayGroup<11> {
public:
    enum Value {
        VALUE_MATCHES_WON = 0,
        VALUE_MATCHES_LOST = 1,
        VALUE_LONGEST_RALLY = 2,
        VALUE_LONGEST_RALLY_TIME = 3,
        VALUE_COMEBACKS = 4,            // games won from far behind
        VALUE_COMEBACKS_LOST = 5,
        VALUE_SKUNKS = 6,               // games without a point for the opponent
        VALUE_SKUNKED = 7,
        VALUE_WINNING_MARGINS = 8,      // sum over the games won
        VALUE_GAMES_WON = 9,
        VALUE_AVERAGE_MARGIN = 10,
    };

    gdStatsOfflineHumanCPU();                           //      @ 0x8221CF20
    void Reset() override;                              // [0]  @ 0x8221CFC0
    const char* GetName() const override;               // [1]  @ 0x8221CF10
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221D108
};

/** [vtable @ 0x8204CDC8] */
class gdStatsOfflineSession : public gdStatsArrayGroup<4> {
public:
    enum Value {
        VALUE_MATCHES_WON = 0,
        VALUE_MATCHES_LOST = 1,
        VALUE_GAMES_WON = 2,
        VALUE_GAMES_LOST = 3,
    };

    gdStatsOfflineSession();                            //      inlined in 0x82218938
    void Reset() override;                              // [0]  @ 0x8221D2D0
    const char* GetName() const override;               // [1]  @ 0x8221D2C0
};

/** [vtable @ 0x8204CD98] */
class gdStatsOnlineGeneral : public gdStatsArrayGroup<7> {
public:
    enum Value {
        VALUE_PLAY_TIME = 0,
        VALUE_SKUNKS = 1,               // in ranked matches
        VALUE_MATCHES_WON = 2,
        VALUE_MATCHES_LOST = 3,
        VALUE_WIN_STREAK = 4,           // in ranked matches
        VALUE_BEST_WIN_STREAK = 5,
        VALUE_TOURNAMENTS_WON = 6,      // ranked ones
    };

    gdStatsOnlineGeneral();                             //      inlined in 0x82217FC0
    void Reset() override;                              // [0]  @ 0x8221D178
    const char* GetName() const override;               // [1]  @ 0x8221D168
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221D268
};
