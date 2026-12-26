/**
 * grc_state.cpp — Device states with a cache, and the lights
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_state.hpp"

#include "graphics/d3d_device.hpp"
#include "graphics/grc_texture.hpp"

uint32_t g_grmShaderFx_flushRequired = 0u;  // @ 0x825EBB1C
uint32_t g_grmShaderFx_forceResetFlag = 0u;  // @ 0x825EBAB4

int32_t g_grcState[grcsCount] = {};
int32_t g_grcDeviceState[grcsCount] = {};
int32_t g_grcDefaultState[grcsCount] = {0, 0, 0, 0, grccfNotEqual, 0, grccfLessEqual, 1, -1, 0xF, 1,
                                        0, 1, 0, 1, -1, 2, 0, 1, 1, 0, 0};
grcTextureStage g_grcTextureStages[kGrcTextureStageCount] = {};
grcTextureStage g_grcDeviceTextureStages[kGrcTextureStageCount] = {};
grcTextureStage g_grcDefaultTextureStages[kGrcTextureStageCount] = {
    {nullptr, 1, 0}, {nullptr, 1, 1}, {nullptr, 1, 2}, {nullptr, 1, 3},
    {nullptr, 1, 4}, {nullptr, 1, 5}, {nullptr, 1, 6}, {nullptr, 1, 7},
};
uint32_t g_grcResetFlags = 0;    // @ 0x825EBC38  bit 0 set by the resets, not read
int32_t g_grcMaxLighting = 1;
bool g_bTexturesEnabled = true;


// D3D values of the states.
static const uint32_t kCullModes[3] = {0, 6, 2};                                    // @ 0x825D4CC4
static const uint32_t kColorWriteMasks[16] = {0, 1, 2,  3,  4,  5,  6,  7,
                                              8, 9, 10, 11, 12, 13, 14, 15};        // @ 0x825D4CD0
static const uint32_t kCompareFuncs[8] = {0, 7, 1, 3, 2, 6, 4, 5};                  // @ 0x825D4D10
static const uint32_t kFillModes[3] = {1, 0x25, 0};                                 // @ 0x825D4D30
static const uint32_t kReversedDepthFuncs[8] = {0, 7, 4, 6, 2, 3, 1, 5};            // @ 0x825D4D3C

/** grcState_SetTexture @ 0x820F76F8 | size: 0x60 */
void grcState_SetTexture(int stage, int member, void* value) {
    // The three members of a stage are taken as an array, as in the original.
    reinterpret_cast<void**>(&g_grcTextureStages[stage])[member] = value;
    const uint32_t bit = 1u << (stage * 4 + member);
    if (value == reinterpret_cast<void**>(&g_grcDeviceTextureStages[stage])[member]) {
        g_grmShaderFx_forceResetFlag &= ~bit;
    } else {
        g_grmShaderFx_forceResetFlag |= bit;
    }
}

/** Factors and operation of the grcBlendSet values. */
struct BlendSet {
    uint32_t m_source;       // D3DBLEND
    uint32_t m_destination;
    uint32_t m_operation;    // D3DBLENDOP: 0 add, 1 source - destination, 2 min, 3 max, 4 destination - source
};

static const uint32_t kBlendSetCount = 12;
static const BlendSet kBlendSets[kBlendSetCount] = {
    {6, 7, 0}, {1, 1, 0}, {1, 1, 1}, {7, 6, 0}, {10, 1, 0}, {1, 0, 0},
    {10, 11, 0}, {6, 1, 0}, {1, 1, 4}, {1, 1, 2}, {1, 1, 3}, {6, 1, 4},
};

static void SendState(int state, uint32_t d3dState, uint32_t value) {
    g_grcDeviceState[state] = g_grcState[state];
    g_pD3DDevice->SetRenderState(d3dState, value);
}

/** grcState_SetDefault @ 0x8213CC50 | size: 0x58 */
void grcState_SetDefault(int state, int32_t value) {
    g_grcDefaultState[state] = value;
    grcSetState(state, value);
}

/** grcState_Reset @ 0x82154128 | size: 0xE8 */
void grcState_Reset() {
    for (int i = 0; i < grcsCount; ++i) {
        g_grcState[i] = g_grcDefaultState[i];
        g_grcDeviceState[i] = ~g_grcDefaultState[i];
    }
    for (int i = 0; i < kGrcTextureStageCount; ++i) {
        const grcTextureStage& stage = g_grcDefaultTextureStages[i];
        g_grcTextureStages[i] = stage;
        g_grcDeviceTextureStages[i].m_pTexture =
            reinterpret_cast<grcTexture*>(~reinterpret_cast<uintptr_t>(stage.m_pTexture));
        g_grcDeviceTextureStages[i].m_reservedNumber = ~stage.m_reservedNumber;
        g_grcDeviceTextureStages[i].m_reservedStageNumber = ~stage.m_reservedStageNumber;
    }
    g_grcResetFlags = 1;
    g_grmShaderFx_flushRequired = ~0u;
    g_grmShaderFx_forceResetFlag = ~0u;
    grcState_Flush();
}

/** grcState_SetDefaults @ 0x82154210 | size: 0x110 */
void grcState_SetDefaults() {
    for (int i = 0; i < grcsCount; ++i) {
        grcSetState(i, g_grcDefaultState[i]);
    }
    for (int i = 0; i < kGrcTextureStageCount; ++i) {
        const grcTextureStage& stage = g_grcDefaultTextureStages[i];
        const grcTextureStage& deviceStage = g_grcDeviceTextureStages[i];
        g_grcTextureStages[i] = stage;
        const uint32_t differences = (stage.m_pTexture != deviceStage.m_pTexture ? 1u : 0u) |
                                     (stage.m_reservedNumber != deviceStage.m_reservedNumber ? 2u : 0u) |
                                     (stage.m_reservedStageNumber != deviceStage.m_reservedStageNumber ? 4u : 0u);
        g_grmShaderFx_forceResetFlag = (g_grmShaderFx_forceResetFlag & ~(7u << (i * 4))) | differences << (i * 4);
    }
    g_grcResetFlags |= 1;
}

/** grcState_Flush @ 0x8215B138 | size: 0x6B0 */
void grcState_Flush() {
    for (int i = 0; i < kGrcTextureStageCount; ++i) {
        if ((g_grmShaderFx_forceResetFlag >> (i * 4) & 1) != 0) {
            grcTexture* const pTexture = g_grcTextureStages[i].m_pTexture;
            g_grcDeviceTextureStages[i].m_pTexture = pTexture;
            if (i == 0) {
                g_imEffect.SetVar(g_imDiffuseTexture, g_bTexturesEnabled ? pTexture : g_pNoneTexture);
            }
        }
    }

    const auto isChanged = [](int state) { return (g_grmShaderFx_flushRequired >> state & 1) != 0; };

    if (isChanged(grcsTextureStages)) {
        g_grcDeviceState[grcsTextureStages] = g_grcState[grcsTextureStages];
        for (int i = g_grcState[grcsTextureStages]; i < 8; ++i) {
            g_pD3DDevice->Unbind(g_pD3DDevice->m_pTextures[i]);
        }
    }
    if (isChanged(grcsReservedAfterDepthWrite) || isChanged(grcsReservedBeforeFillMode)) {
        g_grcDeviceState[grcsReservedAfterDepthWrite] = g_grcState[grcsReservedAfterDepthWrite];
        g_grcDeviceState[grcsReservedBeforeFillMode] = g_grcState[grcsReservedBeforeFillMode];
    }
    if (isChanged(grcsCullMode)) {
        SendState(grcsCullMode, D3DRS_CULLMODE, kCullModes[g_grcState[grcsCullMode]]);
    }
    if (isChanged(grcsColorWrite)) {
        SendState(grcsColorWrite, D3DRS_COLORWRITEENABLE, kColorWriteMasks[g_grcState[grcsColorWrite]]);
    }
    if (isChanged(grcsAlphaBlend)) {
        SendState(grcsAlphaBlend, D3DRS_HIGHPRECISIONBLENDENABLE, g_grcState[grcsAlphaBlend]);
        SendState(grcsAlphaBlend, D3DRS_ALPHABLENDENABLE, g_grcState[grcsAlphaBlend]);
    }
    if (isChanged(grcsAlphaTest)) {
        SendState(grcsAlphaTest, D3DRS_ALPHATESTENABLE, g_grcState[grcsAlphaTest]);
    }
    if (isChanged(grcsBlendSet)) {
        g_pD3DDevice->SetRenderState(D3DRS_BLENDOP, 0);
        const uint32_t blendSet = static_cast<uint32_t>(g_grcState[grcsBlendSet]);
        g_grcDeviceState[grcsBlendSet] = g_grcState[grcsBlendSet];
        if ((blendSet & grcbsCustom) != 0) {
            g_pD3DDevice->SetRenderState(D3DRS_SRCBLEND, blendSet & 0xFFFF & ~grcbsCustom);
            g_pD3DDevice->SetRenderState(D3DRS_DESTBLEND, blendSet >> 16);
        } else if (blendSet < kBlendSetCount) {
            const BlendSet& set = kBlendSets[blendSet];
            g_pD3DDevice->SetRenderState(D3DRS_SRCBLEND, set.m_source);
            g_pD3DDevice->SetRenderState(D3DRS_DESTBLEND, set.m_destination);
            if (set.m_operation != 0) {
                g_pD3DDevice->SetRenderState(D3DRS_BLENDOP, set.m_operation);
            }
        }
    }
    if (isChanged(grcsAlphaFunc)) {
        SendState(grcsAlphaFunc, D3DRS_ALPHAFUNC, kCompareFuncs[g_grcState[grcsAlphaFunc]]);
    }
    if (isChanged(grcsFillMode)) {
        SendState(grcsFillMode, D3DRS_FILLMODE, kFillModes[g_grcState[grcsFillMode]]);
    }
    if (isChanged(grcsAlphaRef)) {
        SendState(grcsAlphaRef, D3DRS_ALPHAREF, g_grcState[grcsAlphaRef]);
    }
    if (isChanged(grcsDepthFunc)) {
        SendState(grcsDepthFunc, D3DRS_ZFUNC,
                  (IsDepthReversed() ? kReversedDepthFuncs : kCompareFuncs)[g_grcState[grcsDepthFunc]]);
    }
    if (isChanged(grcsDepthTest)) {
        SendState(grcsDepthTest, D3DRS_ZENABLE, g_grcState[grcsDepthTest]);
    }
    if (isChanged(grcsDepthWrite)) {
        SendState(grcsDepthWrite, D3DRS_ZWRITEENABLE, g_grcState[grcsDepthWrite]);
    }
    g_grmShaderFx_flushRequired = 0;
    g_grmShaderFx_forceResetFlag = 0;
}

// ── Lights ───────────────────────────────────────────────────────────────────────────────────────

grcLightGroup g_grcLightingGroup;

/** grcLightGroup::Reset @ 0x82154628 | size: 0xB0 — w of the three vectors is not set in the original */
void grcLightGroup::Reset(int /*unused*/) {
    for (int i = 0; i < m_count; ++i) {
        grcLight& light = m_lights[i];
        light.m_direction = {{0.0f, -1.0f, 0.0f, 0.0f}};
        light.m_position = {{0.0f, 0.0f, 0.0f, 0.0f}};
        light.m_color = {{0.0f, 0.0f, 0.0f, 0.0f}};
        light.m_intensity = 1.0f;
        light.m_falloff = 100.0f;
        light.m_isNegative = true;
        light.m_bIsNegative = false;
    }
    m_ambient = {{0.25f, 0.25f, 0.25f, 1.0f}};
}

/** grcLightGroup::operator= @ 0x8213E0A8 | size: 0x68 — the lights are copied by 0x8213E110. */
grcLightGroup& grcLightGroup::operator=(const grcLightGroup& other) {
    for (int i = 0; i < kMaxLights; ++i) {
        m_lights[i] = other.m_lights[i];
    }
    m_ambient = other.m_ambient;
    m_count = other.m_count;
    m_reservedCount = other.m_reservedCount;
    return *this;
}

FXLHANDLE g_grcLightColorVar = 0;            // "Diffuse"
static FXLHANDLE s_lightPositionVar = 0;     // @ 0x825EBAAC
static FXLHANDLE s_lightCountVar = 0;        // @ 0x825EBC30
static FXLHANDLE s_lightTypeVar = 0;         // @ 0x825EBAB0
static FXLHANDLE s_ambientVar = 0;           // @ 0x825EBC34

/**
 * grcState_SetLightingGroup @ 0x82154320 | size: 0x308
 *
 * Every light becomes a colour with the intensity in w, a direction or position with the falloff in
 * w, and a type: 1 = direction, 0 = position. Positions are only used for grclmPoint; the other
 * modes give the shaders the direction of a point light too.
 */
void grcState_SetLightingGroup(const grcLightGroup& group) {
    g_grcLightingGroup = group;

    FXLConstant colors[grcLightGroup::kMaxLights];
    FXLConstant positions[grcLightGroup::kMaxLights];
    float types[grcLightGroup::kMaxLights];
    const int count = group.m_count;
    for (int i = 0; i < count; ++i) {
        const grcLight& light = group.m_lights[i];
        const bool usePosition = g_grcState[grcsLighting] == grclmPoint && light.m_type == grcLight::kPoint;
        colors[i] = light.m_color;
        colors[i].f[3] = light.m_intensity;
        positions[i] = usePosition ? light.m_position : light.m_direction;
        positions[i].f[3] = light.m_falloff;
        types[i] = usePosition ? 0.0f : 1.0f;
        if (light.m_bIsNegative) {
            colors[i].f[0] *= -1.0f;
            colors[i].f[1] *= -1.0f;
            colors[i].f[2] *= -1.0f;
        }
        if (light.m_isNegative) {
            colors[i].f[3] *= -1.0f;
        }
    }

    if (g_grcLightColorVar == 0) {
        g_grcLightColorVar = grcEffect::LookupGlobalVar("Diffuse", true);
        s_lightPositionVar = grcEffect::LookupGlobalVar("Position", true);
        s_lightCountVar = grcEffect::LookupGlobalVar("LightCount", true);
        s_lightTypeVar = grcEffect::LookupGlobalVar("LightType", true);
        s_ambientVar = grcEffect::LookupGlobalVar("Ambient", true);
        if (g_grcLightColorVar == 0) {
            return;
        }
    }
    grcEffect::SetGlobalVar(g_grcLightColorVar, colors, static_cast<uint32_t>(count));
    grcEffect::SetGlobalVar(s_lightPositionVar, positions, static_cast<uint32_t>(count));
    grcEffect::SetGlobalVar(s_lightCountVar, count);
    grcEffect::SetGlobalVar(s_lightTypeVar, types, static_cast<uint32_t>(count));
    grcEffect::SetGlobalVar(s_ambientVar, group.m_ambient);
}
