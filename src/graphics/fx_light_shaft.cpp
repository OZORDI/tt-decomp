/**
 * fx_light_shaft.cpp — Shafts of light in the air of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/fx_light_shaft.hpp"

#include <cstddef>

#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

#if defined(__powerpc__)
static_assert(offsetof(fxLightShaftMgr, m_pShaders) == 0x14, "wrong fxLightShaftMgr layout");
static_assert(sizeof(fxLightShaftMgr) == 0x7C, "size of fxLightShaftMgr");
#endif

/** fxLightShaftMgr::~fxLightShaftMgr @ 0x82379EF0 | size: 0xF0 */
fxLightShaftMgr::~fxLightShaftMgr() {
    delete[] m_pObjects;
    m_objectCount = 0;
    delete m_pShader;
    delete m_pShaders;
    if (m_pUnk74 != nullptr) {
        m_pUnk74->Release();
    }
    if (m_pUnk78 != nullptr) {
        m_pUnk78->Release();
    }
}

/** fxLightShaftMgr::Init @ 0x82379C20 | size: 0x2D0 */
void fxLightShaftMgr::Init() {
    m_pUnk74 = nullptr;
    m_bEnabled = true;
    m_pUnk78 = nullptr;
    m_pShaders = g_pGrmShaderFactory->CreateGroup();
    m_pShader = g_pGrmShaderFactory->Create("pong_lightshaft", 0, nullptr);
    m_pShader->Load("pong_lightshaft", 0, nullptr, 0);

    const auto lookup = [this](const char* pName) { return m_pShader->m_effect.LookupVar(pName, true); };
    m_projectionVar = lookup("projMat");
    m_worldVar = lookup("worldMtx");
    m_lightProjectionVar = lookup("lightProjMtx");
    m_shadowProjectionVars[0] = lookup("lightProjMtxS0");
    m_shadowProjectionVars[1] = lookup("lightProjMtxS1");
    m_shadowProjectionVars[2] = lookup("lightProjMtxS2");
    m_shadowProjectionVars[3] = lookup("lightProjMtxS3");
    m_cookieTextureVar = lookup("CookieTex");
    m_noiseTextureVar = lookup("NoiseTex");
    m_particleTextureVar = lookup("PtxTex");
    m_lightPositionVar = lookup("lightPos");
    m_isMonoVar = lookup("isMono");
    m_falloffDistanceVar = lookup("lightFalloffDist");
    m_falloffExponentVar = lookup("lightFalloffExp");
    m_sampleColorVar = lookup("sampleColorMod");
    m_particleColorVar = lookup("ptxColorMod");
    m_noiseScaleVar = lookup("noiseScale");
}
