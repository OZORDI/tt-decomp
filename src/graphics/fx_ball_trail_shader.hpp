/**
 * fx_ball_trail_shader.hpp — Shader and textures of the trails behind the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "graphics/fxl_effect.hpp"
#include "graphics/grc_texture.hpp"

namespace rage {
class grmShader;
class grmShaderGroup;
}
using rage::grmShader;
using rage::grmShaderGroup;

struct fxBallTrailShader {
    /** @ 0x82381010 */
    void Init();
    /** Inlined in the destructor of pongGraphicsManager. */
    void Shutdown();

    grmShaderGroup* m_pShaders;          // +0x00
    grmShader*      m_pShader;           // +0x04  "pong_itztrail"
    FXLHANDLE       m_frameTextureVar;   // +0x08  "FbDlTex"
    FXLHANDLE       m_screenSizeVar;     // +0x0C  "screenRes"
    FXLHANDLE       m_bumpTextureVar;    // +0x10  "BumpDlTex"
    grcTexture*     m_pBumpTexture;      // +0x14
    grcTexture*     m_pTrailTexture;     // +0x18
};

extern fxBallTrailShader g_ballTrailShader;    // @ 0x82630710
