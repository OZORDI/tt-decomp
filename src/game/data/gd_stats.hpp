/**
 * gd_stats.hpp — groups of player statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each group is a list of typed values the statistics screens read by index.
 * What the individual values count is not established.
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

    void Reset();
    // Works on the integer whatever the type is.
    void ApplyInt(int operand, int operation);  // @ 0x821F2FC0
    // Works on the float whatever the type is.
    void ApplyFloat(float operand, int operation);  // @ 0x821F3078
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
    virtual const gdStatValue* GetValue(int index) const = 0;   // [2]
    virtual gdStatValue* GetValue(int index) = 0;       // [3]  same code as slot 2
    virtual int GetValueCount() const = 0;              // [4]
    virtual void GetText(char* text, int textSize, int index);  // [5]  @ 0x822193F0 (plain numbers)

protected:
    ~gdStatsGroup() = default;

    // @ 0x821F3130. Leaves the text alone when the value has no known type.
    static void FormatValue(char* text, int textSize, const gdStatValue* value, int format);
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
    void ResetValues() {
        for (gdStatValue& value : m_values) {
            value.Reset();
        }
    }
};

/** [vtable @ 0x8204382C] */
class gdStatsGame : public gdStatsArrayGroup<5> {
public:
    virtual ~gdStatsGame() {}                           // [6]  @ 0x821F2D90
    void Reset() override;                              // [0]  @ 0x821F2DD8
    const char* GetName() const override;               // [1]  @ 0x821F2D80

    /** 0x28 bytes */
    struct Hit {
        float   m_speed;            // +0x00
        int32_t m_spin;             // +0x04   xmlNodeStructSpinType, -1 = none
        int32_t m_type;             // +0x08   0 push, 1..8 forehands, 9..16 backhands, -1 = missed
        int32_t m_swing;            // +0x0C
        uint8_t m_unk10[4];         // +0x10
        bool    m_bNet;             // +0x14   touched the net
        int32_t m_bounces;          // +0x18
        uint8_t m_unk1C;            // +0x1C
        bool    m_unk1D;            // +0x1D
        float   m_unk20;            // +0x20
        float   m_unk24;            // +0x24
    };

    // The newest entry of both lists is the first one.
    int32_t m_serveResults[8];      // +0x2C   1 = did not clear the net
    int32_t m_serveCount;           // +0x4C   zeroed by Reset
    Hit     m_hits[8];              // +0x50
    int32_t m_hitCount;             // +0x190  zeroed by Reset
};

/** [vtable @ 0x8204C678] */
class gdStatsMatch : public gdStatsArrayGroup<30> {
public:
    void Reset() override;                              // [0]  @ 0x82219280
    const char* GetName() const override;               // [1]  @ 0x822190D0
};

/** Eight values for every character.  [vtable @ 0x8204C61C] */
class gdStatsOfflineCharacter : public gdStatsGroup {
public:
    enum { VALUES_PER_CHARACTER = 8 };

    virtual ~gdStatsOfflineCharacter();                 // [6]  @ 0x82218B68
    void Reset() override;                              // [0]  @ 0x82218BD8
    const char* GetName() const override;               // [1]  @ 0x82218A18
    const gdStatValue* GetValue(int index) const override;  // [2]  @ 0x82218D80
    gdStatValue* GetValue(int index) override;          // [3]  @ 0x82218D80
    int GetValueCount() const override;                 // [4]  @ 0x82218DE0
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x82218DF0

    typedef gdStatValue CharacterValues[VALUES_PER_CHARACTER];
    CharacterValues* m_pCharacters = nullptr;           // +0x04
    uint16_t m_characterCount = 0;                      // +0x08
    uint16_t m_characterCapacity = 0;                   // +0x0A
};

/** Two values for each of the four circuits.  [vtable @ 0x8204C650] */
class gdStatsOfflineCircuit : public gdStatsArrayGroup<8> {
public:
    enum { VALUES_PER_CIRCUIT = 2 };

    void Reset() override;                              // [0]  @ 0x82218F08
    const char* GetName() const override;               // [1]  @ 0x82218EF8
    const gdStatValue* GetValue(int index) const override;  // [2]  @ 0x82218F70
    gdStatValue* GetValue(int index) override;          // [3]  @ 0x82218F70
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x82218FD0
};

/** [vtable @ 0x8204CD34] */
class gdStatsOfflineGeneral : public gdStatsArrayGroup<34> {
public:
    void Reset() override;                              // [0]  @ 0x8221CD40
    const char* GetName() const override;               // [1]  @ 0x8221CB50
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221CE00
};

/** [vtable @ 0x8204CD68] */
class gdStatsOfflineHumanCPU : public gdStatsArrayGroup<11> {
public:
    void Reset() override;                              // [0]  @ 0x8221CFC0
    const char* GetName() const override;               // [1]  @ 0x8221CF10
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221D108
};

/** [vtable @ 0x8204CDC8] */
class gdStatsOfflineSession : public gdStatsArrayGroup<4> {
public:
    void Reset() override;                              // [0]  @ 0x8221D2D0
    const char* GetName() const override;               // [1]  @ 0x8221D2C0
};

/** [vtable @ 0x8204CD98] */
class gdStatsOnlineGeneral : public gdStatsArrayGroup<7> {
public:
    void Reset() override;                              // [0]  @ 0x8221D178
    const char* GetName() const override;               // [1]  @ 0x8221D168
    void GetText(char* text, int textSize, int index) override;     // [5]  @ 0x8221D268
};
