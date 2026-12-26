/**
 * fxl_effect.cpp — Copies of the FXLite library's inline functions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/fxl_effect.hpp"
#include "graphics/d3d_device.hpp"

#include <cstring>

uint32_t g_isPoolStateShared = 1u;  // @ 0x825B1F70

SamplerStateDefault g_samplerStateCache[20] = {  // @ 0x825B2248
    {0, 0x0, 0}, {0, 0x4, 0}, {0, 0x8, 0}, {0, 0xC, 0}, {0, 0x10, 0}, {0, 0x14, 0}, {0, 0x18, 2}, {0, 0x1C, 0},
    {0, 0x20, 0}, {0, 0x24, 1}, {0, 0x28, 0}, {0, 0x2C, 0}, {0, 0x30, 0}, {0, 0x34, 13}, {0, 0x38, 0}, {0, 0x3C, 0},
    {0, 0x40, 0}, {0, 0x44, 0}, {0, 0x48, 0}, {0, 0x4C, 1},
};

RenderStateDefault g_renderStateCache[87] = {  // @ 0x825B1F90
    {0x28, 1}, {0x34, 0}, {0x30, 1}, {0x60, 0}, {0x48, 1}, {0x4C, 0},
    {0x38, 6}, {0x2C, 3}, {0x64, 0}, {0x68, 7}, {0x3C, 0}, {0x6C, 0},
    {0x74, 0}, {0x78, 0}, {0x7C, 0}, {0x80, 7}, {0x84, 0}, {0x88, 0xFFFFFFFF},
    {0x8C, 0xFFFFFFFF}, {0xF4, 0}, {0xF8, 0}, {0xFC, 0}, {0x100, 0}, {0x104, 0},
    {0x108, 0}, {0x10C, 0}, {0x110, 0}, {0xAC, 0}, {0xB0, 0x3F800000}, {0xB4, 0x3F800000},
    {0xB8, 0}, {0xC0, 1}, {0xC4, 0xFFFFFFFF}, {0xBC, 0x42800000}, {0xD4, 0xF}, {0x50, 0},
    {0xC8, 0}, {0xCC, 0}, {0xEC, 0x3F800000}, {0xF0, 0x3F800000}, {0x70, 0}, {0x90, 0},
    {0x94, 0}, {0x98, 0}, {0x9C, 7}, {0xA0, 0}, {0xA4, 0xFFFFFFFF}, {0xA8, 0xFFFFFFFF},
    {0xD8, 0xF}, {0xDC, 0xF}, {0xE0, 0xF}, {0x44, 0xFFFFFFFF}, {0xE4, 0}, {0xD0, 0},
    {0x114, 0}, {0x118, 0}, {0x11C, 0}, {0x120, 0}, {0x124, 0}, {0x128, 0},
    {0x12C, 0}, {0x130, 0}, {0x40, 0}, {0x54, 1}, {0x58, 0}, {0x5C, 0},
    {0x134, 1}, {0x138, 0}, {0x13C, 0}, {0x140, 0}, {0x144, 0}, {0x148, 0},
    {0xE8, 1}, {0x14C, 0}, {0x150, 0xFFFF}, {0x154, 0}, {0x158, 0x87}, {0x15C, 0x40000000},
    {0x160, 0x40000000}, {0x164, 0x3F800000}, {0x168, 0x3F800000}, {0x16C, 0}, {0x170, 0}, {0x174, 0},
    {0x178, 0}, {0x17C, 0}, {0x180, 0},
};

extern "C" {
void D3DVertexShader_Release(D3DVertexShader* pShader);                                    // @ 0x82356DA8
void D3DPixelShader_Release(D3DPixelShader* pShader);                                      // @ 0x82356CF0
}

/**
 * Finds a name in a list of zero-terminated names and returns the parameter's handle without the
 * pool bit, or 0. The first table entry is a container that holds all parameters.
 */
static FXLHANDLE FindParameter(const FXLParameter* pParameters, const char* pNames, uint32_t count,
                               const char* pName) {
    for (uint32_t position = 0; position < count; ++position) {
        if (strcmp(pNames, pName) != 0) {
            pNames += strlen(pNames) + 1;
            continue;
        }

        const FXLParameter* pFirst = pParameters + 1;
        const FXLParameter* pFound = pFirst;
        for (uint32_t i = 0; i < position; ++i) {
            pFound += pFound->IsContainer() ? pFound->m_register : 1;
        }

        uint32_t index = 0;
        for (const FXLParameter* p = pFirst; p < pFound; ++p) {
            if (!p->IsContainer()) {
                ++index;
            }
        }
        const uint32_t entry = static_cast<uint32_t>(pFound - pParameters);
        return (entry << 17 | index) << 1;
    }
    return 0;
}

/** FXLEffect_GetParameterHandle @ 0x82158F78 | size: 0x17C — own parameters first, then the pool's. */
FXLHANDLE FXLEffect_GetParameterHandle(const FXLEffect* pEffect, const char* pName) {
    const FXLHANDLE own =
        FindParameter(pEffect->m_pParameters, pEffect->m_pParameterNames, pEffect->m_parameterCount, pName);
    if (own != 0) {
        return own;
    }
    const FXLHANDLE pooled = FindParameter(*pEffect->m_ppPoolParameters, *pEffect->m_ppPoolParameterNames,
                                           pEffect->m_poolParameterCount, pName);
    return pooled != 0 ? pooled | 1 : 0;
}

/** FXLEffectPool_GetParameterHandle @ 0x82159340 | size: 0x13C */
FXLHANDLE FXLEffectPool_GetParameterHandle(const FXLEffectPool* pPool, const char* pName) {
    const FXLHANDLE handle =
        FindParameter(pPool->m_pParameters, pPool->m_pParameterNames, pPool->m_parameterCount, pName);
    return handle != 0 ? handle | 1 : 0;
}

/** FXLEffect_GetVector @ 0x82159480 | size: 0xD8 — copies as many floats as the parameter has columns. */
void FXLEffect_GetVector(const FXLEffect* pEffect, FXLHANDLE handle, float* pOut) {
    const FXLConstant value = *pEffect->GetConstant(handle);
    const uint32_t columns = pEffect->GetParameter(handle)->GetColumns();
    for (uint32_t i = 0; i < columns; ++i) {
        pOut[i] = value.f[i];
    }
}

/** Number of elements to set: `count`, or all of them when it is 0. */
static uint32_t GetSetCount(const FXLParameter* pArray, uint32_t count) {
    return count != 0 ? count : pArray->GetElementCount();
}

/** FXLEffect_SetVectorArray @ 0x82159558 | size: 0x108 */
void FXLEffect_SetVectorArray(FXLEffect* pEffect, FXLHANDLE handle, const FXLConstant* pVectors, uint32_t count) {
    const FXLParameter* pArray = pEffect->GetParameter(handle);
    FXLConstant* pConstants = pEffect->GetConstants(handle);
    uint8_t* pDirtyBits = pEffect->GetDirtyBits(handle);
    const uint32_t first = FXLEffect::GetIndex(handle);
    count = GetSetCount(pArray, count);
    for (uint32_t i = 0; i < count; ++i) {
        const FXLConstant value = pVectors[i];
        FXLEffect::SetDirty(pDirtyBits, first + i);
        pConstants[pArray[1 + i].m_register] = value;
    }
}

/** Turns the rows of a matrix into the registers of a parameter, or back. The classes above the last matrix are transposed too. */
static void ConvertMatrix(const FXLParameter* pParameter, const FXLConstant* pIn, FXLConstant* pOut) {
    const FXLConstant rows[4] = {pIn[0], pIn[1], pIn[2], pIn[3]};
    const bool transpose = pParameter->GetClass() >= FXLParameter::kMatrixColumns;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            pOut[row].u[column] = transpose ? rows[column].u[row] : rows[row].u[column];
        }
    }
}

/** FXLEffect_SetMatrix @ 0x82159660 | size: 0x11C */
void FXLEffect_SetMatrix(FXLEffect* pEffect, FXLHANDLE handle, const FXLConstant* pRows) {
    ConvertMatrix(pEffect->GetParameter(handle), pRows, pEffect->Modify(handle));
}

/** FXLEffect_GetMatrix @ 0x82159780 | size: 0x184 */
void FXLEffect_GetMatrix(const FXLEffect* pEffect, FXLHANDLE handle, FXLConstant* pRows) {
    ConvertMatrix(pEffect->GetParameter(handle), pEffect->GetConstant(handle), pRows);
}

/** FXLEffectPool_SetFloatArray @ 0x82159908 | size: 0x194 — sets the first component of each constant. */
void FXLEffectPool_SetFloatArray(FXLEffectPool* pPool, FXLHANDLE handle, const float* pValues, uint32_t count) {
    const FXLParameter* pArray = pPool->m_pParameters + (handle >> 18);
    const uint32_t first = FXLEffect::GetIndex(handle);
    count = GetSetCount(pArray, count);
    for (uint32_t i = 0; i < count; ++i) {
        FXLEffect::SetDirty(pPool->m_dirtyBits, first + i);
        pPool->m_pConstants[pArray[1 + i].m_register].f[0] = pValues[i];
    }
}

/** FXLEffectPool_SetMatrixArray @ 0x82159AA0 | size: 0x124 */
void FXLEffectPool_SetMatrixArray(FXLEffectPool* pPool, FXLHANDLE handle, const FXLConstant* pRows,
                                  uint32_t count) {
    const FXLParameter* pArray = pPool->m_pParameters + (handle >> 18);
    const uint32_t first = FXLEffect::GetIndex(handle);
    count = GetSetCount(pArray, count);
    for (uint32_t i = 0; i < count; ++i) {
        const FXLParameter* pElement = &pArray[1 + i];
        FXLEffect::SetDirty(pPool->m_dirtyBits, first + i);
        ConvertMatrix(pElement, pRows + 4 * i, pPool->m_pConstants + pElement->m_register);
    }
}

/** FXLEffect_GetParameterDesc @ 0x82159BC8 | size: 0x128 */
void FXLEffect_GetParameterDesc(const FXLEffect* pEffect, FXLHANDLE handle, FXLPARAMETER_DESC* pDesc) {
    const uint32_t entry = handle >> 18;
    const uint32_t pooled = handle & 1;
    const FXLParameter* pParameter = pEffect->GetParameter(handle);
    const uint32_t info = pParameter->m_info;

    pDesc->m_pName = (pooled ? *pEffect->m_pppPoolNames : pEffect->m_ppNames)[entry];
    pDesc->m_reservedInBytes = pParameter->m_reservedInWords * 4u;
    pDesc->m_container = info & 3;
    pDesc->m_flags = (info >> 16 | pooled) & 0x1F;
    if (!pParameter->IsContainer()) {
        const uint32_t type = pParameter->GetType();
        pDesc->m_type = type;
        pDesc->m_class = pParameter->GetClass() + (type == FXLParameter::kTexture ? 4 : 0);
        pDesc->m_rows = pParameter->GetRows();
        pDesc->m_columns = pParameter->GetColumns();
        pDesc->m_elementCount = 0;
    } else {
        pDesc->m_type = FXLPARAMETER_DESC::kContainer;
        pDesc->m_class = 9;
        pDesc->m_rows = 1;
        pDesc->m_columns = 1;
        pDesc->m_elementCount = pParameter->GetElementCount();
    }

    if (pEffect->m_annotationCount == 0) {
        pDesc->m_annotationCount = 0;
    } else {
        pDesc->m_annotationCount = pooled ? pEffect->m_pPoolAnnotationCounts[entry] : pParameter->GetAnnotationCount();
    }
}

/** FXLEffect_GetAnnotation @ 0x821590F8 | size: 0x248 */
FXLHANDLE FXLEffect_GetAnnotation(const FXLEffect* pEffect, FXLHANDLE owner, const char* pName) {
    uint32_t count;
    uint32_t first = 0;
    const uint32_t entry = owner >> 18;
    if (owner == 0) {
        count = pEffect->m_ownAnnotationCount;
    } else if ((owner & FXLEffect::kTypeMask) == FXLEffect::kTechniqueHandle) {
        count = pEffect->m_ppTechniques[entry]->m_annotationCount;
        first = pEffect->m_pTechniqueAnnotations[entry];
    } else if ((owner & FXLEffect::kTypeMask) == FXLEffect::kPassHandle) {
        count = pEffect->m_pPasses[entry].m_annotationCount;
        first = pEffect->m_pPassAnnotations[entry];
    } else if (!FXLEffect::IsPooled(owner)) {
        count = pEffect->m_pParameters[entry].GetAnnotationCount();
        first = pEffect->m_pParameterAnnotations[entry];
    } else {
        count = pEffect->m_annotationCount != 0 ? pEffect->m_pPoolAnnotationCounts[entry] : 0;
        first = pEffect->m_pPoolAnnotations[entry];
    }

    uint32_t index = first;
    for (uint32_t i = 0; i < count; ++i) {
        if (strcmp(pEffect->m_ppAnnotationNames[index], pName) == 0) {
            return index << 18 | FXLEffect::kAnnotationHandle;
        }
        const FXLParameter& annotation = pEffect->m_pAnnotations[index];
        index += annotation.IsContainer() ? annotation.m_register : 1;
    }
    return 0;
}

/**
 * FXLEffect_EndTechnique @ 0x82159CF0 | size: 0x180
 *
 * Gives the states that the passes changed their default values again.
 */
void FXLEffect_EndTechnique(FXLEffect* pEffect) {
    if ((pEffect->m_beginFlags & 3) != 0) {
        D3DDevice* pDevice = pEffect->m_pDevice;
        if ((pEffect->m_beginFlags & 1) != 0) {
            for (uint32_t entry = 0; entry < 128; ++entry) {
                if ((pEffect->m_changedRenderStates[entry / 64] << (entry % 64)) >> 63 != 0) {
                    pDevice->SetRenderState(g_renderStateCache[entry].m_state, g_renderStateCache[entry].m_value);
                }
            }
        }
        if ((pEffect->m_beginFlags & 2) != 0) {
            for (uint32_t bit = 0; bit < 32 * 32; ++bit) {
                if ((pEffect->m_changedSamplerStates[bit / 64] << (bit % 64)) >> 63 != 0) {
                    const SamplerStateDefault& state = g_samplerStateCache[bit % 32];
                    pDevice->SetSamplerState(bit / 32, state.m_state, state.m_value);
                }
            }
        }
    }
    pEffect->m_pTechnique = nullptr;
    pEffect->m_technique = 0;
}

/**
 * FXLEffect_BeginPass @ 0x82158C48 | size: 0x330
 *
 * Sets the shaders and states of a pass. If the shaders are not the ones of the pass before, all
 * parameters count as changed.
 */
void FXLEffect_BeginPass(FXLEffect* pEffect, FXLPass* pPass) {
    FXLPassShaders* const pShaders = pPass->m_pShaders;
    const FXLRenderStates* const pRenderStates = pPass->m_pRenderStates;
    const FXLSamplerStates* const pSamplerStates = pPass->m_pSamplerStates;

    if (pEffect->m_pPreviousPass == nullptr ||
        (pShaders != nullptr && pShaders != pEffect->m_pPreviousPass->m_pShaders)) {
        // The words are set in pairs, so their number is rounded up.
        memset(pEffect->m_dirtyBits, 0, sizeof(pEffect->m_dirtyBits));
        memset(pEffect->m_dirtyBits, 0xFF, (pEffect->m_dirtyWords + 1) / 2 * 16);
        if (g_isPoolStateShared == 0 || pEffect->m_pEffectPool == nullptr) {
            memset(pEffect->m_pPoolDirtyBits, 0, 0x80);
            memset(pEffect->m_pPoolDirtyBits, 0xFF, (pEffect->m_poolDirtyWords + 1) / 2 * 16);
        }
    }

    D3DDevice* const pDevice = pEffect->m_pDevice;
    D3DVertexShader* const pOldVertexShader = pDevice->m_pVertexShader;
    if (pOldVertexShader != nullptr) {
        ++pOldVertexShader->m_refCount;
    }
    D3DVertexShader* const pVertexShader = *pShaders->m_ppVertexShader;
    if (pVertexShader != pOldVertexShader) {
        if (pVertexShader != nullptr) {
            ++pVertexShader->m_refCount;
        }
        if (pDevice->m_pVertexShader != nullptr) {
            D3DVertexShader_Release(pDevice->m_pVertexShader);
        }
        pDevice->m_pVertexShader = pVertexShader;
        D3DDevice_SetVertexShader(pDevice, pVertexShader);
    }

    D3DPixelShader* const pOldPixelShader = pDevice->m_pPixelShader;
    if (pOldPixelShader != nullptr) {
        ++pOldPixelShader->m_refCount;
    }
    if (*pShaders->m_ppPixelShader != pOldPixelShader) {
        D3DDevice_SetPixelShader(pDevice, *pShaders->m_ppPixelShader);
    }
    if (pOldVertexShader != nullptr) {
        D3DVertexShader_Release(pOldVertexShader);
    }
    if (pOldPixelShader != nullptr) {
        D3DPixelShader_Release(pOldPixelShader);
    }

    for (uint32_t i = 0; i < pRenderStates->m_count; ++i) {
        pDevice->SetRenderState(pRenderStates->m_aStates[i].m_state, pRenderStates->m_aStates[i].m_value);
    }
    for (uint32_t i = 0; i < pSamplerStates->m_count; ++i) {
        const SamplerStateDefault& state = pSamplerStates->m_aStates[i];
        pDevice->SetSamplerState(state.m_sampler, state.m_state, state.m_value);
    }

    if ((pEffect->m_beginFlags & FXLEffect::kRestoreStates) != 0) {
        for (int i = 0; i < 2; ++i) {
            pEffect->m_changedRenderStates[i] |= pRenderStates->m_mask[i];
        }
        for (int i = 0; i < 16; ++i) {
            pEffect->m_changedSamplerStates[i] |= pSamplerStates->m_mask[i];
        }
    }
    pEffect->m_pPass = pPass;
    pEffect->m_pPassShaders = pShaders;
}

/** FXLEffect_Commit @ 0x82159E70 | size: 0x118 — sends the changed parameters that the technique uses. */
void FXLEffect_Commit(FXLEffect* pEffect) {
    // Four 64-bit words at a time, so their number is rounded up.
    const uint32_t bytes = (pEffect->m_dirtyWords + 3) / 4 * 32;
    for (uint32_t i = 0; i < bytes; ++i) {
        pEffect->m_dirtyBits[i] &= pEffect->m_usedBits[i];
    }
    const uint32_t poolBytes = (pEffect->m_poolDirtyWords + 3) / 4 * 32;
    for (uint32_t i = 0; i < poolBytes; ++i) {
        pEffect->m_pPoolDirtyBits[i] &= pEffect->m_pPoolUsedBits[i];
    }
    FXLEffect_FlushConstants(pEffect);
}

/**
 * 0x8243E898 | size: 0xE8 — for all numeric parameters in a table entry. `index` is the number of
 * the first one, and then that of the parameter behind them.
 */
static void SetEntryUsed(const FXLParameter* pEntry, uint8_t* pUsedBits, uint32_t& index, uint32_t isUsed) {
    constexpr uint32_t kArray = 2;    // the other containers are structures
    const FXLParameter* pElement = pEntry;
    uint32_t count = 1;
    if ((pEntry->m_info & 3) == kArray) {
        count = pEntry->GetElementCount();
        ++pElement;
    }
    if (!pElement->IsContainer()) {
        for (const uint32_t end = index + count; index < end; ++index) {
            const uint8_t bit = 0x80 >> (index & 7);
            uint8_t& bits = pUsedBits[index >> 3];
            bits = isUsed != 0 ? bits | bit : bits & ~bit;
        }
        return;
    }
    if (pElement == pEntry) {
        count = pEntry->GetElementCount();
        ++pElement;
    }
    for (; count != 0; --count) {
        SetEntryUsed(pElement, pUsedBits, index, isUsed);
        pElement += pElement->m_register;
    }
}

/** FXLEffect_SetParameterUsed @ 0x8243E980 | size: 0x74 */
void FXLEffect_SetParameterUsed(FXLEffect* pEffect, FXLHANDLE handle, bool isUsed) {
    uint32_t index = FXLEffect::GetIndex(handle);
    SetEntryUsed(pEffect->GetParameter(handle), FXLEffect::IsPooled(handle) ? pEffect->m_pPoolUsedBits : pEffect->m_usedBits,
                 index, isUsed);
}

/** FXLEffectPool_SetParameterUsed @ 0x8243E9F8 | size: 0x48 */
void FXLEffectPool_SetParameterUsed(FXLEffectPool* pPool, FXLHANDLE handle, bool isUsed) {
    uint32_t index = FXLEffect::GetIndex(handle);
    SetEntryUsed(&pPool->m_pParameters[handle >> 18], pPool->m_usedBits, index, isUsed);
}
