/**
 * grc_state.hpp — Device states with a cache, and the lights
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Setting a state only notes the wanted value. grcState_Flush, called before anything is drawn,
 * sends the ones that differ from what the device has.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_effect.hpp"

namespace rage {
class grcTexture;
}
using rage::grcTexture;

/** Index into the arrays of states. The ones that are missing have no effect in this build. */
enum grcStateId {
    grcsCullMode = 0,     // 0 = none, 1, 2
    grcsLighting = 1,     // grcLighting
    grcsBlendSet = 3,     // grcBlendSet, or grcMakeBlendSet
    grcsAlphaFunc = 4,    // grcCompareFunc
    grcsAlphaRef = 5,
    grcsDepthFunc = 6,    // grcCompareFunc
    grcsDepthWrite = 7,
    grcsReservedAfterDepthWrite = 8,   // default -1; only copied, purpose unknown
    grcsColorWrite = 9,   // bits: 1 red, 2 green, 4 blue, 8 alpha
    grcsAlphaTest = 10,
    grcsAlphaBlend = 12,
    grcsReservedBeforeFillMode = 15,   // default -1; only copied, purpose unknown
    grcsFillMode = 16,    // 0 = points, 1 = lines, 2 = solid
    grcsTextureStages = 18,  // textures from this number on are released
    grcsDepthTest = 19,
    grcsCount = 22,
};

enum grcLighting { grclmNone = 0, grclmDirectional = 1, grclmPoint = 2 };

enum grcCompareFunc {
    grccfNever = 0, grccfAlways = 1, grccfLess = 2, grccfLessEqual = 3,
    grccfEqual = 4, grccfGreaterEqual = 5, grccfGreater = 6, grccfNotEqual = 7,
};

/** How a pixel is combined with what is there. */
enum grcBlendSet {
    grcbsNormal = 0,              // source * alpha + destination * (1 - alpha)
    grcbsAddOpaque = 1,           // source + destination
    grcbsSourceMinusDestination = 2,
    grcbsInverseAlpha = 3,        // source * (1 - alpha) + destination * alpha
    grcbsAddDestinationAlpha = 4,  // source * destination alpha + destination
    grcbsOverwrite = 5,           // source
    grcbsDestinationAlpha = 6,    // source * destination alpha + destination * (1 - destination alpha)
    grcbsAdd = 7,                 // source * alpha + destination
    grcbsSubtractOpaque = 8,      // destination - source
    grcbsMin = 9,
    grcbsMax = 10,
    grcbsSubtract = 11,           // destination - source * alpha
    grcbsCustom = 0x4000,         // see grcMakeBlendSet
};

/** Any pair of D3DBLEND factors as a value for grcsBlendSet. */
constexpr int32_t grcMakeBlendSet(uint32_t source, uint32_t destination) {
    return static_cast<int32_t>(destination << 16 | source | grcbsCustom);
}

/** State of a texture stage; only the texture of the first stage has an effect. */
struct grcTextureStage {
    grcTexture* m_pTexture;   // +0x0
    int32_t     m_reservedNumber;  // +0x4  default 1, only copied, purpose unknown
    int32_t     m_reservedStageNumber;  // +0x8  default: the number of the stage, only copied
};
static constexpr int kGrcTextureStageCount = 8;

extern "C" {
extern int32_t  g_grcState[grcsCount];                 // @ 0x825EBBD8  wanted
extern int32_t  g_grcDeviceState[grcsCount];           // @ 0x825EBB80  sent last
extern int32_t  g_grcDefaultState[grcsCount];          // @ 0x825C8F58
extern uint32_t g_grmShaderFx_flushRequired;           // @ 0x825EBB1C  bit n = state n differs
extern grcTextureStage g_grcDefaultTextureStages[kGrcTextureStageCount];  // @ 0x825C8FB0
extern grcTextureStage g_grcTextureStages[kGrcTextureStageCount];         // @ 0x825EBB20
extern grcTextureStage g_grcDeviceTextureStages[kGrcTextureStageCount];   // @ 0x825EBAB8
extern uint32_t g_grmShaderFx_forceResetFlag;          // @ 0x825EBAB4  four bits per stage, one per member
/** Sets one member of a stage: 0 is the texture, which is all that the game sets. @ 0x820F76F8 */
void grcState_SetTexture(int stage, int member, void* value);
}
extern int32_t g_grcMaxLighting;    // @ 0x825C8F54
extern bool    g_bTexturesEnabled;  // @ 0x825C89E5  false = everything is drawn with the texture "none"

inline void grcMarkState(int state) {
    const uint32_t bit = 1u << state;
    if (g_grcState[state] == g_grcDeviceState[state]) {
        g_grmShaderFx_flushRequired &= ~bit;
    } else {
        g_grmShaderFx_flushRequired |= bit;
    }
}

inline void grcSetState(int state, int32_t value) {
    g_grcState[state] = value;
    grcMarkState(state);
}

/** Inlined nearly everywhere. @ 0x82112B00 */
inline void grcSetLighting(int32_t mode) {
    grcSetState(grcsLighting, mode < g_grcMaxLighting ? mode : g_grcMaxLighting);
}

inline void grcSetTexture(grcTexture* pTexture) {
    g_grcTextureStages[0].m_pTexture = pTexture;
    if (g_grcDeviceTextureStages[0].m_pTexture == pTexture) {
        g_grmShaderFx_forceResetFlag &= ~1u;
    } else {
        g_grmShaderFx_forceResetFlag |= 1u;
    }
}

/** Sends the states that differ. @ 0x8215B138 */
void grcState_Flush();
inline void grcState_FlushIfNeeded() {
    if (g_grmShaderFx_flushRequired != 0 || g_grmShaderFx_forceResetFlag != 0) {
        grcState_Flush();
    }
}

/** Gives all states their defaults, to be sent with the next draw. @ 0x82154210 */
void grcState_SetDefaults();
/** The same, and sends all of them now, also if they seem to be unchanged. @ 0x82154128 */
void grcState_Reset();
/** Changes a default and the state itself. @ 0x8213CC50 */
void grcState_SetDefault(int state, int32_t value);

// ── Lights ───────────────────────────────────────────────────────────────────────────────────────

struct grcLight {
    enum Type : uint8_t { kPoint = 0, kDirectional = 1 };

    FXLConstant m_direction;   // +0x00
    FXLConstant m_position;    // +0x10
    FXLConstant m_color;       // +0x20
    float       m_intensity;   // +0x30
    float       m_falloff;     // +0x34
    uint8_t     m_type;        // +0x38
    bool        m_isNegative;  // +0x39  makes the intensity negative for the shaders
    bool        m_bIsNegative; // +0x3A  takes light away
    uint8_t     m_padding;     // +0x3B
};
static_assert(sizeof(grcLight) == 0x40, "grcLight size");

struct grcLightGroup {
    static constexpr int kMaxLights = 8;

    // Inlined in the original. The two arrays of gdLevelData, with four groups each, have a loop of the compiler over
    // it, the function at 821DC4F8.
    grcLightGroup() : m_count(3), m_reservedCount(3) { Reset(-1); }

    /** Gives the used lights and the ambient light their defaults; the types of the lights stay. */
    void Reset(int unused);                                  // @ 0x82154628

    grcLight    m_lights[kMaxLights];  // +0x000
    FXLConstant m_ambient;             // +0x200
    int16_t     m_count;               // +0x210
    int16_t     m_reservedCount;       // +0x212  starts like m_count, only copied; purpose unknown

    grcLightGroup& operator=(const grcLightGroup& other);    // @ 0x8213E0A8
};
static_assert(sizeof(grcLightGroup) == 0x220, "grcLightGroup size");

/** Makes the lights known to all effects. @ 0x82154320 */
void grcState_SetLightingGroup(const grcLightGroup& group);
extern grcLightGroup g_grcLightingGroup;  // @ 0x825CA610  the last one
extern FXLHANDLE g_grcLightColorVar;        // @ 0x825EBB18  0 = the parameters of the lights must be looked up
