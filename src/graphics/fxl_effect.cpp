/**
 * fxl_effect.cpp — Copies of the FXLite library's inline functions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/fxl_effect.hpp"

#include <cstring>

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

/** Turns the rows of a matrix into the registers of a parameter, or back. */
static void ConvertMatrix(const FXLParameter* pParameter, const FXLConstant* pIn, FXLConstant* pOut) {
    const FXLConstant rows[4] = {pIn[0], pIn[1], pIn[2], pIn[3]};
    const bool transpose = pParameter->GetClass() == FXLParameter::kMatrixColumns;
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
    pDesc->m_unk24 = pParameter->m_unk04 * 4u;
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

    if (pEffect->m_unk264 == 0) {
        pDesc->m_unk1C = 0;
    } else {
        pDesc->m_unk1C = pooled ? pEffect->m_pPoolSemantics[entry] : info >> 21;
    }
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
