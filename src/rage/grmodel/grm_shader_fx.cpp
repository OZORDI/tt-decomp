/**
 * grm_shader_fx.cpp — Shaders with an effect, and the templates that they are made from
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "graphics/grc_state.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"

/** Transforms the vertices into the buffers of a frame. */
void rage_E7D8(grmMemExportBuffers* pBuffers, uint32_t frame);                                      // @ 0x820EE7D8
/** Draws from them. */
void rage_E6E8(grmMemExportBuffers* pBuffers, uint32_t frame, void* pStream2, bool usesSource);     // @ 0x820EE6E8

grmShaderTemplate* g_grmTemplates[kGrmTemplateCount] = {};
char    g_grmVariantNames[kGrmMaxVariants][kGrmVariantNameSize] = {};
int32_t g_grmVariantCount = 0;
int32_t g_grmForcedVariant = -1;
int32_t g_grmLitVariant = -1;
int32_t g_grmUnlitVariant = -1;
grmShader* g_pActiveShader = nullptr;

bool     g_grmMatrixCacheActive = false;
bool     g_grmMatrixCacheEnabled = false;
int32_t  g_grmMatrixCacheCount = -1;
uint16_t g_grmMatrixCache[kGrmMatrixCacheSize] = {};
extern uint32_t g_grmMemExportFrame;    // @ 0x8260634C

static const char* const s_techniqueNames[grmdtCount] = {    // @ 0x825D354C
    "draw", "drawskinned", "drawblit", "drawmemexport"};
static const FXLHANDLE kNoTechnique = 0x3FFFC;    // the first technique of the effect

static const char* const s_varTypeNames[] = {    // @ 0x825D4C98
    "NONE", "int", "float", "Vector2", "Vector3", "Vector4", "grcTexture", "bool", "Matrix34", "Matrix44"};

// ── Templates and variants ───────────────────────────────────────────────────────────────────────

/** grmLoadTemplate @ 0x820EFFE8 | size: 0xE4 */
void grmLoadTemplate(int32_t slot, const char* pName) {
    grmShaderTemplate* const pTemplate = new grmShaderTemplate;
    g_grmTemplates[slot] = pTemplate;
    char* const pCopy = rage_strDuplicate(fiAssetManager_GetFileName(pName));
    rage_free(pTemplate->m_pName);
    pTemplate->m_pName = pCopy;
    if (g_grmTemplates[slot]->m_effect.Init(pName)) {
        g_grmTemplates[slot]->InitVarDescs();
    } else {
        nop_8240E6D0("Unable to load shader template '%s'", pName);
    }
}

/** Value of a text annotation, or a default. */
static const char* GetText(const FXLEffect* pEffect, FXLHANDLE var, const char* pAnnotation, const char* pDefault) {
    const FXLHANDLE annotation = FXLEffect_GetAnnotation(pEffect, var, pAnnotation);
    return annotation != 0 ? pEffect->GetAnnotationText(annotation) : pDefault;
}

static float GetNumber(const FXLEffect* pEffect, FXLHANDLE var, const char* pAnnotation, float value) {
    if (const FXLHANDLE annotation = FXLEffect_GetAnnotation(pEffect, var, pAnnotation)) {
        FXLEffect_GetScalar(pEffect, annotation, &value);
    }
    return value;
}

/** grmShaderTemplate::InitVarDescs @ 0x820F00D0 | size: 0x394 */
void grmShaderTemplate::InitVarDescs() {
    const char* pName;
    uint32_t type;
    uint32_t unk;
    int32_t unk1;
    bool isGlobal;

    FXLEffect* const pEffect = m_effect.m_pEffect;
    const int count = pEffect->m_topParameterCount;
    int shownCount = 0;
    for (int i = 0; i < count; ++i) {
        const FXLHANDLE var = pEffect->m_pTopParameters[i];
        m_effect.GetVarDesc(var, pName, type, unk, isGlobal, nullptr);
        if (FXLEffect_GetAnnotation(m_effect.m_pEffect, var, "UIName") != 0 && !isGlobal) {
            ++shownCount;
        }
    }
    // atArray<grmShaderVarDesc>::Create @ 0x820F0780 | size: 0x108
    m_varDescs.Create(static_cast<uint16_t>(shownCount));

    for (int i = 0; i < count; ++i) {
        const FXLHANDLE var = m_effect.m_pEffect->m_pTopParameters[i];
        if (FXLEffect_GetAnnotation(m_effect.m_pEffect, var, "UIName") == 0) {
            continue;
        }
        m_effect.GetVarDesc(var, pName, type, unk, isGlobal, &unk1);
        if (isGlobal) {
            continue;
        }
        grmShaderVarDesc& desc = m_varDescs.Append();
        desc.m_pName = pName;
        desc.m_unk04 = unk1;
        desc.m_type = type;
        desc.m_pTypeName = s_varTypeNames[type];
        desc.m_pUiName = GetText(m_effect.m_pEffect, var, "UIName", pName);
        desc.m_pUiWidget = GetText(m_effect.m_pEffect, var, "UIWidget", nullptr);
        desc.m_pUiHelp = GetText(m_effect.m_pEffect, var, "UIHelp", nullptr);
        desc.m_pUiHint = GetText(m_effect.m_pEffect, var, "UIHint", nullptr);
        desc.m_uiMin = GetNumber(m_effect.m_pEffect, var, "UIMin", 0.0f);
        desc.m_uiMax = GetNumber(m_effect.m_pEffect, var, "UIMax", 1.0f);
        desc.m_uiStep = GetNumber(m_effect.m_pEffect, var, "UIStep", 0.001f);
        desc.m_unk30 = 1;
        if (desc.m_type != grcEffect::kTexture && desc.m_pUiName != desc.m_pName) {
            desc.m_flags |= 1;
        }
    }
}

/** grmRegisterVariant @ 0x820EFF10 | size: 0xD8 */
int32_t grmRegisterVariant(const char* pName) {
    char normalized[0x100];
    phNormalizePath(normalized, pName, sizeof(normalized));
    for (int i = 0; i < g_grmVariantCount; ++i) {
        if (strcmp(g_grmVariantNames[i], normalized) == 0) {
            return i;
        }
    }
    // The original adds the name as it was given.
    strcpy(g_grmVariantNames[g_grmVariantCount++], pName);
    return g_grmVariantCount - 1;
}

// ── grmShaderFx: start and end ───────────────────────────────────────────────────────────────────

/** Inlined in grmShaderFactoryStandard::Create */
grmShaderFx::grmShaderFx() : grmShader(kEffect) {
    grmPlaceVars(m_pVars);
    m_pVarFileName = nullptr;
    m_pPresetName = nullptr;
    SetBucket(s_defaultBucket);
}

/** grmShaderFx::grmShaderFx @ 0x820F05F8 | size: 0x118 */
grmShaderFx::grmShaderFx(const grcResourceMap& map) : grmShader(map) {
    grmPlaceVars(m_pVars);
    map.Fixup(m_pPresetName);
    map.Fixup(m_pVarFileName);
    if (m_pPresetName != nullptr) {
        m_preset = static_cast<uint16_t>(grmShaderPreset::Find(m_pPresetName));
    }
    m_effect.Clone(g_grmTemplates[m_template]->m_effect);
    InitVars();
}

/** grmShaderFx::~grmShaderFx @ 0x820EEF70 | size: 0x98 */
grmShaderFx::~grmShaderFx() {
    rage_free(m_pVarFileName);
    rage_free(m_pPresetName);
    delete m_pVars;
}

/** grmShaderFx::Load @ 0x820EF0C8 | size: 0x274 */
bool grmShaderFx::Load(const char* pTemplateName, int argumentCount, char** ppArguments,
                       const grmShaderPreset* pPreset) {
    const int32_t templateIndex = grmFindOrLoadTemplate(pTemplateName);
    if (templateIndex == -1) {
        // The original goes on with this index.
        nop_8240E6D0("Need to preload template '%s'!", pTemplateName);
    }
    if (pPreset != nullptr) {
        m_flags |= kHasPreset;
        m_pPresetName = rage_strDuplicate(pPreset->m_pName);
    } else {
        m_flags &= ~kHasPreset;
    }
    m_template = static_cast<uint16_t>(templateIndex);
    m_preset = static_cast<uint16_t>(pPreset != nullptr ? pPreset->m_index : 0);
    m_effect.Clone(g_grmTemplates[m_template]->m_effect);

    int32_t bucket = 0;
    if (const FXLHANDLE var = m_effect.LookupVar("__rage_drawbucket", false)) {
        if (const FXLHANDLE annotation = FXLEffect_GetAnnotation(m_effect.m_pEffect, var, "Bucket")) {
            FXLEffect_GetScalar(m_effect.m_pEffect, annotation, &bucket);
        }
        if (bucket < 0) {
            m_flags |= kHidden;
            bucket = 0;
        }
    }
    SetBucket(bucket);

    if (argumentCount == -1) {
        m_pVarFileName = rage_strDuplicate("inline sva");
        LoadVars(*reinterpret_cast<rage::fiAsciiTokenizer*>(ppArguments[0]), &m_pVars);
    } else if (argumentCount != 0) {
        m_pVarFileName = static_cast<char*>(operator new[](strlen(ppArguments[0]) + 1));
        strcpy(m_pVarFileName, ppArguments[0]);
        if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, m_pVarFileName, "sva", 0, 1)) {
            rage::fiAsciiTokenizer tokenizer;
            grmStartTokenizer(tokenizer, m_pVarFileName, pStream);
            LoadVars(tokenizer, &m_pVars);
            fiStreamBuf_Close(pStream);
        }
    }
    InitVars();
    return true;
}

/** grmShaderFx::LoadVars @ 0x820F54F0 | size: 0x220 */
bool grmShaderFx::LoadVars(rage::fiAsciiTokenizer& tokenizer, grmShaderVar** ppNext) {
    char name[0x80];
    while (tokenizer.GetToken(name, sizeof(name)) != 0 && strcmp(name, "}") != 0) {
        grmShaderVar* const pVar = new grmShaderVar;
        *ppNext = pVar;
        pVar->SetName(name);
        char brace[0x40];
        brace[0] = '\0';
        tokenizer.GetToken(brace, sizeof(brace));
        (*ppNext)->Load(tokenizer, false);
        ppNext = &(*ppNext)->m_pNext;
        while (!fiAsciiTokenizer_CheckToken(&tokenizer, "}", true)) {
            char rest[0x10];
            tokenizer.GetToken(rest, 0);
        }
    }
    return true;
}

static grmShaderVar* FindVar(grmShaderVar* pVar, const char* pName) {
    while (pVar != nullptr && _stricmp(pVar->m_pName, pName) != 0) {
        pVar = pVar->m_pNext;
    }
    return pVar;
}

/** grmShaderFx::InitVars @ 0x820EF340 | size: 0x460 */
void grmShaderFx::InitVars() {
    if (const grmShaderPreset* const pPreset = m_preset != 0 ? grmShaderPreset::Get(m_preset) : nullptr) {
        for (const grmShaderVar* pSource = pPreset->m_pVars; pSource != nullptr; pSource = pSource->m_pNext) {
            if (grmShaderVar* const pVar = FindVar(m_pVars, pSource->m_pName)) {
                if (pVar->m_bFromPreset) {
                    memcpy(pVar->m_floats, pSource->m_floats, sizeof(pVar->m_floats));
                }
            } else {
                grmShaderVar** ppNext = &m_pVars;
                while (*ppNext != nullptr) {
                    ppNext = &(*ppNext)->m_pNext;
                }
                *ppNext = new grmShaderVar;
                (*ppNext)->CopyFromPreset(*pSource);
            }
        }
    }

    const int variantCount = g_grmVariantCount;
    m_techniqueSets.Create(static_cast<uint16_t>(variantCount));
    for (int variant = 0; variant < variantCount; ++variant) {
        char prefix[0x40];
        prefix[0] = '\0';
        if (strcmp(g_grmVariantNames[variant], "default") != 0) {
            grmAppendText(prefix, g_grmVariantNames[variant]);
            grmAppendText(prefix, "_");
        }
        TechniqueSet& set = m_techniqueSets.Append();
        for (int drawType = 0; drawType < grmdtCount; ++drawType) {
            char name[0x40];
            name[0] = '\0';
            grmAppendText(name, prefix);
            grmAppendText(name, s_techniqueNames[drawType]);
            FXLHANDLE& technique = set.m_techniques[drawType];
            technique = m_effect.LookupTechnique(name, false);
            if (technique == 0) {
                technique = m_effect.LookupTechnique(s_techniqueNames[drawType], false);
            }
            if (technique == 0) {
                technique = kNoTechnique;
            }
        }
    }

    BindNamedTextures();
    for (const grmShaderVar* pVar = m_pVars; pVar != nullptr; pVar = pVar->m_pNext) {
        pVar->ApplyTo(m_effect);
    }
}

/** grmShaderFx::BindNamedTextures @ 0x820EF7A0 | size: 0xE0 */
void grmShaderFx::BindNamedTextures() {
    const int count = m_effect.m_pEffect->m_topParameterCount;
    for (int i = 0; i < count; ++i) {
        const FXLHANDLE var = m_effect.m_pEffect->m_pTopParameters[i];
        if (FXLEffect_GetAnnotation(m_effect.m_pEffect, var, "ResourceName") != 0) {
            const char* const pName = GetText(m_effect.m_pEffect, var, "ResourceName", "__unknown");
            grcTexture** const ppTexture = g_textureRegistry.Lookup(pName);
            if (ppTexture != nullptr && *ppTexture != nullptr) {
                m_effect.SetVar(var, *ppTexture);
            }
        }
    }
}

/** grmShaderFx::UpdatePresetVars @ 0x820EF880 | size: 0xA8 */
void grmShaderFx::UpdatePresetVars() {
    const grmShaderPreset* const pPreset = m_preset != 0 ? grmShaderPreset::Get(m_preset) : nullptr;
    if (pPreset == nullptr) {
        return;
    }
    for (const grmShaderVar* pSource = pPreset->m_pVars; pSource != nullptr; pSource = pSource->m_pNext) {
        grmShaderVar* const pVar = FindVar(m_pVars, pSource->m_pName);
        if (pVar != nullptr && pVar->m_bFromPreset) {
            pVar->CopyFromPreset(*pSource);
            pVar->ApplyTo(m_effect);
        }
    }
}

/** grmShaderFx::ReloadTemplate @ 0x820F0578 | size: 0x7C */
void grmShaderFx::ReloadTemplate() {
    m_effect.Shutdown();
    m_effect.Clone(g_grmTemplates[m_template]->m_effect);
    m_techniqueSets.Reset();
    InitVars();
}

/** grmShaderFx::GetTemplateName @ 0x820EF9E8 | size: 0x1C */
const char* grmShaderFx::GetTemplateName() const {
    return g_grmTemplates[m_template]->m_pName;
}

/** grmShaderFx::GetVarCount @ 0x820F0710 | size: 0x1C */
int grmShaderFx::GetVarCount() const {
    return g_grmTemplates[m_template]->m_varDescs.GetCount();
}

/** grmShaderFx::GetVarDesc @ 0x820F0738 | size: 0x44 */
void grmShaderFx::GetVarDesc(int index, grmShaderVarDesc& desc) const {
    desc = g_grmTemplates[m_template]->m_varDescs[index];
}

// ── grmShaderFx: drawing ─────────────────────────────────────────────────────────────────────────

int32_t grmShaderFx::GetVariant() {
    if (g_grmForcedVariant != -1) {
        return g_grmForcedVariant;
    }
    return g_grcState[grcsLighting] != 0 ? g_grmLitVariant : g_grmUnlitVariant;
}

/** grmShaderFx::GetPassCount @ 0x820EF060 | size: 0x64 */
int grmShaderFx::GetPassCount(int drawType) const {
    const FXLHANDLE technique = m_techniqueSets[GetVariant()].m_techniques[drawType];
    return m_effect.m_pEffect->GetTechnique(technique)->m_passCount;
}

/** grmShaderFx::BeginDraw @ 0x820EFA08 | size: 0xDC */
int grmShaderFx::BeginDraw(int drawType, bool restoreStates, FXLHANDLE technique) {
    g_pActiveShader = this;
    m_lastUsedFrame = g_grcFrameCounter;
    const int32_t variant = GetVariant();
    grcState_FlushIfNeeded();
    if (technique == 0) {
        technique = m_techniqueSets[variant].m_techniques[drawType];
    }
    return m_effect.BeginDraw(technique, restoreStates);
}

/** grmShaderFx::EndDraw @ 0x820EFAE8 | size: 0x44 */
void grmShaderFx::EndDraw() {
    g_pActiveShader = nullptr;
    FXLEffect_EndTechnique(grcEffect::s_pDrawing);
    grcEffect::s_pDrawing = nullptr;
}

/** grmShaderFx::Bind @ 0x820EF928 | size: 0x9C */
void grmShaderFx::Bind(int pass) {
    FXLEffect_BeginPass(grcEffect::s_pDrawing, grcEffect::s_pDrawing->m_pTechnique->m_aPasses[pass]);
    const bool hasChanged = m_effect.AcknowledgeChanges();
    if (hasChanged || grcEffect::s_pCommitted != grcEffect::s_pDrawing) {
        grcEffect::s_pCommitted = grcEffect::s_pDrawing;
        FXLEffect_Commit(grcEffect::s_pDrawing);
    }
}

/** grmShaderFx::UnBind @ 0x820EF9C8 | size: 0x1C */
void grmShaderFx::UnBind() {
    grcEffect::s_pDrawing->EndPass();
}

/** grmShaderFx::Blit @ 0x820EFEE0 | size: 0x30 */
void grmShaderFx::Blit(int x1, int y1, int x2, int y2, float z, float u1, float v1, float u2, float v2,
                       uint32_t color, FXLHANDLE technique) {
    grmShader::Blit(x1, y1, x2, y2, z, u1, v1, u2, v2, color, technique);
}

/** grmShaderFx::Draw @ 0x820EFB30 | size: 0xB0 */
void grmShaderFx::Draw(const grmModel& model, int geometry, int /*unused*/, bool restoreStates) {
    const int passCount = BeginDraw(grmdtDraw, restoreStates, 0);
    for (int pass = 0; pass < passCount; ++pass) {
        Bind(pass);
        model.Draw(geometry);
        UnBind();
    }
    EndDraw();
}

/** The passes have the same bones, so that the constants can stay. */
static void StartMatrixCache(int matrixCount) {
    if (matrixCount < kGrmMatrixCacheSize && g_grmMatrixCacheEnabled) {
        g_grmMatrixCacheActive = true;
        g_grmMatrixCacheCount = matrixCount;
        memset(g_grmMatrixCache, 0xFF, matrixCount * sizeof(uint16_t));
    } else {
        g_grmMatrixCacheActive = false;
    }
}

/** grmShaderFx::DrawSkinned @ 0x820EFBE0 | size: 0x144 */
void grmShaderFx::DrawSkinned(const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount,
                              int /*unused*/, bool restoreStates) {
    StartMatrixCache(matrixCount);
    const int passCount = BeginDraw(grmdtDrawSkinned, restoreStates, 0);
    for (int pass = 0; pass < passCount; ++pass) {
        model.SetMatrices(geometry, pMatrices, matrixCount);
        Bind(pass);
        model.Draw(geometry);
        UnBind();
    }
    EndDraw();
    g_grmMatrixCacheActive = false;
}

/** grmShaderFx::DrawMemExport @ 0x820EFD28 | size: 0x1B4 */
void grmShaderFx::DrawMemExport(int pass, const grmModel& model, int geometry, const grmMatrixSet* pMatrices,
                                int matrixCount, int /*unused*/, bool restoreStates) {
    StartMatrixCache(matrixCount);
    BeginDraw(grmdtMemExport, restoreStates, 0);
    model.SetMatrices(geometry, pMatrices, matrixCount);
    Bind(pass);
    grmGeometry& part = model.m_pGeometries[geometry];
    if (pass == 0) {
        grcDevice_SetVertexDeclaration(part.m_pDeclaration);
        rage_E7D8(part.m_pMemExport, g_grmMemExportFrame);
        part.m_memExportFrame = static_cast<uint8_t>(g_grmMemExportFrame);
    } else {
        grcDevice_SetVertexDeclaration(part.m_pMemExportDeclaration);
        rage_E6E8(part.m_pMemExport, part.m_bUsesMemExport ? g_grmMemExportFrame : 0, nullptr, false);
    }
    UnBind();
    EndDraw();
    g_grmMatrixCacheActive = false;
}
