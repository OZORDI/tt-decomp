/**
 * gd_stats_profile.hpp — the statistics as they are kept in the saved game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The values are saved without names: all integers of the groups in their order, then all floats.
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"

namespace rage {
class parStructure;
}

/** The values of one character.  [vtable @ 0x82041630], 0x34 bytes */
class gdStatsProfileNamedGroup {
public:
    gdStatsProfileNamedGroup() { m_name[0] = '\0'; }
    virtual ~gdStatsProfileNamedGroup() {}              // [0] @ 0x821E77C8
    virtual rage::parStructure* GetStructure() const;   // [1] @ 0x821E0D48
    static void RegisterStructure();                    //     @ 0x821E1448

    char m_name[0x20];              // +0x04  "Name"
    atArray<int32_t> m_ints;        // +0x24  "Ints"
    atArray<float> m_floats;        // +0x2C  "Floats"
};

/** The values of all other groups.  [vtable @ 0x82041640], 0x14 bytes */
class gdStatsProfileGroup {
public:
    virtual ~gdStatsProfileGroup() {}                   // [0] @ 0x821E0DC8 (body 0x821E0D58)
    virtual rage::parStructure* GetStructure() const;   // [1] @ 0x821E0DB8
    static void RegisterStructure();                    //     @ 0x821E12D0

    atArray<int32_t> m_ints;        // +0x04  "Ints"
    atArray<float> m_floats;        // +0x0C  "Floats"
};

/** Saved form of the statistics of one profile.  [vtable @ 0x82041650], 0x20 bytes */
class gdStatsProfile {
public:
    virtual ~gdStatsProfile() {}                        // [0] @ 0x821E0EB0 (body 0x821E0E18)
    virtual rage::parStructure* GetStructure() const;   // [1] @ 0x821E0EA0
    static void RegisterStructure();                    //     @ 0x821E1130

    gdStatsProfileGroup m_values;                       // +0x04  "NonCharacterStats"
    atArray<gdStatsProfileNamedGroup> m_characters;     // +0x18  "CharacterStats"
};
