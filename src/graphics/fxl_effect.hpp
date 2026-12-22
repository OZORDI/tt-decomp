/**
 * fxl_effect.hpp — Compiled shader effect of the Xbox 360 "FXLite" library
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The library itself (0x824455D0-0x82447F00) is Microsoft code and is not rewritten. Its header
 * holds the accessors as inline functions, so the game contains copies of them. The layout below is
 * read from those copies; the member names are ours.
 */
#pragma once

#include <cstdint>

#include "graphics/d3d_device.hpp"

/**
 * Handle of a parameter: bit 0 = it lives in the pool shared by all effects, bits 1-17 = its index
 * among the numeric parameters, bits 18-31 = its index in the parameter table. 0 = no parameter.
 */
typedef uint32_t FXLHANDLE;

/** One register of shader constants. A texture parameter keeps its texture in the first word. */
union alignas(16) FXLConstant {
    float       f[4];
    uint32_t    u[4];
    const void* texture;
};

/** One entry of a parameter table. Elements of an array or a structure follow their container. */
struct FXLParameter {
    enum Type { kFloat = 0, kInt = 1, kBool = 2, kTexture = 3 };
    enum Class { kScalar = 0, kVector = 1, kMatrixRows = 2, kMatrixColumns = 3 };

    uint32_t m_info;       // +0x00  see the accessors
    uint16_t m_unk04;      // +0x04  a quarter of an offset
    uint16_t m_register;   // +0x06  first constant; for a container the number of table entries it spans

    bool     IsContainer() const { return (m_info & 3) != 0; }
    uint32_t GetType() const { return (m_info >> 2) & 3; }
    uint32_t GetClass() const { return (m_info >> 4) & 7; }
    uint32_t GetRows() const { return ((m_info >> 7) & 3) + 1; }
    uint32_t GetColumns() const { return ((m_info >> 9) & 3) + 1; }
    uint32_t GetElementCount() const { return (m_info >> 2) & 0x3FFF; }  // containers only
};

/** The two shaders of a pass. */
struct FXLPassShaders {
    uint32_t           m_unk00[18];       // +0x00
    D3DVertexShader**  m_ppVertexShader;  // +0x48
    D3DPixelShader**   m_ppPixelShader;   // +0x4C
};

/** Render states that a pass sets. */
struct FXLRenderStates {
    alignas(16) uint64_t m_mask[2];  // +0x00  bit n (highest first) = entry n of g_renderStateCache
    uint32_t             m_count;    // +0x10
    RenderStateDefault   m_aStates[1];  // +0x14
};

/** Sampler states that a pass sets. */
struct FXLSamplerStates {
    alignas(16) uint64_t m_mask[16];  // +0x00  32 bits per sampler
    uint32_t             m_count;     // +0x80
    SamplerStateDefault  m_aStates[1];  // +0x84
};

/** One pass of a technique. */
struct FXLPass {
    uint32_t          m_unk00[2];         // +0x00
    FXLPassShaders*   m_pShaders;         // +0x08
    FXLRenderStates*  m_pRenderStates;    // +0x0C
    FXLSamplerStates* m_pSamplerStates;   // +0x10
};

/** One technique of an effect. */
struct FXLTechnique {
    const char* m_pName;       // +0x00
    uint32_t    m_passCount;   // +0x04
    uint32_t    m_unk08;       // +0x08
    FXLPass*    m_aPasses[1];  // +0x0C  one per pass
};

/** Parameters shared by all effects. */
struct FXLEffectPool {
    uint8_t       m_dirtyBits[0x100];  // +0x000  one bit per numeric parameter, highest bit first
    FXLParameter* m_pParameters;       // +0x100
    uint32_t      m_unk104;            // +0x104
    FXLConstant*  m_pConstants;        // +0x108
    uint32_t      m_unk10C[3];         // +0x10C
    uint32_t      m_parameterCount;    // +0x118
    const char*   m_pParameterNames;   // +0x11C  zero-terminated names, one after the other

    /** Marks the parameter as changed and returns its first constant. */
    FXLConstant* Modify(FXLHANDLE handle) {
        const uint32_t index = (handle >> 1) & 0x1FFFF;
        m_dirtyBits[index >> 3] |= 0x80 >> (index & 7);
        return m_pConstants + m_pParameters[handle >> 18].m_register;
    }
};

struct FXLEffect {
    alignas(16) uint8_t m_dirtyBits[0x80];  // +0x000  as in the pool
    alignas(16) uint8_t m_usedBits[0x80];   // +0x080  parameters that the active technique uses
    uint8_t*       m_pPoolDirtyBits;        // +0x100
    uint8_t*       m_pPoolUsedBits;         // +0x104
    FXLParameter*  m_pParameters;           // +0x108
    FXLParameter** m_ppPoolParameters;      // +0x10C
    uint32_t       m_parameterCount;        // +0x110
    uint32_t       m_poolParameterCount;    // +0x114
    uint32_t       m_unk118[2];             // +0x118
    uint32_t       m_dirtyWords;            // +0x120  64-bit words in use in m_dirtyBits
    uint32_t       m_poolDirtyWords;        // +0x124  the same in the pool
    FXLConstant*   m_pConstants;            // +0x128
    FXLConstant**  m_ppPoolConstants;       // +0x12C
    uint32_t       m_unk130[2];             // +0x130
    uint32_t       m_constantBytes;         // +0x138
    uint32_t       m_unk13C;                // +0x13C
    // What the passes have changed since the technique began, highest bit = entry 0 of the defaults:
    alignas(16) uint64_t m_changedRenderStates[8];       // +0x140  only the first two are used
    uint64_t       m_changedSamplerStates[16];           // +0x180  32 bits per sampler
    FXLTechnique** m_ppTechniques;          // +0x200
    FXLTechnique*  m_pTechnique;            // +0x204  the active technique
    FXLHANDLE      m_technique;             // +0x208  its handle
    uint32_t       m_techniqueCount;        // +0x20C
    uint32_t       m_unk210;                // +0x210
    FXLPass*       m_pPass;                 // +0x214  the active pass
    FXLPassShaders* m_pPassShaders;         // +0x218  its m_pShaders
    FXLPass*       m_pPreviousPass;         // +0x21C
    uint32_t       m_unk220[16];            // +0x220
    FXLParameter*  m_pUnk260;               // +0x260  table for handles that carry kUnk260Index
    uint32_t       m_unk264;                // +0x264  0 = no semantics
    uint32_t       m_unk268[7];             // +0x268
    uint16_t*      m_pPoolSemantics;        // +0x284
    const char*    m_pParameterNames;       // +0x288
    uint32_t       m_unk28C;                // +0x28C
    const char**   m_ppPoolParameterNames;  // +0x290
    uint32_t       m_unk294;                // +0x294
    const char**   m_ppNames;               // +0x298
    const char***  m_pppPoolNames;          // +0x29C
    uint32_t       m_unk2A0[5];             // +0x2A0
    uint32_t       m_beginFlags;            // +0x2B4  1 = restore render states, 2 = restore sampler states
    uint32_t       m_unk2B8;                // +0x2B8
    D3DDevice*     m_pDevice;               // +0x2BC

    /** The next BeginPass can then skip what is still set. */
    void EndPass() {
        FXLPass* const pPass = m_pPass;
        m_pPass = nullptr;
        m_pPreviousPass = pPass;
    }

    FXLTechnique* GetTechnique(FXLHANDLE technique) const { return m_ppTechniques[technique >> 18]; }

    /** BeginTechnique: kRestoreStates or 0. The passes start afterwards. */
    void BeginTechnique(FXLHANDLE technique, uint32_t flags) {
        FXLTechnique* const pTechnique = GetTechnique(technique);
        m_beginFlags = flags;
        m_pPreviousPass = nullptr;
        if ((flags & kRestoreStates) != 0) {
            m_changedRenderStates[0] = 0;
            m_changedRenderStates[1] = 0;
            for (uint64_t& states : m_changedSamplerStates) {
                states = 0;
            }
        }
        m_technique = technique;
        m_pTechnique = pTechnique;
    }

    static constexpr uint32_t kRestoreStates = 3;
    static constexpr uint32_t kIndexMask = 0x1FFFF;
    static constexpr uint32_t kUnk260Index = 0x1FFFD;       // value of the index field, see m_pUnk260
    static constexpr FXLHANDLE kTechniqueHandle = 0x3FFFC;  // low bits of every technique handle

    static bool     IsPooled(FXLHANDLE handle) { return (handle & 1) != 0; }
    static uint32_t GetIndex(FXLHANDLE handle) { return (handle >> 1) & kIndexMask; }
    static void     SetDirty(uint8_t* pDirtyBits, uint32_t index) { pDirtyBits[index >> 3] |= 0x80 >> (index & 7); }

    uint8_t* GetDirtyBits(FXLHANDLE handle) { return IsPooled(handle) ? m_pPoolDirtyBits : m_dirtyBits; }
    FXLParameter* GetParameters(FXLHANDLE handle) const {
        return IsPooled(handle) ? *m_ppPoolParameters : m_pParameters;
    }
    FXLParameter* GetParameter(FXLHANDLE handle) const { return GetParameters(handle) + (handle >> 18); }
    FXLConstant* GetConstants(FXLHANDLE handle) const { return IsPooled(handle) ? *m_ppPoolConstants : m_pConstants; }
    FXLConstant* GetConstant(FXLHANDLE handle) const {
        return GetConstants(handle) + GetParameter(handle)->m_register;
    }

    /** Marks the parameter as changed and returns its first constant. */
    FXLConstant* Modify(FXLHANDLE handle) {
        SetDirty(GetDirtyBits(handle), GetIndex(handle));
        return GetConstant(handle);
    }
};

static_assert(sizeof(FXLParameter) == 8, "FXLParameter size");

/** What FXLEffect_GetParameterDesc reports. */
struct FXLPARAMETER_DESC {
    const char* m_pName;            // +0x00
    uint32_t    m_container;        // +0x04  0 = a plain value
    uint32_t    m_type;             // +0x08  FXLParameter::Type, or kContainer
    uint32_t    m_class;            // +0x0C  FXLParameter::Class, or 9 for a container
    uint32_t    m_rows;             // +0x10
    uint32_t    m_columns;          // +0x14
    uint32_t    m_elementCount;     // +0x18
    uint32_t    m_unk1C;            // +0x1C
    uint32_t    m_flags;            // +0x20  bit 0 = in the pool
    uint32_t    m_unk24;            // +0x24

    static constexpr uint32_t kContainer = 5;
};

// Copies of the library's inline functions. The pool is the first argument where there is no effect.
FXLHANDLE FXLEffect_GetParameterHandle(const FXLEffect* pEffect, const char* pName);        // @ 0x82158F78
FXLHANDLE FXLEffectPool_GetParameterHandle(const FXLEffectPool* pPool, const char* pName);  // @ 0x82159340
void FXLEffect_GetVector(const FXLEffect* pEffect, FXLHANDLE handle, float* pOut);          // @ 0x82159480
void FXLEffect_SetVectorArray(FXLEffect* pEffect, FXLHANDLE handle, const FXLConstant* pVectors,
                              uint32_t count);                                              // @ 0x82159558
void FXLEffect_SetMatrix(FXLEffect* pEffect, FXLHANDLE handle, const FXLConstant* pRows);   // @ 0x82159660
void FXLEffect_GetMatrix(const FXLEffect* pEffect, FXLHANDLE handle, FXLConstant* pRows);   // @ 0x82159780
void FXLEffectPool_SetFloatArray(FXLEffectPool* pPool, FXLHANDLE handle, const float* pValues,
                                 uint32_t count);                                           // @ 0x82159908
void FXLEffectPool_SetMatrixArray(FXLEffectPool* pPool, FXLHANDLE handle, const FXLConstant* pRows,
                                  uint32_t count);                                          // @ 0x82159AA0
void FXLEffect_GetParameterDesc(const FXLEffect* pEffect, FXLHANDLE handle, FXLPARAMETER_DESC* pDesc);  // @ 0x82159BC8
void FXLEffect_EndTechnique(FXLEffect* pEffect);                                            // @ 0x82159CF0
void FXLEffect_Commit(FXLEffect* pEffect);                                                  // @ 0x82159E70
void FXLEffect_BeginPass(FXLEffect* pEffect, FXLPass* pPass);                               // @ 0x82158C48

// Library functions, not rewritten.
extern "C" {
void    FXLEffect_FlushConstants(FXLEffect* pEffect);                                       // @ 0x82446370
int32_t FXLEffect_Release(FXLEffect* pEffect);                                              // @ 0x82445BF8
int32_t FXLEffect_Clone(const FXLEffect* pEffect, FXLEffect** ppClone);                     // @ 0x82445D00
int32_t FXLCreateEffect(void* pDevice, const void* pData, FXLEffectPool* pPool, FXLEffect** ppEffect);  // @ 0x82445778
}
