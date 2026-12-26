/**
 * grm_shader_var.cpp — Values of shader parameters
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>
#include <new>

#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "graphics/grc_texture.hpp"

static const int kMatrixRows = 4;

/** grmPlaceVars @ 0x820F0970 | size: 0x130 */
void grmPlaceVars(grmShaderVar*& pVar) {
    if (grcResourceMap::IsLoading(pVar)) {
        grcResourceMap::GetCurrent()->Fixup(pVar);
        const grcResourceMap* const pMap = grcResourceMap::GetCurrent();
        if (pVar != nullptr) {
            new (pVar) grmShaderVar(*pMap);
        }
    } else {
        pVar = nullptr;
    }
}

/** grmShaderVar::grmShaderVar @ 0x820F6210 | size: 0x138 */
grmShaderVar::grmShaderVar(const grcResourceMap& map) {
    grmPlaceVars(m_pNext);
    map.Fixup(m_pName);
    if (m_type == grcEffect::kTexture && m_pTexture != nullptr) {
        g_pGrcTextureFactory->PlaceTexture(map, &m_pTexture, 1);
    } else if (m_type == grcEffect::kMatrix43 || m_type == grcEffect::kMatrix44) {
        map.Fixup(m_pRows);
    }
}

/** grmShaderVar::~grmShaderVar @ 0x820EF008 | size: 0x58 */
grmShaderVar::~grmShaderVar() {
    Clear();
    rage_free(m_pName);
    delete m_pNext;
}

/** grmShaderVar::Clear @ 0x820F6348 | size: 0xC0 */
void grmShaderVar::Clear() {
    if (m_type == grcEffect::kTexture && m_pTexture != nullptr) {
        m_pTexture->Release();
    } else if (m_type == grcEffect::kMatrix43 || m_type == grcEffect::kMatrix44) {
        rage_free(m_pRows);
    }
    m_type = grcEffect::kNone;
}

/** grmShaderVar::CopyFromPreset @ 0x820F6408 | size: 0x80 */
void grmShaderVar::CopyFromPreset(const grmShaderVar& source) {
    Clear();
    rage_free(m_pName);
    memcpy(m_floats, source.m_floats, sizeof(m_floats));
    m_pName = rage_strDuplicate(source.m_pName);
    m_bFromPreset = true;
    m_type = source.m_type;
}

/** grmShaderVar::ApplyTo @ 0x820F6488 | size: 0x190 */
void grmShaderVar::ApplyTo(grcEffect& effect) const {
    const FXLHANDLE var = effect.LookupVar(m_pName, false);
    if (var == 0) {
        return;
    }
    switch (m_type) {
        case grcEffect::kInt:
            effect.SetVar(var, m_int);
            break;
        case grcEffect::kFloat:
            effect.SetVar(var, m_floats[0]);
            break;
        case grcEffect::kVector2: {
            const float vector[2] = {m_floats[0], m_floats[1]};
            effect.SetVar(var, vector);
            break;
        }
        case grcEffect::kVector3: {
            FXLConstant vector;    // the last component is not initialised in the original either
            memcpy(vector.f, m_floats, 3 * sizeof(float));
            effect.SetVar(var, vector);
            break;
        }
        case grcEffect::kVector4: {
            FXLConstant vector;
            memcpy(vector.f, m_floats, 4 * sizeof(float));
            effect.SetVar(var, vector);
            break;
        }
        case grcEffect::kTexture:
            effect.SetVar(var, m_pTexture);
            break;
        case grcEffect::kBool:
            effect.SetVar(var, m_int != 0);
            break;
        case grcEffect::kMatrix43:
        case grcEffect::kMatrix44:
            effect.SetMatrix(var, m_pRows);
            break;
    }
}

/** grmShaderVar::ReadFrom @ 0x820F6618 | size: 0x2B8 */
void grmShaderVar::ReadFrom(const grcEffect& effect) {
    const char* pName;
    uint32_t annotationCount;
    bool isGlobal;
    const FXLHANDLE var = effect.LookupVar(m_pName, true);
    effect.GetVarDesc(var, pName, m_type, annotationCount, isGlobal, nullptr);
    if (m_type == grcEffect::kMatrix43 || m_type == grcEffect::kMatrix44) {
        m_pRows = static_cast<FXLConstant*>(operator new(kMatrixRows * sizeof(FXLConstant)));
    }

    const FXLEffect* const pEffect = effect.m_pEffect;
    alignas(16) float vector[4];
    switch (m_type) {
        case grcEffect::kInt:
            m_int = static_cast<int32_t>(pEffect->GetConstant(var)->f[0]);
            break;
        case grcEffect::kFloat:
            m_floats[0] = pEffect->GetConstant(var)->f[0];
            break;
        case grcEffect::kVector2:
            FXLEffect_GetVector(pEffect, var, vector);
            memcpy(m_floats, vector, 2 * sizeof(float));
            break;
        case grcEffect::kVector3:
            FXLEffect_GetVector(pEffect, var, vector);
            memcpy(m_floats, vector, 3 * sizeof(float));
            break;
        case grcEffect::kVector4:
            FXLEffect_GetVector(pEffect, var, vector);
            memcpy(m_floats, vector, 4 * sizeof(float));
            break;
        case grcEffect::kTexture:
            m_pTexture = nullptr;
            break;
        case grcEffect::kBool:
            m_int = pEffect->GetConstant(var)->f[0] >= 1.0f;    // as an integer it is not 0
            break;
        case grcEffect::kMatrix43:
        case grcEffect::kMatrix44:
            FXLEffect_GetMatrix(pEffect, var, m_pRows);
            break;
    }
}

/** grmShaderVar::Load @ 0x820F68D0 | size: 0x590 */
void grmShaderVar::Load(rage::fiBaseTokenizer& tokenizer, bool skipsTextures) {
    char type[0x40];
    tokenizer.GetToken(type, sizeof(type));
    if (fiAsciiTokenizer_CheckToken(&tokenizer, "Count", true)) {
        tokenizer.GetInt();
    }

    if (strcmp(type, "int") == 0) {
        m_type = grcEffect::kInt;
        m_int = tokenizer.GetInt();
    } else if (strcmp(type, "float") == 0) {
        m_type = grcEffect::kFloat;
        m_floats[0] = tokenizer.GetFloat();
    } else if (strcmp(type, "Vector2") == 0) {
        m_type = grcEffect::kVector2;
        for (int i = 0; i < 2; ++i) {
            m_floats[i] = tokenizer.GetFloat();
        }
    } else if (strcmp(type, "Vector3") == 0) {
        m_type = grcEffect::kVector3;
        for (int i = 0; i < 3; ++i) {
            m_floats[i] = tokenizer.GetFloat();
        }
    } else if (strcmp(type, "Vector4") == 0) {
        m_type = grcEffect::kVector4;
        for (int i = 0; i < 4; ++i) {
            m_floats[i] = tokenizer.GetFloat();
        }
    } else if (strcmp(type, "grcTexture") == 0) {
        m_type = grcEffect::kTexture;
        char name[0x80];
        tokenizer.GetToken(name, sizeof(name));
        m_pTexture = strcmp(name, "none") != 0 && !skipsTextures ? g_pGrcTextureFactory->Create(name) : nullptr;
    } else if (strcmp(type, "bool") == 0) {
        m_type = grcEffect::kBool;
        m_int = tokenizer.GetInt();
    } else if (strcmp(type, "Matrix34") == 0) {
        m_type = grcEffect::kMatrix43;
        m_pRows = static_cast<FXLConstant*>(operator new(kMatrixRows * sizeof(FXLConstant)));
        for (int row = 0; row < kMatrixRows; ++row) {
            tokenizer.GetVector3NoStage(m_pRows[row].f);
        }
    } else if (strcmp(type, "Matrix44") == 0) {
        m_type = grcEffect::kMatrix44;
        m_pRows = static_cast<FXLConstant*>(operator new(kMatrixRows * sizeof(FXLConstant)));
        for (int row = 0; row < kMatrixRows; ++row) {
            tokenizer.GetVector4NoStage(m_pRows[row].f);
        }
    }
}
