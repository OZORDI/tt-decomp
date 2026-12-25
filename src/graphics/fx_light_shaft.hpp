/**
 * fx_light_shaft.hpp — Shafts of light in the air of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/pong_draw_bucket.hpp"
#include "graphics/fx_light_shaft_beam.hpp"
#include "graphics/fxl_effect.hpp"
#include "graphics/grc_texture.hpp"

namespace rage {
class grmShader;
class grmShaderGroup;
}
using rage::grmShader;
using rage::grmShaderGroup;
namespace rage { class xmlTree; }
using XmlTree = rage::xmlTree;

/** First base of fxLightShaftMgr. [vtable @ 0x820276C4] */
class fxLightShaftMgrBase {
public:
    virtual ~fxLightShaftMgrBase() {}
};

/** 0x7C bytes. The name is from the type information. [vtables @ 0x8206A618, 0x8206A624] */
class fxLightShaftMgr : public fxLightShaftMgrBase, public pongRenderable {
public:
    ~fxLightShaftMgr() override;    // [0] @ 0x82379BD0, body @ 0x82379EF0

    /** Loads the shader. @ 0x82379C20 */
    void Init();
    /** Reads the tune files of all levels. @ 0x82379FE0 */
    void LoadTunes();
    /** Selects the shafts of a level. @ 0x8237A1F8 */
    void SetLevel(int level);

    void Render(int bucket) override;    // [0] of the second vtable @ 0x8237A4B8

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
    XmlTree**           m_ppTuneFiles;          // +0x60  one for each level, of fxLightShaftTune
    bool                m_bEnabled;             // +0x64
    fxLightShaft*       m_pShafts;              // +0x68  array
    int32_t             m_shaftCount;           // +0x6C  of the level
    int32_t             m_maxShaftCount;        // +0x70  size of the array
    grcTexture*         m_pReservedTexture;     // +0x74  always null
    grcTexture*         m_pSecondReservedTexture;  // +0x78  always null

private:
    void LoadTune(XmlTree* pTree, const char* pLevelName);      // @ 0x8237A168
    /** Creates as many shafts as the level with the most needs. @ 0x8237A290 */
    void CreateShafts();
};

extern fxLightShaftMgr* g_pLightShaftMgr;       // @ 0x82606684
