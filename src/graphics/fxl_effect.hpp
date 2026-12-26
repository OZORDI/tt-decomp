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
    enum Type { kFloat = 0, kInt = 1, kBool = 2, kTexture = 3, kText = 3 /* of an annotation */ };
    enum Class { kScalar = 0, kVector = 1, kMatrixRows = 2, kMatrixColumns = 3 };

    uint32_t m_info;       // +0x00  see the accessors
    uint16_t m_reservedInWords;  // +0x04  only passed on, times 4; purpose unknown, an offset or a size
    uint16_t m_register;   // +0x06  first constant; for a container the number of table entries it spans

    bool     IsContainer() const { return (m_info & 3) != 0; }
    uint32_t GetType() const { return (m_info >> 2) & 3; }
    uint32_t GetClass() const { return (m_info >> 4) & 7; }
    uint32_t GetRows() const { return ((m_info >> 7) & 3) + 1; }
    uint32_t GetColumns() const { return ((m_info >> 9) & 3) + 1; }
    uint32_t GetAnnotationCount() const { return m_info >> 21; }
    uint32_t GetElementCount() const { return (m_info >> 2) & 0x3FFF; }  // containers only
};

/** The two shaders of a pass. */
struct FXLPassShaders {
    /** Addresses of tables for the library; offsets in the file. Two of them have a bit for each parameter. */
    uint32_t           m_tableAddresses[18];  // +0x00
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
    uint32_t          m_reservedAddress;  // +0x00  relocated like the pointers below, not read; purpose unknown
    uint32_t          m_annotationCount;  // +0x04
    FXLPassShaders*   m_pShaders;         // +0x08
    FXLRenderStates*  m_pRenderStates;    // +0x0C
    FXLSamplerStates* m_pSamplerStates;   // +0x10
};

/** One technique of an effect. */
struct FXLTechnique {
    const char* m_pName;       // +0x00
    uint32_t    m_passCount;   // +0x04
    uint32_t    m_annotationCount;  // +0x08
    FXLPass*    m_aPasses[1];  // +0x0C  one per pass
};

/** Parameters shared by all effects. */
struct FXLEffectPool {
    uint8_t       m_dirtyBits[0x80];   // +0x000  one bit per numeric parameter, highest bit first
    uint8_t       m_usedBits[0x80];    // +0x080  parameters that are sent to the device
    FXLParameter* m_pParameters;       // +0x100
    uint32_t      m_entryCount;        // +0x104  of m_pParameters, 8 bytes each
    FXLConstant*  m_pConstants;        // +0x108
    uint32_t      m_leafParameterCount;  // +0x10C  entries that are no containers; each has a bit in m_dirtyBits
    uint32_t      m_constantBytes;     // +0x110
    uint32_t      m_dirtyWords;        // +0x114  64-bit words in use in m_dirtyBits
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
    uint32_t       m_entryCount;            // +0x118  of m_ppNames and m_pParameters
    uint32_t       m_poolEntryCount;        // +0x11C  the same in the pool
    uint32_t       m_dirtyWords;            // +0x120  64-bit words in use in m_dirtyBits
    uint32_t       m_poolDirtyWords;        // +0x124  the same in the pool
    FXLConstant*   m_pConstants;            // +0x128
    FXLConstant**  m_ppPoolConstants;       // +0x12C
    uint32_t       m_leafParameterCount;      // +0x130  as in the pool
    uint32_t       m_poolLeafParameterCount;  // +0x134
    uint32_t       m_constantBytes;         // +0x138
    uint32_t       m_poolConstantBytes;     // +0x13C
    // What the passes have changed since the technique began, highest bit = entry 0 of the defaults:
    alignas(16) uint64_t m_changedRenderStates[8];       // +0x140  only the first two are used
    uint64_t       m_changedSamplerStates[16];           // +0x180  32 bits per sampler
    FXLTechnique** m_ppTechniques;          // +0x200
    FXLTechnique*  m_pTechnique;            // +0x204  the active technique
    FXLHANDLE      m_technique;             // +0x208  its handle
    uint32_t       m_techniqueCount;        // +0x20C
    FXLPass*       m_pPasses;               // +0x210  of all techniques
    FXLPass*       m_pPass;                 // +0x214  the active pass
    FXLPassShaders* m_pPassShaders;         // +0x218  its m_pShaders
    FXLPass*       m_pPreviousPass;         // +0x21C
    uint32_t       m_passCount;             // +0x220  entries of m_pPasses
    // Addresses and counts for the library, which walks through these tables when it relocates and copies an effect.
    uint32_t       m_passShadersAddress;    // +0x224  the FXLPassShaders of all passes, each followed by its data
    uint32_t       m_passShadersCount;      // +0x228
    uint32_t       m_passShadersBytes;      // +0x22C
    uint32_t       m_vertexShadersAddress;  // +0x230  reference counted objects
    uint32_t       m_vertexShaderCount;     // +0x234  the first entry is not a shader
    uint32_t       m_reservedAfterVertexShaders;  // +0x238
    uint32_t       m_pixelShadersAddress;   // +0x23C
    uint32_t       m_pixelShaderCount;      // +0x240  as above
    uint32_t       m_reservedAfterPixelShaders;   // +0x244
    uint32_t       m_reservedAddress;       // +0x248  only relocated, purpose unknown
    uint32_t       m_reservedAfterAddress[2];     // +0x24C
    uint32_t       m_secondReservedAddress;  // +0x254  only relocated, purpose unknown
    uint32_t       m_reservedAfterSecondAddress[2];  // +0x258
    // Annotations are additional values in the effect file, for the program and for editors. Each object has
    // a run of entries in one table, given by the first one and the count.
    FXLParameter*  m_pAnnotations;            // +0x260
    uint32_t       m_annotationCount;         // +0x264  of everything
    uint32_t       m_ownAnnotationCount;      // +0x268  of the effect itself; they are the first ones
    const char*    m_pAnnotationTexts;        // +0x26C
    uint32_t       m_reservedAfterAnnotationTexts;  // +0x270  not used, purpose unknown
    uint16_t*      m_pTechniqueAnnotations;   // +0x274  first annotation of each technique
    uint16_t*      m_pPassAnnotations;        // +0x278
    uint16_t*      m_pParameterAnnotations;   // +0x27C
    uint16_t*      m_pPoolAnnotations;        // +0x280
    uint16_t*      m_pPoolAnnotationCounts;   // +0x284
    const char*    m_pParameterNames;       // +0x288
    uint32_t       m_reservedAfterParameterNames;  // +0x28C  not used, purpose unknown
    const char**   m_ppPoolParameterNames;  // +0x290
    uint32_t       m_poolParameterNameBytes;  // +0x294
    const char**   m_ppNames;               // +0x298
    const char***  m_pppPoolNames;          // +0x29C
    const char**   m_ppAnnotationNames;     // +0x2A0
    uint32_t       m_reservedAddressAfterNames;  // +0x2A4  only relocated, purpose unknown
    FXLHANDLE*     m_pTopParameters;        // +0x2A8  parameters that are not a part of another one
    uint32_t       m_topParameterCount;     // +0x2AC
    uint32_t       m_reservedAfterTopParameters;  // +0x2B0  not used, purpose unknown
    uint32_t       m_beginFlags;            // +0x2B4  1 = restore render states, 2 = restore sampler states
    FXLEffectPool* m_pEffectPool;           // +0x2B8  counted; null without a pool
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
    static constexpr uint32_t kAnnotationIndex = 0x1FFFD;   // index field of an annotation's handle
    static constexpr FXLHANDLE kTypeMask = 0x3FFFE;         // the handles below have these bits
    static constexpr FXLHANDLE kAnnotationHandle = 0x3FFFA;
    static constexpr FXLHANDLE kTechniqueHandle = 0x3FFFC;
    static constexpr FXLHANDLE kPassHandle = 0x3FFFE;

    static bool     IsPooled(FXLHANDLE handle) { return (handle & 1) != 0; }
    static uint32_t GetIndex(FXLHANDLE handle) { return (handle >> 1) & kIndexMask; }
    static void     SetDirty(uint8_t* pDirtyBits, uint32_t index) { pDirtyBits[index >> 3] |= 0x80 >> (index & 7); }

    uint8_t* GetDirtyBits(FXLHANDLE handle) { return IsPooled(handle) ? m_pPoolDirtyBits : m_dirtyBits; }
    FXLParameter* GetParameters(FXLHANDLE handle) const {
        return IsPooled(handle) ? *m_ppPoolParameters : m_pParameters;
    }
    FXLParameter* GetParameter(FXLHANDLE handle) const { return GetParameters(handle) + (handle >> 18); }
    const char* GetAnnotationText(FXLHANDLE annotation) const {
        return m_pAnnotationTexts + 4 * m_pAnnotations[annotation >> 18].m_register;
    }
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
    uint32_t    m_annotationCount;  // +0x1C
    uint32_t    m_flags;            // +0x20  bit 0 = in the pool
    uint32_t    m_reservedInBytes;  // +0x24  see FXLParameter::m_reservedInWords; nothing reads it

    static constexpr uint32_t kContainer = 5;
};

// Copies of the library's inline functions. The pool is the first argument where there is no effect.
FXLHANDLE FXLEffect_GetParameterHandle(const FXLEffect* pEffect, const char* pName);        // @ 0x82158F78
FXLHANDLE FXLEffectPool_GetParameterHandle(const FXLEffectPool* pPool, const char* pName);  // @ 0x82159340
/** Annotation of a parameter, technique or pass, or of the effect (0). Returns 0 if there is none with this name. */
FXLHANDLE FXLEffect_GetAnnotation(const FXLEffect* pEffect, FXLHANDLE owner, const char* pName);  // @ 0x821590F8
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
/** Sets whether FXLEffect_Commit sends a parameter with the active technique. The name is not the original one.
 *  @ 0x8243E980 */
void FXLEffect_SetParameterUsed(FXLEffect* pEffect, FXLHANDLE handle, bool isUsed);
void FXLEffectPool_SetParameterUsed(FXLEffectPool* pPool, FXLHANDLE handle, bool isUsed);    // @ 0x8243E9F8
void FXLEffect_BeginPass(FXLEffect* pEffect, FXLPass* pPass);                               // @ 0x82158C48

// Library functions, not rewritten.
extern "C" {
void    FXLEffect_FlushConstants(FXLEffect* pEffect);                                       // @ 0x82446370
/** Reads an annotation as its own type: int32_t, float or a text. */
void    FXLEffect_GetScalar(const FXLEffect* pEffect, FXLHANDLE handle, void* pOut);        // @ 0x82446330
int32_t FXLEffect_Release(FXLEffect* pEffect);                                              // @ 0x82445BF8
int32_t FXLEffect_Clone(const FXLEffect* pEffect, FXLEffect** ppClone);                     // @ 0x82445D00
int32_t FXLCreateEffect(void* pDevice, const void* pData, FXLEffectPool* pPool, FXLEffect** ppEffect);  // @ 0x82445778
}

// @ 0x825B1F70  one state block serves the pool of all effects; 0 once there is a second pool
extern uint32_t g_isPoolStateShared;
