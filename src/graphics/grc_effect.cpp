/**
 * grc_effect.cpp — Compiled shader effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_effect.hpp"
#include "graphics/grc_state.hpp"

#include <cstdio>
#include <cstring>

#include "graphics/grc_texture.hpp"
#include "rage/fiStreamBuf.h"

extern "C" void  rage_free(void* memory);                                       // @ 0x820C00C0
extern "C" void  nop_8240E6D0(const char* format, ...);                         // @ 0x8240E6D0  debug log, empty in this build
extern "C" void  datString_Set(void* pStringValue, const char* pText);          // @ 0x820CEC58
extern "C" void* fiStream_Open(const char* path, int isReadOnly);               // @ 0x822E3518
extern "C" void* fiDevice_GetDevice(const char* path, int isReadOnly);          // @ 0x822E12A0

namespace rage {
void* UnregisterSingleton(const void* text);                                    // @ 0x820C29E0  copy of a string, null for null
}

struct fiAssetManager;
extern fiAssetManager g_assetManager;                                           // @ 0x825D0080
/** Writes the path of name.extension below one of the roots. */
void fiAssetManager_BuildPath(fiAssetManager* manager, char* path, int pathSize, const char* name,
                              const char* extension, int root);                 // @ 0x822E2B50

FXLEffectPool* grcEffect::s_pPool = nullptr;
FXLEffect*     grcEffect::s_pImmediate = nullptr;
FXLHANDLE      grcEffect::s_immediateTechnique = 0;
FXLEffect*     grcEffect::s_pDrawing = nullptr;
FXLEffect*     grcEffect::s_pCommitted = nullptr;
int32_t        grcEffect::s_globalVarCount = 0;

grcEffect g_imEffect;
FXLHANDLE g_imDiffuseTexture = 0;

extern "C" grcTexture* g_pNoneTexture;    // @ 0x825EBA20  used where a texture is missing

static const char kSubfolder[] = "fxl_final";

// ── Lifetime ─────────────────────────────────────────────────────────────────────────────────────

/** grcEffect::Shutdown @ 0x8215A2A0 | size: 0x58 */
void grcEffect::Shutdown() {
    if (m_pEffect != nullptr) {
        FXLEffect_Release(m_pEffect);
        m_pEffect = nullptr;
    }
    rage_free(m_pName);
    m_pName = nullptr;
}

/** grcEffect::~grcEffect @ 0x82159F88 | size: 0x60 */
grcEffect::~grcEffect() {
    Shutdown();
    rage_free(m_pName);
}

/** Puts the folder of compiled effects before the file name. False if the path becomes too long. */
static bool InsertSubfolder(char* pPath, uint32_t pathSize) {
    const size_t subfolderLength = strlen(kSubfolder) + 1;
    if (strlen(pPath) + subfolderLength > pathSize) {
        return false;
    }
    char* const pSlash = strrchr(pPath, '/');
    char* const pFileName = pSlash != nullptr ? pSlash + 1 : pPath;
    memmove(pFileName + subfolderLength, pFileName, strlen(pFileName) + 1);
    memcpy(pFileName, kSubfolder, subfolderLength - 1);
    pFileName[subfolderLength - 1] = '/';
    return true;
}

/**
 * grcEffect::Init @ 0x82159FE8 | size: 0x210
 *
 * The name is freed even if null asks for the same file again, so that call always fails.
 */
bool grcEffect::Init(const char* pName) {
    Shutdown();
    if (pName != nullptr) {
        char path[256];
        fiAssetManager_BuildPath(&g_assetManager, path, sizeof(path), pName, "fxc", 0);
        if (!InsertSubfolder(path, sizeof(path))) {
            return false;
        }
        datString_Set(&m_pName, path);
    }

    fiStreamBuf* const pStream = static_cast<fiStreamBuf*>(fiStream_Open(m_pName, 1));
    if (pStream == nullptr) {
        return false;
    }
    fiStreamDevice* const pDevice = static_cast<fiStreamDevice*>(fiDevice_GetDevice(m_pName, 1));
    m_fileTime = pDevice->m_pDispatch->m_getFileTime(pDevice, m_pName);

    const int32_t size = pStream->m_pDevice->m_pDispatch->m_getSize(pStream->m_pDevice, pStream->m_handle);
    uint8_t* const pData = new uint8_t[size];
    fiStreamBuf_Read(pStream, pData, size);
    fiStreamBuf_Close(pStream);

    FXLEffect* pEffect = nullptr;
    FXLCreateEffect(g_pD3DDevice, pData, s_pPool, &pEffect);
    delete[] pData;
    m_pEffect = pEffect;
    return m_pEffect != nullptr;
}

/** grcEffect::Clone @ 0x8215A1F8 | size: 0xA8 */
bool grcEffect::Clone(const grcEffect& source) {
    if (source.m_pEffect == nullptr) {
        return false;
    }
    Shutdown();
    FXLEffect_Clone(source.m_pEffect, &m_pEffect);

    char name[128];
    snprintf(name, sizeof(name), "Clone of %s", source.m_pName);
    char* const pName = static_cast<char*>(rage::UnregisterSingleton(name));    // a copy, despite its name
    rage_free(m_pName);
    m_pName = pName;
    return m_pEffect != nullptr;
}

// ── Handles ──────────────────────────────────────────────────────────────────────────────────────

/** grcEffect::LookupGlobalVar @ 0x8215A2F8 | size: 0x70 */
FXLHANDLE grcEffect::LookupGlobalVar(const char* pName, bool isRequired) {
    const FXLHANDLE var = FXLEffectPool_GetParameterHandle(s_pPool, pName);
    if (isRequired && var == 0) {
        nop_8240E6D0("LookupGlobalVar(%s) failed on required variable.", pName);
    }
    return var;
}

/** grcEffect::LookupVar @ 0x8215A368 | size: 0x68 */
FXLHANDLE grcEffect::LookupVar(const char* pName, bool isRequired) const {
    const FXLHANDLE var = FXLEffect_GetParameterHandle(m_pEffect, pName);
    if (isRequired && var == 0) {
        nop_8240E6D0("LookupVar(%s) failed on required variable.", pName);
    }
    return var;
}

/** grcEffect::LookupTechnique @ 0x8215ADD0 | size: 0xC0 */
FXLHANDLE grcEffect::LookupTechnique(const char* pName, bool isRequired) const {
    for (uint32_t i = 0; i < m_pEffect->m_techniqueCount; ++i) {
        if (strcmp(m_pEffect->m_ppTechniques[i]->m_pName, pName) == 0) {
            return i << 18 | FXLEffect::kTechniqueHandle;
        }
    }
    if (isRequired) {
        nop_8240E6D0("LookupTechnique(%s) failed on required technique.", pName);
    }
    return 0;
}

/** grcEffect::GetVarDesc @ 0x8215A3D0 | size: 0x1F8 — describes an array by its first element. */
void grcEffect::GetVarDesc(FXLHANDLE var, const char*& pName, uint32_t& type, uint32_t& unk, bool& isGlobal,
                           int32_t* pUnk1) const {
    FXLPARAMETER_DESC desc;
    FXLEffect_GetParameterDesc(m_pEffect, var, &desc);
    if (desc.m_type == FXLPARAMETER_DESC::kContainer) {
        FXLEffect_GetParameterDesc(m_pEffect, var + (1 << 18), &desc);
    }

    pName = desc.m_pName;
    if (pUnk1 != nullptr) {
        *pUnk1 = 0;
    }
    type = kNone;
    switch (desc.m_type) {
        case FXLParameter::kFloat:
            if (desc.m_rows == 1) {
                if (desc.m_columns >= 1 && desc.m_columns <= 4) {
                    type = kFloat + desc.m_columns - 1;
                }
            } else if (desc.m_rows == 4) {
                if (desc.m_columns == 3) {
                    type = kMatrix43;
                } else if (desc.m_columns == 4) {
                    type = kMatrix44;
                }
            }
            break;
        case FXLParameter::kInt:
            type = kInt;
            break;
        case FXLParameter::kBool:
            type = kBool;
            break;
        case FXLParameter::kTexture:
            type = kTexture;
            break;
    }
    unk = desc.m_annotationCount;
    isGlobal = (desc.m_flags & 1) != 0;
}

// ── Global parameters ────────────────────────────────────────────────────────────────────────────

/** First constant of a parameter in the pool. */
static FXLConstant* GetPoolConstant(FXLHANDLE var) {
    return grcEffect::s_pPool->m_pConstants + grcEffect::s_pPool->m_pParameters[var >> 18].m_register;
}

/** grcEffect::SetGlobalVar (texture) @ 0x8215A5C8 | size: 0xA8 — null stands for "none". */
void grcEffect::SetGlobalVar(FXLHANDLE var, grcTexture* pTexture) {
    ++s_globalVarCount;
    D3DResource* const pResource = (pTexture != nullptr ? pTexture : g_pNoneTexture)->GetTexturePtr();
    FXLEffect::SetDirty(s_pPool->m_dirtyBits, FXLEffect::GetIndex(var));
    GetPoolConstant(var)->texture = pResource;
}

/** grcEffect::SetGlobalVar (array of vectors) @ 0x8215A670 | size: 0xD0 */
void grcEffect::SetGlobalVar(FXLHANDLE var, const FXLConstant* pVectors, uint32_t count) {
    const FXLParameter* const pArray = &s_pPool->m_pParameters[var >> 18];
    ++s_globalVarCount;
    if (count == 0) {
        count = pArray->GetElementCount();
    }
    const uint32_t index = FXLEffect::GetIndex(var);
    for (uint32_t i = 0; i < count; ++i) {
        FXLEffect::SetDirty(s_pPool->m_dirtyBits, index + i);
        s_pPool->m_pConstants[pArray[1 + i].m_register] = pVectors[i];
    }
}

/** grcEffect::SetGlobalVar (matrix) @ 0x8215A740 | size: 0xF0 — stored by columns if the shader wants it so. */
void grcEffect::SetGlobalVar(FXLHANDLE var, const FXLConstant (&rows)[4]) {
    const bool byColumns = s_pPool->m_pParameters[var >> 18].GetClass() >= FXLParameter::kMatrixColumns;
    ++s_globalVarCount;
    FXLEffect::SetDirty(s_pPool->m_dirtyBits, FXLEffect::GetIndex(var));
    FXLConstant* const pConstant = GetPoolConstant(var);
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            pConstant[row].u[column] = byColumns ? rows[column].u[row] : rows[row].u[column];
        }
    }
}

// ── Own parameters ───────────────────────────────────────────────────────────────────────────────

/** grcEffect::SetVar (texture) @ 0x8215A830 | size: 0xF8 — null stands for "none". */
void grcEffect::SetVar(FXLHANDLE var, grcTexture* pTexture) {
    if (pTexture == nullptr) {
        pTexture = g_pNoneTexture;
    }
    D3DResource* const pResource = pTexture->GetTexturePtr();
    Modify(var)->texture = pResource;
    pTexture->vfn_25();
}

/** grcEffect::SetVar (bool) @ 0x8215A928 | size: 0xB8 */
void grcEffect::SetVar(FXLHANDLE var, bool value) {
    Modify(var)->f[0] = value ? 1.0f : 0.0f;
}

/** grcEffect::SetVar (int) @ 0x8215A9E0 | size: 0xB0 */
void grcEffect::SetVar(FXLHANDLE var, int32_t value) {
    Modify(var)->f[0] = static_cast<float>(value);
}

/** grcEffect::SetVar (float) @ 0x8215AA90 | size: 0xB0 */
void grcEffect::SetVar(FXLHANDLE var, float value) {
    Modify(var)->f[0] = value;
}

/** grcEffect::SetVar (Vector2 or Vector3) @ 0x8215AB40 | size: 0xE8 */
void grcEffect::SetVar(FXLHANDLE var, const float* pComponents) {
    // The original also copies what follows in the same 16 bytes.
    const uint32_t before = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pComponents) / 4 % 4);
    const uint32_t columns = m_pEffect->GetParameter(var)->GetColumns();
    FXLConstant* const pConstant = Modify(var);
    for (uint32_t i = 0; i < 4; ++i) {
        pConstant->f[i] = i < columns || before + i < 4 ? pComponents[i] : 0.0f;
    }
}

/** grcEffect::SetVar (seven pairs) @ 0x8215AC28 | size: 0x100 */
void grcEffect::SetVar(FXLHANDLE var, const float (&pairs)[7][2]) {
    --m_globalVarCount;
    FXLConstant vectors[7];
    for (int i = 0; i < 7; ++i) {
        vectors[i].f[0] = pairs[i][0];
        vectors[i].f[1] = pairs[i][1];
        vectors[i].f[2] = 0.0f;
        vectors[i].f[3] = 0.0f;
    }
    FXLEffect_SetVectorArray(m_pEffect, var, vectors, 7);
}

/** grcEffect::SetVar (Vector4) @ 0x8215AD28 | size: 0xA8 */
void grcEffect::SetVar(FXLHANDLE var, const FXLConstant& vector) {
    const FXLConstant copy = vector;
    *Modify(var) = copy;
}

// ── Drawing ──────────────────────────────────────────────────────────────────────────────────────

static void EndImmediateTechnique() {
    grcEffect::s_pImmediate->EndPass();
    FXLEffect_EndTechnique(grcEffect::s_pImmediate);
}

/** grcBindImmediateTechnique @ 0x8215AE90 | size: 0x100 — uses the technique's first pass. */
void grcBindImmediateTechnique(const void* /*pUnused*/, FXLHANDLE technique) {
    if (grcEffect::s_pImmediate != nullptr) {
        if (grcEffect::s_pImmediate == g_imEffect.m_pEffect && technique == grcEffect::s_immediateTechnique) {
            if (g_imEffect.AcknowledgeChanges() || grcEffect::s_pCommitted != grcEffect::s_pImmediate) {
                grcEffect::s_pCommitted = grcEffect::s_pImmediate;
                FXLEffect_Commit(grcEffect::s_pImmediate);
            }
            return;
        }
        EndImmediateTechnique();
    }

    if (technique == 0) {
        grcEffect::s_pImmediate = nullptr;
        return;
    }
    FXLEffect* const pEffect = g_imEffect.m_pEffect;
    grcEffect::s_immediateTechnique = technique;
    grcEffect::s_pImmediate = pEffect;
    pEffect->BeginTechnique(technique, 0);
    FXLEffect_BeginPass(pEffect, pEffect->m_pTechnique->m_aPasses[0]);
    grcEffect::s_pCommitted = grcEffect::s_pImmediate;
    FXLEffect_Commit(grcEffect::s_pImmediate);
}

/** grcEffect::BeginDraw @ 0x8215AF90 | size: 0xD0 */
int grcEffect::BeginDraw(FXLHANDLE technique, bool restoreStates) {
    const uint32_t passCount = m_pEffect->GetTechnique(technique)->m_passCount;
    if (s_pImmediate != nullptr) {
        EndImmediateTechnique();
        s_pImmediate = nullptr;
    }
    s_pDrawing = m_pEffect;
    m_pEffect->BeginTechnique(technique, restoreStates ? FXLEffect::kRestoreStates : 0);
    return static_cast<int>(passCount);
}

/** grcBindTexture @ 0x8215B0E8 | size: 0x50 */
void grcBindTexture(grcTexture* pTexture) {
    if (pTexture == g_grcDeviceTextureStages[0].m_pTexture) {
        return;
    }
    g_grcDeviceTextureStages[0].m_pTexture = pTexture;
    g_grcTextureStages[0].m_pTexture = pTexture;
    g_imEffect.SetVar(g_imDiffuseTexture, g_bTexturesEnabled ? pTexture : g_pNoneTexture);
}
