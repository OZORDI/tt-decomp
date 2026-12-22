/**
 * xact2_effects.hpp — descriptions of the signal processors that effects.list can name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The processors themselves are in game/audio/pong_audio_effects.hpp.
 */
#pragma once

#include "xact2_types.hpp"

namespace rage {

/** Names of all effect parameters; the game passes an index into this table. */
constexpr int32_t kAudNumEffectParamNames = 17;
extern const char* const g_audEffectParamNames[kAudNumEffectParamNames];  // @ 0x825C2C48

/** Range and default of one parameter of an effect. */
struct audEffectParamDefinition {
    uint8_t m_index;     // +0x00  number the effect itself uses
    char    m_name[40];  // +0x01
    char    m_unit[43];  // +0x29
    float   m_value;     // +0x54
    float   m_min;       // +0x58
    float   m_max;       // +0x5C
    float   m_default;   // +0x60
    float   m_step;      // +0x64
    int32_t m_isMode;    // +0x68  a choice from a list, not a quantity

    audEffectParamDefinition(uint8_t index, const char* name, const char* unit, float min, float max, float value,
                             float step);

    /** A choice from numModes modes. The unit and the size of the list are passed but not stored. */
    audEffectParamDefinition(uint8_t index, const char* name, const char* unit, float min, float numModes,
                             float value, float step, int32_t isMode);
};

/** A kind of effect. */
struct audEffectDefinition {
    static constexpr int32_t kMaxParams = 10;

    uint32_t                  m_id;                   // +0x00  given out by XAudio
    char                      m_name[40];             // +0x04
    audEffectParamDefinition* m_apParams[kMaxParams]; // +0x2C
    int32_t                   m_numParams;            // +0x54
    int32_t                   m_isRegistered;         // +0x58
    int32_t                   m_isUsed;               // +0x5C
    xaudEffectGetSize         m_getSize;              // +0x60
    xaudEffectCreate          m_create;               // +0x64

    audEffectDefinition(const char* name, xaudEffectGetSize getSize, xaudEffectCreate create);
};

/** The effects that can be loaded. */
struct audEffectManager {
    static constexpr int32_t kMaxEffects = 10;

    audEffectDefinition* m_apEffects[kMaxEffects];  // +0x00
    int32_t              m_numEffects;              // +0x28

    audEffectManager();

    int32_t FindEffect(const char* name);
    int32_t RegisterEffect(int32_t index, bool unused);
};

extern audEffectManager* g_audEffectManager;  // @ 0x825EE290

}  // namespace rage
