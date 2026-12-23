/**
 * pong_gamer_settings.hpp — what a gamer has set in his console, for all games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The settings that the game reads of each gamer, with XUserReadProfileSettings. */
struct GamerSettings {
    /** Ids of the Xbox libraries, in the order of m_pValues. */
    enum Id : uint32_t {
        CONTROLLER_VIBRATION = 0x10040003,      // XPROFILE_OPTION_CONTROLLER_VIBRATION: 0 off, 3 on
        GAMERCARD_REGION = 0x1004000C,
        GAMERCARD_CRED = 0x1004000D,
        GAMERCARD_REP = 0x1004000E,
        GAMER_DIFFICULTY = 0x10040015,
    };
    enum { kCount = 5 };
    enum Difficulty : int32_t { DIFFICULTY_UNKNOWN = -1, DIFFICULTY_NORMAL = 0, DIFFICULTY_EASY = 1, DIFFICULTY_HARD = 2 };

    /** XUSER_PROFILE_SETTING, 0x28 bytes. */
    struct Value {
        enum Source : int32_t { SOURCE_NO_VALUE = 0, SOURCE_PERMISSION_DENIED = 3 };

        Source m_source;            // +0x00
        uint32_t m_unk04;           // +0x04
        uint32_t m_user[2];         // +0x08
        uint32_t m_id;              // +0x10
        uint32_t m_unk14;           // +0x14
        uint32_t m_type;            // +0x18
        uint32_t m_unk1C;           // +0x1C
        int32_t m_int;              // +0x20
        uint32_t m_unk24;           // +0x24
    };

    /**
     * Gets a value, null if the console did not give it. Always returns true. The original also looks in front of
     * the list for an unknown id. @ 0x82369F90
     */
    bool Find(uint32_t id, const Value** value) const;
    Difficulty GetDifficulty() const;           // @ 0x82369E78
    bool IsVibrationWanted() const;             // @ 0x82369F18

    uint32_t m_unk00[2];            // +0x00
    const Value* m_pValues;         // +0x08
};
