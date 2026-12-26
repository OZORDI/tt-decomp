/**
 * grm_shader.cpp — What all shaders have in common, and shaders without an effect
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/grmodel/grm_shader.hpp"

#include <cstring>

#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "graphics/grc_device.hpp"

rage::grmShader* g_pGrmOverrideShader = nullptr;  // @ 0x82606350



grmShader* grmShader::s_pFirst = nullptr;
uint32_t grmShader::s_defaultBucket = 0;
static int32_t s_drawsBasicShaders = 8;       // @ 0x825C9A58  0 = no; never changed

/** grmShader::~grmShader @ 0x820F52B0 | size: 0x7C */
grmShader::~grmShader() {
    grmShader** ppShader = &s_pFirst;
    while (*ppShader != this) {
        ppShader = &(*ppShader)->m_pNext;
    }
    *ppShader = m_pNext;
}

/** grmShader::BeginDraw @ 0x820F5330 | size: 0x20 */
int grmShader::BeginDraw(int /*drawType*/, bool /*restoreStates*/, FXLHANDLE /*technique*/) {
    g_pActiveShader = this;
    m_lastUsedFrame = g_grcFrameCounter;
    return 1;
}

/** grmShader::EndDraw @ 0x820F5350 | size: 0x10 */
void grmShader::EndDraw() {
    g_pActiveShader = nullptr;
}

/** grmShader::Blit @ 0x820F5360 | size: 0x190 */
void grmShader::Blit(int x1, int y1, int x2, int y2, float z, float u1, float v1, float u2, float v2, uint32_t color,
                     FXLHANDLE technique) {
    const float left = static_cast<float>(x1) - 0.5f;
    const float top = static_cast<float>(y1) - 0.5f;
    const float right = static_cast<float>(x2) - 0.5f;
    const float bottom = static_cast<float>(y2) - 0.5f;
    BeginDraw(grmdtBlit, true, technique);
    for (int pass = 0; pass < GetPassCount(grmdtBlit); ++pass) {
        Bind(pass);
        grcDrawSingleQuadf(left, top, right, bottom, z, u1, v1, u2, v2, grcColor32{color});
        UnBind();
    }
    EndDraw();
}

// ── grmShaderBasic ───────────────────────────────────────────────────────────────────────────────

/** grmShaderBasic::grmShaderBasic @ 0x820F7758 | size: 0xC0 */
grmShaderBasic::grmShaderBasic(int32_t bucket) : grmShader(kBasic) {
    grmPlaceVars(m_pTextureVar);
    SetBucket(bucket != -1 ? bucket : s_defaultBucket);
}

/** grmShaderBasic::~grmShaderBasic @ 0x820F7118 | size: 0x74 */
grmShaderBasic::~grmShaderBasic() {
    delete m_pTextureVar;
}

/** Takes over a new texture. */
static void SetTexture(grmShaderVar& var, grcTexture* pTexture) {
    var.Clear();
    var.m_type = grcEffect::kTexture;
    var.m_pTexture = pTexture;
    pTexture->AddRef();
    pTexture->Release();
}

/** grmShaderBasic::Load @ 0x820F7A08 | size: 0x294 */
bool grmShaderBasic::Load(const char* /*pTemplateName*/, int argumentCount, char** ppArguments,
                          const grmShaderPreset* /*pPreset*/) {
    if (argumentCount != 0) {
        const char* const pExtension = strrchr(ppArguments[0], '.');
        if (pExtension != nullptr && strcmp(pExtension, ".sva") != 0) {
            // The argument is the texture itself.
            m_pTextureVar = new grmShaderVar;
            grcTexture* const pTexture = g_pGrcTextureFactory->Create(ppArguments[0]);
            m_pTextureVar->SetName("BaseTexture");
            SetTexture(*m_pTextureVar, pTexture);
        } else if (fiStream* const pStream =
                       fiStream_OpenAll(&g_assetManager, ppArguments[0], "sva", 0, 1)) {
            rage::fiAsciiTokenizer tokenizer;
            grmStartTokenizer(tokenizer, ppArguments[0], pStream);
            LoadVars(tokenizer, &m_pTextureVar);
            fiStream_Close(pStream);
        }
    }

    if (m_pTextureVar == nullptr) {
        m_pTextureVar = new grmShaderVar;
        SetTexture(*m_pTextureVar, g_pGrcTextureFactory->Create("none"));
    } else if (m_pTextureVar->m_pTexture == nullptr) {
        SetTexture(*m_pTextureVar, g_pGrcTextureFactory->Create("none"));
    }
    return true;
}

/** grmShaderBasic::LoadVars @ 0x820F7818 | size: 0x1F0. Only "DiffuseTex" is read. */
bool grmShaderBasic::LoadVars(rage::fiBaseTokenizer& tokenizer, grmShaderVar** ppVar) {
    char name[0x80];
    while (tokenizer.GetToken(name, sizeof(name)) != 0 && strcmp(name, "}") != 0) {
        if (_stricmp(name, "DiffuseTex") == 0) {
            grmShaderVar* const pVar = new grmShaderVar;
            *ppVar = pVar;
            pVar->SetName(name);
            char brace[0x40];
            brace[0] = '\0';
            tokenizer.GetToken(brace, sizeof(brace));
            (*ppVar)->Load(tokenizer, false);
            ppVar = &(*ppVar)->m_pNext;
            while (!fiAsciiTokenizer_CheckToken(&tokenizer, "}", true)) {
                char rest[0x10];
                tokenizer.GetToken(rest, 0);
            }
        }
    }
    return true;
}

/** grmShaderBasic::Draw @ 0x820F7D08 | size: 0x70 */
void grmShaderBasic::Draw(const grmModel& model, int geometry, int /*unused*/, bool /*restoreStates*/) {
    if (s_drawsBasicShaders != 0) {
        Bind(0);
        model.Draw(geometry);
    }
}

/** grmShaderBasic::DrawSkinned @ 0x820F7D78 | size: 0xD8 */
void grmShaderBasic::DrawSkinned(const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount,
                                 int /*unused*/, bool /*restoreStates*/) {
    if (s_drawsBasicShaders != 0) {
        model.SetMatrices(geometry, pMatrices, matrixCount);
        grcTexture* const pTexture = m_pTextureVar->m_pTexture;
        grcState_SetTexture(0, 0, pTexture != nullptr ? pTexture : g_pNoneTexture);
        grcState_FlushIfNeeded();
        grcBindImmediateTechnique(g_grcState[grcsLighting] != 0, true);
        model.Draw(geometry);
    }
}

/** grmShaderBasic::Bind @ 0x820F7E50 | size: 0xAC */
void grmShaderBasic::Bind(int /*pass*/) {
    grcTexture* const pTexture = m_pTextureVar->m_pTexture;
    grcState_SetTexture(0, 0, pTexture != nullptr ? pTexture : g_pNoneTexture);
    grcState_FlushIfNeeded();
    grcBindImmediateTechnique(g_grcState[grcsLighting] != 0, false);
}

/** grmShaderBasic::GetVarDesc @ 0x820F7F00 | size: 0x48 */
void grmShaderBasic::GetVarDesc(int /*index*/, grmShaderVarDesc& desc) const {
    desc.m_pName = "DiffuseTex";
    desc.m_pTypeName = "grcTexture";
    desc.m_pUiHelp = "The base texture to use";
    desc.m_pUiName = "Diffuse Texture";
    desc.m_pUiWidget = "texture";
    desc.m_type = grcEffect::kTexture;
}

/** grmShaderBasicClamped::Load @ 0x820F7CA0 | size: 0x58 */
bool grmShaderBasicClamped::Load(const char* pTemplateName, int argumentCount, char** ppArguments,
                                 const grmShaderPreset* pPreset) {
    grmShaderBasic::Load(pTemplateName, argumentCount, ppArguments, pPreset);
    if (grcTexture* const pTexture = m_pTextureVar->m_pTexture) {
        pTexture->SetWrap(true, true);
    }
    return true;
}
