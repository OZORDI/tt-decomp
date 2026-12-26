/**
 * fx_light_shaft_beam.cpp — A shaft of light in the air
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/fx_light_shaft_beam.hpp"

#include <cmath>
#include <cstddef>

#include "graphics/fx_light_shaft.hpp"
#include "graphics/fx_light_shaft_tune.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_matrix.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "physics/ph_segment_tests.hpp"
#include "platform/layout.h"
#include "rage/animation/anim_math.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/random.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "rage/misc/rage_cm_types.hpp"

using rage::Matrix34;
using rage::cmVec4;
using rage::RoundedProduct;

extern void* g_pHudOverlay;                                         // @ 0x825EBAA0  the current cameraViewport
extern float g_gameTime;                                            // @ 0x825CAECC  seconds
extern void ph_BuildRotationMatrixX(void* outMatrix, float angle);  // @ 0x820C3F10
extern void ph_BuildRotationMatrixY(void* outMatrix, float angle);  // @ 0x820C3F98

TT_ASSERT_OFFSET(fxLightShaft, m_pTune, 0x338);
TT_ASSERT_SIZE(fxLightShaft, 0x350);

// Random numbers that every new shaft fills again. Nothing reads them.
constexpr int kNoiseCount = 128;
float  g_lightShaftReservedAmounts[kNoiseCount];  // @ 0x82602600  0 to 0.25
cmVec4 g_lightShaftReservedSmallOffsets[kNoiseCount];  // @ 0x8262F710
cmVec4 g_lightShaftReservedOffsets[kNoiseCount];  // @ 0x8262FF10

namespace {

constexpr float kPi = 3.14159274f;
constexpr float kNearClip = 0.01f;
constexpr float kFarClip = 3.0f;
constexpr cmVec4 kUpY = {0.0f, 1.0f, 0.0f, 0.0f};       // @ 0x825CB7A0
constexpr cmVec4 kUpZ = {0.0f, 0.0f, 1.0f, 0.0f};       // @ 0x825CB7B0

/** The pattern of the dust is seen four times, in different sizes and motions. */
constexpr int kNoiseLayerCount = 4;
constexpr float kNoiseMoveSpeeds[kNoiseLayerCount] = {0.14f, 0.2f, -0.01f, 0.3f};       // @ 0x825C2E80
constexpr float kNoiseSizes[kNoiseLayerCount] = {0.125f, 0.125f, 0.125f, 0.125f};       // @ 0x825C2E90
constexpr float kNoiseTurnSpeeds[kNoiseLayerCount] = {};                                // @ 0x82606674
constexpr float kNoiseSpeed = 0.05f;

const cameraViewport& GetViewport() {
    return *static_cast<const cameraViewport*>(g_pHudOverlay);
}

/** From -1 to 1. */
float RandomSigned() {
    return g_random.GetSteps() * 2.38418579e-07f - 1.0f;
}

/** The unit vector that is upright on both, or zero if they are parallel. */
cmVec4 NormalizedCross(const cmVec4& a, const cmVec4& b) {
    const phVec4 normal = phNormalize3(phCross3({a.x, a.y, a.z, a.w}, {b.x, b.y, b.z, b.w}));
    return {normal.x, normal.y, normal.z, normal.w};
}

cameraMatrix44 MakeIdentity44() {
    return {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
}

cameraMatrix44 ToMatrix44(const Matrix34& matrix) {
    cameraMatrix44 result;
    for (int row = 0; row < 4; ++row) {
        const cmVec4& source = matrix.m_aRows[row];
        result.m[row][0] = source.x;
        result.m[row][1] = source.y;
        result.m[row][2] = source.z;
        result.m[row][3] = row == 3 ? 1.0f : 0.0f;
    }
    return result;
}

cameraMatrix44 Inverse(const cameraMatrix44& matrix) {
    cameraMatrix44 result;
    phMat44_Inverse(reinterpret_cast<phMat44*>(&result), reinterpret_cast<const phMat44*>(&matrix));
    return result;
}

/** Turns the axes of a matrix, but not its translation. Each lane is one vmsum3fp, so it is rounded once.
    w has no meaning; the merge of the lanes leaves x of the old axis there. */
void RotateAxes(Matrix34& matrix, const Matrix34& rotation) {
    const cmVec4* const rows = rotation.m_aRows;
    for (int row = 0; row < 3; ++row) {
        cmVec4& axis = matrix.m_aRows[row];
        const cmVec4 old = axis;
        axis = {rage::DotProduct3(old, cmVec4{rows[0].x, rows[1].x, rows[2].x, 0.0f}),
                rage::DotProduct3(old, cmVec4{rows[0].y, rows[1].y, rows[2].y, 0.0f}),
                rage::DotProduct3(old, cmVec4{rows[0].z, rows[1].z, rows[2].z, 0.0f}), old.x};
    }
}

/** One lane of a transformed point. The vector unit of the console rounds only the sum, so the products stay doubles. */
float TransformLane(const cmVec4& point, float x, float y, float z, float offset) {
    return static_cast<float>(static_cast<double>(point.x) * x + static_cast<double>(point.y) * y +
                              static_cast<double>(point.z) * z + offset);
}

/** The w of the result has no meaning; the original leaves the x of `point` there. */
cmVec4 TransformPoint(const cmVec4& point, const Matrix34& matrix) {
    const cmVec4* const rows = matrix.m_aRows;
    return {TransformLane(point, rows[0].x, rows[1].x, rows[2].x, rows[3].x),
            TransformLane(point, rows[0].y, rows[1].y, rows[2].y, rows[3].y),
            TransformLane(point, rows[0].z, rows[1].z, rows[2].z, rows[3].z), point.x};
}

/** Matrix of something at `position` whose -z axis points along `direction`. */
Matrix34 LookAlong(const cmVec4& position, const cmVec4& direction, const cmVec4& up) {
    Matrix34 result;
    Matrix_LookAlong(&result.m_aRows[0].x, &direction.x, &up.x);
    result.m_aRows[3] = position;
    return result;
}

/** The corners of a square with sides of 2, one unit along the beam. */
void SetSquare(cmVec4* pCorners) {
    static constexpr float kCorners[fxLightShaft::kCornerCount][2] = {
        {-1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f}};
    for (int i = 0; i < fxLightShaft::kCornerCount; ++i) {
        pCorners[i].x = kCorners[i][0];
        pCorners[i].y = kCorners[i][1];
        pCorners[i].z = 1.0f;
    }
}

rmcDrawable* LoadModel(const char* pFolder) {
    rmcDrawable* const pModel = new rmcDrawable;
    fiAssetManager_PushFolder(&g_assetManager, pFolder);
    pModel->Load("entity", nullptr, true);
    --g_assetManager.m_folderDepth;
    return pModel;
}

}  // namespace

// ── Projection ──────────────────────────────────────────────────────────────

/**
 * fxLightProjection::Set @ 0x8237A510 | size: 0x258
 *
 * All callers ask for clip planes at 0.01 and 3. The compiler has put these
 * into the original, which does not read the two parameters.
 */
void fxLightProjection::Set(const cmVec4& position, const cmVec4& target, const cmVec4& up, float width, float height,
                            float nearClip, float farClip, bool isOrtho) {
    m_position = position;
    m_target = target;
    m_up = up;
    m_fieldOfView = std::atan(height) * 2.0f;
    m_lightToWorld = ToMatrix44(LookAlong(position, target - position, kUpZ));

    const float depth = nearClip - farClip;
    m_projection = {};
    if (isOrtho) {
        m_projection.m[0][0] = 1.0f / (width + width) * 2.0f;
        m_projection.m[1][1] = 1.0f / (height + height) * 2.0f;
        m_projection.m[2][2] = 1.0f / depth;
        m_projection.m[3][2] = nearClip / depth;
        m_projection.m[3][3] = 1.0f;
    } else {
        // Not the cotangent of half the angle, which would be exact.
        const float scale = 1.0f / m_fieldOfView;
        m_projection.m[0][0] = scale / (width / height);
        m_projection.m[1][1] = scale;
        m_projection.m[2][2] = farClip / depth;
        m_projection.m[2][3] = -1.0f;
        m_projection.m[3][2] = nearClip * farClip / depth;
    }
}

// ── Shaft ───────────────────────────────────────────────────────────────────

/** fxLightShaft::fxLightShaft @ 0x8237A768 | size: 0x568 */
fxLightShaft::fxLightShaft() {
    for (int i = 0; i < kNoiseCount; ++i) {
        g_lightShaftReservedOffsets[i].z = 0.0f;
        g_lightShaftReservedOffsets[i].y = RandomSigned() * 2.0f;
        g_lightShaftReservedOffsets[i].x = RandomSigned();
        g_lightShaftReservedSmallOffsets[i].z = 0.0f;
        g_lightShaftReservedSmallOffsets[i].y = RandomSigned() * 0.001f;
        g_lightShaftReservedSmallOffsets[i].x = RandomSigned() * 0.001f;
        g_lightShaftReservedAmounts[i] = g_random.GetSteps() * 2.98023224e-08f;
    }

    m_world.Identity();
    Matrix34 rotation;
    ph_BuildRotationMatrixX(&rotation, kPi / 2.0f);
    RotateAxes(m_world, rotation);
    m_world.m_aRows[3].x = 0.0f;
    m_world.m_aRows[3].y = 9.4f;
    m_world.m_aRows[3].z = 0.0f;

    m_isVisible = true;
    m_drawsEdges = false;
    m_isCameraFrozen = false;
    m_isClipped = true;
    m_isMono = false;
    m_reservedFlag = true;
    m_reservedBeforeWorld[0] = 0.75f;
    m_reservedBeforeWorld[1] = 0.75f;
    m_reservedBeforeWorld[2] = 1.0f;
    m_reservedBeforeWorld[3] = 0.3f;
    m_camera.Identity();
    m_pNearCorners = m_corners[0];
    m_pFarCorners = m_corners[1];

    grmModel::s_createsSpheres = false;
    m_pPlanes = LoadModel("props/light_shaft");
    m_pSinglePlane = LoadModel("props/light_shaft_single");
    grmModel::s_createsSpheres = true;

    // The original reads m_ortho of the settings here, but m_pTune is not set yet. Draw does this again.
    m_pTune = nullptr;
    const cmVec4& position = m_world.m_aRows[3];
    m_projection.Set(position, position + m_world.m_aRows[2] * 3.0f, cmVec4{}, 1.0f, 1.0f, kNearClip, kFarClip, false);

    m_pCookies[0] = g_pGrcTextureFactory->Create("fx/tex/fx_dot");
    m_pCookies[1] = g_pGrcTextureFactory->Create("fx/tex/fx_square");
    m_pNoise = g_pGrcTextureFactory->Create("fx/tex/fx_noiseoctaves");
    m_pDustSpeck = g_pGrcTextureFactory->Create("fx/tex/fx_dustspeck");
}

/** fxLightShaft::~fxLightShaft @ 0x8237ACD0 | size: 0x94 */
fxLightShaft::~fxLightShaft() {
    m_pDustSpeck->Release();
    m_pNoise->Release();
    m_pCookies[0]->Release();
    m_pCookies[1]->Release();
    delete m_pSinglePlane;
    delete m_pPlanes;
}

/** fxLightShaft::SetClipPlanes @ 0x8237AD68 | size: 0x154 */
void fxLightShaft::SetClipPlanes() {
    const cmVec4* const pNear = m_corners[0];
    const cmVec4* const pFar = m_corners[1];
    const auto setSide = [this](int side, const cmVec4& a, const cmVec4& b, const cmVec4& c) {
        phPlane_FromPoints(reinterpret_cast<phVec4*>(&m_sides[side]), reinterpret_cast<const phVec4*>(&a),
                           reinterpret_cast<const phVec4*>(&b), reinterpret_cast<const phVec4*>(&c));
    };
    setSide(0, pNear[0], pNear[2], pNear[1]);
    setSide(1, pNear[1], pNear[2], pFar[1]);
    setSide(2, pNear[0], pNear[1], pFar[1]);
    setSide(3, pNear[0], pFar[3], pNear[3]);
    setSide(4, pNear[3], pFar[2], pNear[2]);
    setSide(5, pFar[0], pFar[1], pFar[2]);

    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    grcState_FlushIfNeeded();
    for (int i = 0; i < kSideCount; ++i) {
        m_sides[i].w *= -1.0f;
        grcDevice_SetClipPlane(i, *reinterpret_cast<const FXLConstant*>(&m_sides[i]));
    }
    if (m_isClipped) {
        grcDevice_SetClipPlaneEnable((1 << kSideCount) - 1);
    }
}

/** fxLightShaft::UpdateCorners @ 0x8237AEC0 | size: 0x35C */
void fxLightShaft::UpdateCorners() {
    SetSquare(m_pNearCorners);
    SetSquare(m_pFarCorners);
    m_center = {};
    const cmVec4 nearSize = m_pTune->m_nearSize;
    const cmVec4 farSize = m_pTune->m_farSize;
    for (int i = 0; i < kCornerCount; ++i) {
        cmVec4& nearCorner = m_pNearCorners[i];
        cmVec4& farCorner = m_pFarCorners[i];
        nearCorner = TransformPoint({nearCorner.x * nearSize.x, nearCorner.y * nearSize.y, nearCorner.z * nearSize.z},
                                    m_world);
        farCorner = TransformPoint({farCorner.x * farSize.x, farCorner.y * farSize.y, farCorner.z * farSize.z},
                                   m_world);
    }

    if (m_pTune->m_alignNearClipPlaneToXAxis) {
        // Moves the corners along the edges of the beam until they have the x of the first one.
        for (int i = 1; i < kCornerCount; ++i) {
            cmVec4& corner = m_pNearCorners[i];
            const float part = std::fabs((corner.x - m_pNearCorners[0].x) / (corner.x - m_pFarCorners[i].x));
            corner = corner + (m_pFarCorners[i] - corner) * part;
        }
    }

    for (int i = 0; i < kCornerCount; ++i) {
        m_center = m_center + m_pNearCorners[i];
        m_center = m_center + m_pFarCorners[i];
    }
    // The division of the original leaves a zero in the fourth lane.
    const float share = 1.0f / (2 * kCornerCount);
    m_center = {m_center.x * share, m_center.y * share, m_center.z * share, m_center.w * 0.0f};
}

/** fxLightShaft::DrawEdges @ 0x8237B220 | size: 0x218 */
void fxLightShaft::DrawEdges() const {
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);
    g_grcImmediateColor = 0xFFFFFFFF;
    for (const cmVec4* const pCorners : {m_pNearCorners, m_pFarCorners}) {
        grcBegin(grcdmLineStrip, kCornerCount + 1);
        for (int i = 0; i <= kCornerCount; ++i) {
            grcVertex3(&pCorners[i % kCornerCount].x);
        }
        grcEnd();
    }
    grcBegin(grcdmLines, 2 * kCornerCount);
    for (int i = 0; i < kCornerCount; ++i) {
        grcVertex3(&m_pNearCorners[i].x);
        grcVertex3(&m_pFarCorners[i].x);
    }
    grcEnd();
}

/** fxLightShaft::UpdateBounds @ 0x8237B438 | size: 0x3A8 */
void fxLightShaft::UpdateBounds() {
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(m_world, m_world);
    const cameraMatrix44 view = Inverse(ToMatrix44(m_camera));

    float low[3] = {100000.0f, 100000.0f, 100000.0f};
    float high[3] = {-100000.0f, -100000.0f, -100000.0f};
    for (const cmVec4 (&corners)[kCornerCount] : m_corners) {
        for (int i = 0; i < kCornerCount; ++i) {
            const cmVec4& corner = corners[i];
            for (int axis = 0; axis < 3; ++axis) {
                // The original adds the products in another order for the first corner, which decides how they are rounded.
                const float turned = i == 0 ? RoundedProduct(corner.z, view.m[2][axis]) + corner.x * view.m[0][axis] +
                                                  corner.y * view.m[1][axis]
                                            : RoundedProduct(corner.y, view.m[1][axis]) + corner.x * view.m[0][axis] +
                                                  corner.z * view.m[2][axis];
                const float value = turned + view.m[3][axis];
                if (value < low[axis]) {
                    low[axis] = value;
                }
                if (value > high[axis]) {
                    high[axis] = value;
                }
            }
        }
    }
    m_boundsMin = {low[0], low[1], low[2], 0.0f};
    m_boundsMax = {high[0], high[1], high[2], 0.0f};
}

/** fxLightShaft::SetMatrices @ 0x8237B7E0 | size: 0x698 */
void fxLightShaft::SetMatrices(const Matrix34& plane) {
    const cmVec4& position = m_world.m_aRows[3];
    m_projection.Set(position, position + m_world.m_aRows[2] * 3.0f, cmVec4{}, m_pTune->m_spotlightWidth,
                     m_pTune->m_spotlightHeight, kNearClip, kFarClip, m_pTune->m_ortho);

    // From -1 ... 1 to the coordinates of a texture.
    const cameraMatrix44 toTexture = {
        {{0.5f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.5f, 0.0f}, {0.5f, 0.5f, 0.5f, 1.0f}}};
    const cameraMatrix44 world = ToMatrix44(plane);

    cameraMatrix44 toCookie = MakeIdentity44();
    const cameraMatrix44 worldToLight = Inverse(m_projection.m_lightToWorld);
    grcMultiply(toCookie, world);
    grcMultiply(toCookie, worldToLight);
    grcMultiply(toCookie, m_projection.m_projection);
    grcMultiply(toCookie, toTexture);

    const fxLightShaftMgr& manager = *static_cast<const fxLightShaftMgr*>(g_pLightShaftMgr);
    const auto setMatrix = [&manager](FXLHANDLE var, const cameraMatrix44& matrix) {
        if (var != 0) {
            manager.m_pShader->m_effect.SetMatrix(var, reinterpret_cast<const FXLConstant*>(&matrix));
        }
    };
    setMatrix(manager.m_lightProjMtxVar, toCookie);
    setMatrix(manager.m_worldMtxVar, world);

    for (int i = 0; i < kNoiseLayerCount; ++i) {
        Matrix34 noise;
        noise.Identity();
        for (int row = 0; row < 3; ++row) {
            noise.m_aRows[row] = noise.m_aRows[row] * kNoiseSizes[i];
        }
        const float angle = std::fmod(static_cast<double>(kNoiseTurnSpeeds[i] * g_gameTime * kNoiseSpeed),
                                      static_cast<double>(kPi));
        const float offset = std::fmod(static_cast<double>(kNoiseMoveSpeeds[i] * g_gameTime * kNoiseSpeed), 1.0);
        Matrix34 rotation;
        ph_BuildRotationMatrixY(&rotation, angle);
        RotateAxes(noise, rotation);
        noise.m_aRows[3] = {0.5f, offset, 0.5f, 1.0f};

        const cmVec4& cameraPosition = GetViewport().m_camera.m_aRows[3];
        const Matrix34 toPlane = LookAlong(cameraPosition, plane.m_aRows[3] - cameraPosition, kUpY);
        cameraMatrix44 toNoise = MakeIdentity44();
        const cameraMatrix44 worldToPlane = Inverse(ToMatrix44(toPlane));
        grcMultiply(toNoise, world);
        grcMultiply(toNoise, worldToPlane);
        grcMultiply(toNoise, m_projection.m_projection);
        grcMultiply(toNoise, ToMatrix44(noise));
        setMatrix(manager.m_lightProjMtxSVars[i], toNoise);
    }
}

/**
 * fxLightShaft::Draw @ 0x8237BE78 | size: 0xA24
 *
 * The shaft fades out within three meters as the camera comes close to it.
 */
void fxLightShaft::Draw() {
    if (!m_isVisible) {
        return;
    }
    const cameraViewport& viewport = GetViewport();
    if (!m_isCameraFrozen) {
        m_camera = viewport.m_camera;
    }

    m_world = m_pTune->m_matrix;
    const cmVec4 direction = m_pTune->m_lookAtPos - m_world.m_aRows[3];
    Matrix_LookAlong(&m_world.m_aRows[0].x, &direction.x, &kUpZ.x);
    m_world.m_aRows[2] = m_world.m_aRows[2] * -1.0f;
    m_world.m_aRows[0] = m_world.m_aRows[0] * -1.0f;
    const cmVec4& position = m_world.m_aRows[3];
    m_projection.Set(position, rage::AddScaled(position, m_world.m_aRows[2], 3.0f), cmVec4{}, m_pTune->m_spotlightWidth,
                     m_pTune->m_spotlightHeight, kNearClip, kFarClip, m_pTune->m_ortho);
    UpdateCorners();
    UpdateBounds();
    if (m_drawsEdges) {
        DrawEdges();
    }
    SetClipPlanes();

    // The planes face the camera and are as large as the beam looks from there.
    cmVec4 axisX;
    cmVec4 axisY;
    cmVec4 axisZ;
    if (m_pTune->m_fullBillboard) {
        axisX = m_camera.m_aRows[0];
        axisY = m_camera.m_aRows[1];
        axisZ = m_camera.m_aRows[2];
    } else {
        axisY = kUpY;
        axisX = NormalizedCross(axisY, m_camera.m_aRows[2]);
        axisZ = NormalizedCross(axisX, axisY);
    }
    const cmVec4 size = m_boundsMax - m_boundsMin;
    Matrix34 plane = {{axisX * size.x, axisY * size.y, axisZ * size.z, m_center}};
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrix, g_identityMatrix);

    const fxLightShaftMgr& manager = *static_cast<const fxLightShaftMgr*>(g_pLightShaftMgr);
    g_pGrmOverrideShader = manager.m_pShader;
    const float distanceX = viewport.m_camera.m_aRows[3].x - m_center.x;
    const float distanceZ = viewport.m_camera.m_aRows[3].z - m_center.z;
    const float distance = std::sqrt(distanceZ * distanceZ + rage::RoundedProduct(distanceX, distanceX));
    const cmVec4& farSize = m_pTune->m_farSize;
    const float radius = std::sqrt(farSize.y * farSize.y + farSize.x * farSize.x);
    float opacity = (distance - (radius < 8.0f ? 8.0f : radius)) * (1.0f / 3.0f);
    opacity = opacity >= 0.0f ? opacity : 0.0f;
    opacity = opacity >= 1.0f ? 1.0f : opacity;

    if (opacity > 0.0f) {
        grcEffect& effect = manager.m_pShader->m_effect;
        const auto setVar = [&effect](FXLHANDLE var, const auto& value) {
            if (var != 0) {
                effect.SetVar(var, value);
            }
        };
        setVar(manager.m_lightPosVar, reinterpret_cast<const FXLConstant&>(position));
        if (manager.m_projMatVar != 0) {
            effect.SetMatrix(manager.m_projMatVar, reinterpret_cast<const FXLConstant*>(&viewport.m_projection));
        }
        setVar(manager.m_cookieTexVar, m_pCookies[m_pTune->m_useSquareCookie]);
        setVar(manager.m_noiseTexVar, m_pNoise);
        setVar(manager.m_lightFalloffDistVar, farSize.z);
        setVar(manager.m_lightFalloffExpVar, m_pTune->m_lightFalloffExp);
        setVar(manager.m_sampleColorModVar, m_pTune->m_sampleColorMod * opacity);
        setVar(manager.m_ptxColorModVar, reinterpret_cast<const FXLConstant&>(m_pTune->m_ptxColorMod));
        setVar(manager.m_noiseScaleVar, m_pTune->m_noiseScale);

        constexpr int kAllChannels = 0xF;
        constexpr int kPassCount = 4;
        if (m_pTune->m_useSinglePlane) {
            setVar(manager.m_isMonoVar, false);
            grcSetState(grcsColorWrite, kAllChannels);
            SetMatrices(plane);
            m_pSinglePlane->Draw(plane, 0, 0, nullptr);
        } else {
            setVar(manager.m_isMonoVar, m_isMono);
            if (!m_isMono) {
                grcSetState(grcsColorWrite, kAllChannels);
            }
            const cmVec4 step = axisZ * size.z * 0.025f;
            for (int i = 0; i < kPassCount; ++i) {
                if (m_isMono) {
                    grcSetState(grcsColorWrite, 1 << i);
                }
                plane.m_aRows[3] = plane.m_aRows[3] + step;
                SetMatrices(plane);
                m_pPlanes->Draw(plane, 0, 0, nullptr);
            }
        }
    }
    g_pGrmOverrideShader = nullptr;
    grcDevice_SetClipPlaneEnable(0);
}
