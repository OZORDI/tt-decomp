/**
 * pong_gamer_settings.hpp — what a gamer has set in his console, for all games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The settings that the game reads of each gamer, with XUserReadProfileSettings. */
struct GamerSettings {
    /** Ids of the Xbox libraries, in the order of the values. */
    enum Id : uint32_t {
        CONTROLLER_VIBRATION = 0x10040003,      // XPROFILE_OPTION_CONTROLLER_VIBRATION: 0 off, 3 on
        VOICE_MUTED = 0x1004000C,               // XPROFILE_OPTION_VOICE_MUTED
        VOICE_THRU_SPEAKERS = 0x1004000D,       // XPROFILE_OPTION_VOICE_THRU_SPEAKERS
        VOICE_VOLUME = 0x1004000E,              // XPROFILE_OPTION_VOICE_VOLUME
        GAMER_DIFFICULTY = 0x10040015,
    };
    enum { kCount = 5 };
    enum Difficulty : int32_t { DIFFICULTY_UNKNOWN = -1, DIFFICULTY_NORMAL = 0, DIFFICULTY_EASY = 1, DIFFICULTY_HARD = 2 };

    /** XUSER_PROFILE_SETTING, 0x28 bytes. */
    struct Value {
        enum Source : int32_t { SOURCE_NO_VALUE = 0, SOURCE_PERMISSION_DENIED = 3 };

        Source m_source;            // +0x00
        uint32_t m_paddingAfterSource;  // +0x04
        uint32_t m_user[2];         // +0x08
        uint32_t m_id;              // +0x10
        uint32_t m_paddingAfterId;  // +0x14
        uint32_t m_type;            // +0x18
        uint32_t m_reservedAfterType;  // +0x1C
        int32_t m_int;              // +0x20
        uint32_t m_secondWord;      // +0x24  of a value with 8 bytes

        /** Takes over the type and the value. Inlined in the original. */
        void SetData(const Value& other) {
            m_type = other.m_type;
            m_reservedAfterType = other.m_reservedAfterType;
            m_int = other.m_int;
            m_secondWord = other.m_secondWord;
        }
    };

    /**
     * Gets a value, null if the console did not give it. Always returns true. The original also looks in front of
     * the list for an unknown id. @ 0x82369F90
     */
    bool Find(uint32_t id, const Value** value) const;
    Difficulty GetDifficulty() const;           // @ 0x82369E78
    bool IsVibrationWanted() const;             // @ 0x82369F18
    /** Inlined in pongLiveManager::Process. */
    void SetWantsVibration(bool isWanted);

    /** Settings that the game has changed and that are to be written: a bit for each index. */
    bool IsChanged(int index) const { return (m_changed & 1u << index) != 0; }   // inlined in the original

    uint32_t m_changed;             // +0x00
    /** XUSER_READ_PROFILE_SETTING_RESULT with its values behind it. */
    struct Result {
        uint32_t m_count;           // +0x04
        const Value* m_pValues;     // +0x08
        Value m_values[kCount];     // +0x0C
    } m_result;
};

extern const uint32_t g_gamerSettingIds[GamerSettings::kCount];   // @ 0x8202C030
