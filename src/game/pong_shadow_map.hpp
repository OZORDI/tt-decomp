/**
 * pong_shadow_map.hpp — Shadows of the players and the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * There are two kinds of shadows. Those on the floor and on the table are the models themselves, projected on the
 * plane by each of three lights: one light per colour channel of one texture, which is blurred afterwards. Those that
 * a player casts on himself come from depth textures, seen from two lights that belong to the lighting of the player.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "graphics/fxl_effect.hpp"
#include "platform/layout.h"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

struct gmBallNode;
namespace rage {
class grcRenderTarget;
}
using rage::grcRenderTarget;

/** An axis aligned box. */
struct pongShadowBounds {
    rage::cmVec4 m_center;    // +0x00
    rage::cmVec4 m_size;      // +0x10  whole edge lengths; all zero = empty
    rage::cmVec4 m_offset;    // +0x20  added to m_center

    pongShadowBounds() { SetEmpty(); }

    bool IsEmpty() const { return m_size.x == 0.0f && m_size.y == 0.0f && m_size.z == 0.0f; }
    void SetEmpty() { m_center = m_size = m_offset = rage::cmVec4(); }

    /** Extends the box so that it covers another one, unless that one is empty. @ 0x82143F08 */
    void Add(const pongShadowBounds& other);
    /** The same for a box that is not empty. @ 0x82143F90 */
    void Add(const rage::cmVec4& center, const rage::cmVec4& size);
};

/** A light and how it sees what casts the shadow. */
struct pongShadowCaster {
    pongShadowCaster();                      // @ 0x82144180
    pongShadowCaster(const pongShadowCaster&) = default;
    /** Member by member, so the padding keeps its bytes. */
    pongShadowCaster& operator=(const pongShadowCaster& other) {
        m_bEnabled = other.m_bEnabled;
        m_camera = other.m_camera;
        m_composite = other.m_composite;
        m_color = other.m_color;
        m_reservedAfterColor = other.m_reservedAfterColor;
        m_reservedBeforeNearClip = other.m_reservedBeforeNearClip;
        m_nearClip = other.m_nearClip;
        m_farClip = other.m_farClip;
        m_fieldOfView = other.m_fieldOfView;
        m_aspectRatio = other.m_aspectRatio;
        m_depthBias = other.m_depthBias;
        m_set = other.m_set;
        return *this;
    }

    bool             m_bEnabled;             // +0x00
    rage::Matrix34 m_camera;               // +0x10  position of the light; it looks along -z
    cameraMatrix44   m_composite;            // +0x50  view * projection
    rage::cmVec4     m_color;                // +0x90  w = intensity
    rage::cmVec4     m_reservedAfterColor;   // +0xA0  only cleared, purpose unknown
    rage::cmVec4     m_reservedBeforeNearClip;  // +0xB0  only cleared, purpose unknown
    float            m_nearClip;             // +0xC0
    float            m_farClip;              // +0xC4
    float            m_fieldOfView;          // +0xC8  vertical, degrees
    float            m_aspectRatio;          // +0xCC
    float            m_depthBias;            // +0xD0
    int32_t          m_set;                  // +0xD4  0 = on the floor and the table, 1 or 2 = of the first or second
                                             //        player on himself
};
static_assert(sizeof(pongShadowCaster) == 0xE0, "pongShadowCaster size");

/** The shadow settings of one level. */
struct pongShadowLevel {
    static constexpr int kMaxCasters = 7;
    static constexpr int kMaxBounds = 4;
    static constexpr int kPlaneCasters = 3;
    /** The casters after the first three: light 0 of players 0 and 1, then light 1 of both. */
    static constexpr int GetPlayerCaster(int player, int light) { return kPlaneCasters + 2 * light + player; }

    pongShadowLevel();                       // @ 0x82144258
    ~pongShadowLevel() {}                    // arrays are stored with their length

    char             m_name[0x100];          // +0x000
    int32_t          m_casterCount;          // +0x100
    int32_t          m_boundsCount;          // +0x104
    pongShadowCaster m_casters[kMaxCasters];    // +0x110
    pongShadowBounds m_bounds[kMaxBounds];   // +0x730  scene, first player, second player, ball
    float            m_blur;                 // +0x7F0
    float            m_selfBlur;             // +0x7F4
};
static_assert(sizeof(pongShadowLevel) == 0x800, "pongShadowLevel size");

/** [vtable @ 0x820346D0] */
class pongShadowMap : public rage::datBase {
public:
    pongShadowMap();                         // @ 0x821444B0
    /** Slot 0 @ 0x82144660, body @ 0x821446B0 */
    ~pongShadowMap() override;

    /** Reads tune/shadows/<name of the level>.txt. @ 0x82144888 */
    void LoadLevel(int level);
    /** Creates the shaders and the textures. @ 0x82144FB0 */
    void Init();
    /** Draws all shadow textures of this frame. @ 0x82145458 */
    void GenerateShadowMaps();

    static constexpr int kPlayerCount = 2;
    static constexpr int kLightCount = 2;
    static constexpr int kFrameCount = 2;
    /** Rows of m_pSelfShadow: a player who is not the nearest one has the row with his number. */
    enum SelfShadowRow { kNearest = 2, kOnlyOne = 3, kRowCount = 4 };
    /** Elements of m_current and m_accumulated: each of the first six has a shadow of one light set. */
    enum BoundsIndex { kFloor = 1, kTable = 4, kPlayers = 7, kBoundsCount = 9 };

    pongShadowLevel*  m_pLevels;             // +0x004
    pongShadowLevel*  m_pLevel;              // +0x008  the current one
    bool              m_bEnabled;            // +0x00C  false with option -noshadowdraw
    pongShadowBounds  m_sceneBounds;         // +0x010  of everything that casts a shadow
    pongShadowBounds  m_shadowBounds;        // +0x040  of the shadows
    pongShadowBounds  m_current[kBoundsCount];        // +0x070  1-3: shadow on the floor of the players and the ball,
                                                      //         4-6: on the table, 7-8: players
    pongShadowBounds  m_accumulated[kBoundsCount];    // +0x220  the same for all lights
    grcRenderTarget*  m_pTable;              // +0x3D0
    grcRenderTarget*  m_pFloor;              // +0x3D4
    grcRenderTarget*  m_pReservedAfterFloor;  // +0x3D8  never created
    grcRenderTarget*  m_pReservedBeforeSelfShadow;  // +0x3DC  never created and not initialised
    grcRenderTarget*  m_pSelfShadow[kRowCount][kLightCount];    // +0x3E0
    uint32_t          m_reservedBeforeTextureVar;  // +0x400  purpose unknown
    FXLHANDLE         m_shadowTextureVar;          // +0x404
    FXLHANDLE         m_shadowDepthTextureVar;            // +0x408
    FXLHANDLE         m_shadowDepth2TextureVar;           // +0x40C
    FXLHANDLE         m_shadowDepthLinearTextureVar;      // +0x410
    FXLHANDLE         m_shadowDepth2LinearTextureVar;     // +0x414
    uint32_t          m_reservedAfterDepthVars;  // +0x418  purpose unknown
    FXLHANDLE         m_shadowmapMiscVar;             // +0x41C  z = depth bias, w = height of the plane, negative
    FXLHANDLE         m_shadowmapShadowColorVar;            // +0x420
    FXLHANDLE         m_shadowmapLightCompositMatrixVar;        // +0x424
    uint32_t          m_reservedAfterCompositeVar;  // +0x428  purpose unknown
    FXLHANDLE         m_shadowPoissonVar;          // +0x42C
    FXLHANDLE         m_intensityMapScaleVar;   // +0x430
    float             m_playerAlpha[kPlayerCount];    // +0x434  used while g_pShell shows its own level
    bool              m_bCastsShadow[kPlayerCount + 1][kFrameCount];    // +0x43C  players and ball, for each frame
    bool              m_bLeavesFloor;        // +0x442  a shadow ends outside of the inner part of the floor
    int32_t           m_selfShadowCount;     // +0x444  number of players that can be seen
    int32_t           m_nearestPlayer;       // +0x448  -1 = none
    uint8_t           m_reservedAfterNearestPlayer[0x14];
    gmBallNode*       m_pBall;               // +0x460

    /** Gives the parameters of a set of casters to the shaders. @ 0x82147228 */
    void SetShaderVars(int set);

private:
    /** @ 0x82145198 */
    void CreateTargets();
    /** light: 0 or 1. The texture that says so if there is no shadow. @ 0x821453C8 */
    grcRenderTarget* GetSelfShadow(int player, int light) const;
    /** The same, for a place where the original has the function expanded. */
    grcRenderTarget* FindSelfShadow(int player, int light) const;
    void UpdateBones();
    void UpdatePlayerLights();
    void UpdateNearestPlayer();
    void ShowTargets();

    /** Draws a depth texture for each caster of a set whose turn it is. pass: 2 = players that are alone, 1 = nearest
     *  player, 0 = the other one. @ 0x8214A348 */
    void DrawSelfShadows(int set, int pass, bool clears);
    /** Draws what casts the shadows of a set. @ 0x8214A980 */
    void DrawCasters(int set, bool drawsFirst, bool drawsSecond, bool drawsBall);
    /** Projects everything on the table or the floor. @ 0x82146468 */
    void DrawPlaneShadows(bool isTable);
    /** @ 0x82146D88 */
    void BlurTable();
    /** @ 0x82147000 */
    void BlurFloor();
    /** Draws a horizontal rectangle with the shader. The original ignores the second argument. @ 0x82147828 */
    void DrawBounds(pongShadowBounds& bounds, bool unused);

    // pong_shadow_bounds.cpp
    /** Boxes of what casts a shadow of a set, in m_pLevel and m_sceneBounds. @ 0x82148E58 */
    void UpdateSceneBounds(int set);
    /** Boxes of the shadows of a caster, in m_current. @ 0x821490A0 */
    void UpdateShadowBounds(int set, const pongShadowCaster& caster);
    /** Box of a shadow on the plane y = limits.y, not larger than limits. @ 0x821493F8 */
    void ProjectBounds(const pongShadowBounds& bounds, const pongShadowCaster& caster, pongShadowBounds& result,
                       const rage::cmVec4& limits);
    /** Aims a caster at the player it belongs to. Returns false if he is not there. @ 0x821486A8 */
    bool AimCaster(pongShadowCaster& caster, const rage::cmVec4& up);
    /** Box of the visible part of a player. Returns whether there is none. set > 0: what is not in view counts if it
     *  casts a shadow into the view. @ 0x82149748 */
    bool UpdatePlayerBounds(int player, pongShadowBounds& bounds, int set);
    /** Cuts off what the camera does not see. Returns false if nothing is left. pDirection: planes that face this way do
     *  not cut. @ 0x82148608 */
    bool ClipBounds(pongShadowBounds& bounds, const rage::cmVec4* pDirection);
    /** The same for any camera. @ 0x821481D8 */
    bool ClipBounds(pongShadowBounds& bounds, const rage::Matrix34& camera, float nearClip, float farClip,
                    float fieldOfView, float aspectRatio, const rage::cmVec4* pDirection);
    /** The six planes of a view. @ 0x821480C0 */
    void GetViewPlanes(float nearClip, float farClip, float fieldOfView, float aspectRatio, rage::cmVec4* pPlanes,
                       float offset);
    /** Cuts a polygon at one plane. @ 0x82147A88 */
    void ClipPolygon(int count, const rage::cmVec4* pPoints, int* pResultCount, rage::cmVec4* pResult,
                     const rage::cmVec4& plane);
    /** Cuts a polygon at all planes. @ 0x82147D18 */
    void ClipPolygon(int count, const rage::cmVec4* pPoints, int* pResultCount, rage::cmVec4* pResult,
                     const rage::cmVec4* pPlanes, const rage::cmVec4* pDirection);
    /** @ 0x82147BF8 */
    void ClipLine(int count, const rage::cmVec4* pPoints, int* pResultCount, rage::cmVec4* pResult,
                  const rage::cmVec4& plane);
    /** @ 0x82147E18 */
    void ClipLine(int count, const rage::cmVec4* pPoints, int* pResultCount, rage::cmVec4* pResult,
                  const rage::cmVec4* pPlanes, const rage::cmVec4* pDirection);
};
TT_ASSERT_OFFSET(pongShadowMap, m_pTable, 0x3D0);
TT_ASSERT_OFFSET(pongShadowMap, m_pBall, 0x460);

static constexpr int kShadowBoneCount = 50;
/** Bone numbers of the ends of the 25 lines that a player consists of here; first element -1 = not known.
 *  @ 0x825C9198 */
extern int32_t g_shadowBones[pongShadowMap::kPlayerCount][kShadowBoneCount];
/** Half the size of the table, and its height. @ 0x825CA480 */
extern const rage::cmVec4 g_shadowTableLimits;

namespace rage {
class grmShaderGroup;
class grmShader;
}
using rage::grmShaderGroup;
using rage::grmShader;
extern grmShaderGroup* g_pShadowShaderGroup;    // @ 0x826063DC
extern grmShader* g_pShadowDepthShader;    // @ 0x826063E0
extern grmShader* g_pShadowMapShader;      // @ 0x826063E4

/** Techniques for the shadows, see grmRegisterVariant. */
extern int32_t g_selfShadowVariant;      // @ 0x825C909C
extern int32_t g_preShadowVariant;       // @ 0x825C90A0
extern int32_t g_netShadowVariant;       // @ 0x825C90A4
extern int32_t g_blurShadowVariant;      // @ 0x825C90A8
extern int32_t g_noBlurShadowVariant;    // @ 0x825C90AC

extern pongShadowMap* g_pShadowMap;  // @ 0x825EB2FC  the ball's visibility of two frames is at +0x440
