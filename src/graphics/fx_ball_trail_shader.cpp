/**
 * fx_ball_trail_shader.cpp — Shader and textures of the trails behind the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/fx_ball_trail_shader.hpp"
#include "graphics/grc_texture.hpp"

#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"

fxBallTrailShader g_ballTrailShader;    // @ 0x82630710

/** fxBallTrailShader::Init @ 0x82381010 | size: 0x140 */
void fxBallTrailShader::Init() {
    m_pShaders = g_pGrmShaderFactory->CreateGroup();
    m_pShader = g_pGrmShaderFactory->Create("pong_itztrail", 0, nullptr);
    m_pShader->Load("pong_itztrail", 0, nullptr, 0);
    m_fbDlTexVar = m_pShader->m_effect.LookupVar("FbDlTex", true);
    m_screenResVar = m_pShader->m_effect.LookupVar("screenRes", true);
    m_bumpDlTexVar = m_pShader->m_effect.LookupVar("BumpDlTex", true);
    m_pBumpTexture = g_pGrcTextureFactory->Create("fx/tex/trail_bump");
    m_pTrailTexture = g_pGrcTextureFactory->Create("fx/tex/ball_trail");
}

void fxBallTrailShader::Shutdown() {
    delete m_pShaders;
    delete m_pShader;
    m_pBumpTexture->Release();
    m_pTrailTexture->Release();
}
