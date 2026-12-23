/**
 * fx_light_shaft.hpp — Shafts of light in the air of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_draw_bucket.hpp"
#include "graphics/fxl_effect.hpp"
#include "graphics/grc_texture.hpp"

class grmShader;
class grmShaderGroup;

/** Something that fxLightShaftMgr has an array of; its class is not known yet. */
class fxLightShaftObject {
public:
    virtual ~fxLightShaftObject();
};

/** First base of fxLightShaftMgr. [vtable @ 0x820276C4] */
class fxLightShaftMgrBase {
public:
    virtual ~fxLightShaftMgrBase() {}
};

/** 0x7C bytes. The name is from the type information. [vtables @ 0x8206A618, 0x8206A624]
 *  TODO: Draw 0x8237A4B8 and the functions that read the tune files (0x82379FE0, 0x8237A168, 0x8237A290). */
class fxLightShaftMgr : public fxLightShaftMgrBase, public pongRenderable {
public:
    ~fxLightShaftMgr() override;    // [0] @ 0x82379BD0, body @ 0x82379EF0

    /** Loads the shader. @ 0x82379C20 */
    void Init();

    void Draw(int bucket) override;    // [0] of the second vtable @ 0x8237A4B8

    grmShaderGroup*     m_pShaders;             // +0x14
    grmShader*          m_pShader;              // +0x18  "pong_lightshaft"
    FXLHANDLE           m_projectionVar;        // +0x1C  "projMat"
    FXLHANDLE           m_worldVar;             // +0x20
    FXLHANDLE           m_lightProjectionVar;   // +0x24
    FXLHANDLE           m_shadowProjectionVars[4];  // +0x28  "lightProjMtxS0" ...
    FXLHANDLE           m_cookieTextureVar;     // +0x38
    FXLHANDLE           m_noiseTextureVar;      // +0x3C
    FXLHANDLE           m_particleTextureVar;   // +0x40  "PtxTex"
    FXLHANDLE           m_lightPositionVar;     // +0x44
    FXLHANDLE           m_isMonoVar;            // +0x48
    FXLHANDLE           m_falloffDistanceVar;   // +0x4C
    FXLHANDLE           m_falloffExponentVar;   // +0x50
    FXLHANDLE           m_sampleColorVar;       // +0x54
    FXLHANDLE           m_particleColorVar;     // +0x58
    FXLHANDLE           m_noiseScaleVar;        // +0x5C
    void**              m_ppTuneFiles;          // +0x60  one for each level, "fxLightShaftTune"
    bool                m_bEnabled;             // +0x64
    fxLightShaftObject* m_pObjects;             // +0x68  array
    uint32_t            m_objectCount;          // +0x6C
    uint32_t            m_unk70;                // +0x70
    grcTexture*         m_pUnk74;               // +0x74
    grcTexture*         m_pUnk78;               // +0x78
};
