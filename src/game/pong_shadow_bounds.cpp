/**
 * pong_shadow_bounds.cpp — Where the shadows are, so that no more than necessary is drawn
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cfloat>
#include <cmath>

#include "game/ball/pong_ball.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/data/player_slots.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_shadow_map.hpp"
#include "graphics/grc_matrix.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_inst.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/math/cross_product.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/normalize.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/math/scaled_sum.hpp"

using rage::Matrix34;
using rage::cmVec4;

struct pongBallInstance;
extern "C" pongBallInstance** g_gameBallStatePtr; // @ 0x8271A2F4
extern void* g_pPlayerMgr;          // @ 0x82606430

int32_t g_shadowBones[pongShadowMap::kPlayerCount][kShadowBoneCount] = {{-1}};          // @ 0x825C9198
const cmVec4 g_shadowTableLimits = {0.7612055f, 0.763f, 1.3719535f, 0.0f};              // @ 0x825CA480

static constexpr int kCornerCount = 8;
static constexpr int kPlaneCount = 6;
/** Room for the corners of a rectangle that was cut at six planes. */
static constexpr int kMaxPoints = 16;
static constexpr float kMaxNearClip = 0.1f;

/** The fourth lane is always 0: the refinement of the reciprocal of 2 has 0 there. */
static cmVec4 GetMiddle(const cmVec4& a, const cmVec4& b) {
    return {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f, (a.w + b.w) * 0.0f};
}

/** The smallest box around the points that were added. */
struct PointRange {
    cmVec4 m_min;
    cmVec4 m_max;

    /** Empty. The original does not set the w of both corners. */
    PointRange() : m_min{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f}, m_max{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f} {}
    /** Empty, with `limit` in all four parts. */
    explicit PointRange(float limit) : m_min{limit, limit, limit, limit}, m_max{-limit, -limit, -limit, -limit} {}

    /** The w of the range stays as it is. */
    void Add(const cmVec4& point) {
        AddAxis(m_min.x, m_max.x, point.x);
        AddAxis(m_min.y, m_max.y, point.y);
        AddAxis(m_min.z, m_max.z, point.z);
    }
    cmVec4 GetSize() const { return m_max - m_min; }
    cmVec4 GetCenter() const { return GetMiddle(m_min, m_max); }

private:
    static void AddAxis(float& min, float& max, float value) {
        if (!(min < value)) {
            min = value;
        }
        if (!(max > value)) {
            max = value;
        }
    }
};

/** Takes the w of the point for 1. The w of the result has no meaning: it is the x of the point. */
static cmVec4 TransformPoint(const cmVec4& point, const Matrix34& matrix) {
    const cmVec4* const rows = matrix.m_aRows;
    const cmVec4 place = {point.x, point.y, point.z, 1.0f};
    return {rage::DotProduct4(place, cmVec4{rows[0].x, rows[1].x, rows[2].x, rows[3].x}),
            rage::DotProduct4(place, cmVec4{rows[0].y, rows[1].y, rows[2].y, rows[3].y}),
            rage::DotProduct4(place, cmVec4{rows[0].z, rows[1].z, rows[2].z, rows[3].z}), point.x};
}

static bool HasPlayer(const pongShadowMap& map, int player) {
    return plrPlayerMgr::GetPlayer(player) != nullptr && map.m_bCastsShadow[player][g_phFrameCounter];
}

// ── Boxes ────────────────────────────────────────────────────────────────────────────────────────

/** The corners of a box: nearer face (+z) first, lower edge of a face first. @ 0x82147EF8 | size: 0x1C8 */
void pongGetBoxCorners(cmVec4* pCorners, const cmVec4& center, const cmVec4& size) {
    const cmVec4 half = size * 0.5f;
    for (int i = 0; i < kCornerCount; ++i) {
        pCorners[i].x = center.x + ((i & 1) ? half.x : -half.x);
        pCorners[i].y = center.y + ((i & 2) ? half.y : -half.y);
        pCorners[i].z = center.z + ((i & 4) ? -half.z : half.z);
        pCorners[i].w = center.w;
    }
}

struct AxisRange {
    float m_low, m_high;
};

static float Select(float condition, float ifNotNegative, float ifNegative) {
    return condition >= 0.0f ? ifNotNegative : ifNegative;
}

/** Smallest range that covers both. The comparisons decide what happens to NaN. */
static AxisRange MergeAxis(float centerA, float sizeA, float centerB, float sizeB) {
    const auto rangeOf = [](float center, float size) {
        const float a = center - size * 0.5f;
        const float b = center + size * 0.5f;
        return AxisRange{Select(a - b, b, a), Select(a - b, a, b)};
    };
    const AxisRange a = rangeOf(centerA, sizeA);
    const AxisRange b = rangeOf(centerB, sizeB);
    return {Select(a.m_low - b.m_low, b.m_low, a.m_low), Select(a.m_high - b.m_high, a.m_high, b.m_high)};
}

/** pongShadowBounds::Add @ 0x82143F90 | size: 0x1F0 */
void pongShadowBounds::Add(const cmVec4& center, const cmVec4& size) {
    if (m_size.x <= 0.0f && m_size.y <= 0.0f && m_size.z <= 0.0f) {
        m_center = center;
        m_size = size;
        return;
    }
    const AxisRange x = MergeAxis(m_center.x, m_size.x, center.x, size.x);
    const AxisRange y = MergeAxis(m_center.y, m_size.y, center.y, size.y);
    const AxisRange z = MergeAxis(m_center.z, m_size.z, center.z, size.z);
    const float w = size.w * 0.5f;    // without a meaning, as in the original
    m_size = {x.m_high - x.m_low, y.m_high - y.m_low, z.m_high - z.m_low, w - w};
    m_center = {m_size.x * 0.5f + x.m_low, m_size.y * 0.5f + y.m_low, m_size.z * 0.5f + z.m_low, m_size.w * 0.5f + w};
}

/** pongShadowBounds::Add @ 0x82143F08 | size: 0x84 */
void pongShadowBounds::Add(const pongShadowBounds& other) {
    if (!other.IsEmpty()) {
        Add(other.m_center + other.m_offset, other.m_size);
    }
}

// ── Cutting ──────────────────────────────────────────────────────────────────────────────────────

/** Positive outside. */
static float GetDistance(const cmVec4& plane, const cmVec4& point) {
    return plane.x * point.x + (plane.y * point.y + rage::RoundedProduct(plane.z, point.z)) + plane.w;
}

/** Whether a plane can be left out, see ClipBounds. */
static bool FacesDirection(const cmVec4& plane, const cmVec4* pDirection) {
    return pDirection != nullptr && cmDot3(plane, *pDirection) - plane.w > 0.0f;
}

/** pongShadowMap::ClipPolygon @ 0x82147A88 | size: 0x170 */
void pongShadowMap::ClipPolygon(int count, const cmVec4* pPoints, int* pResultCount, cmVec4* pResult,
                                const cmVec4& plane) {
    *pResultCount = 0;
    cmVec4 previous = pPoints[count - 1];
    for (int i = 0; i < count; ++i) {
        const cmVec4 current = pPoints[i];
        const float currentDistance = GetDistance(plane, current);
        // Summed in another order than the other one, so the two can differ in the last digit for the same point.
        const float previousDistance =
            plane.z * previous.z +
            (plane.x * previous.x + rage::RoundedProduct(plane.y, previous.y)) + plane.w;
        const auto getIntersection = [&] {
            return previous + (current - previous) * (previousDistance / (previousDistance - currentDistance));
        };
        if (currentDistance <= 0.0f) {
            if (!(previousDistance <= 0.0f)) {
                pResult[(*pResultCount)++] = getIntersection();
            }
            pResult[(*pResultCount)++] = current;
        } else if (previousDistance <= 0.0f) {
            pResult[(*pResultCount)++] = getIntersection();
        }
        previous = current;
    }
}

/** pongShadowMap::ClipLine @ 0x82147BF8 | size: 0x120 */
void pongShadowMap::ClipLine(int count, const cmVec4* pPoints, int* pResultCount, cmVec4* pResult,
                             const cmVec4& plane) {
    *pResultCount = count;
    const float startDistance = GetDistance(plane, pPoints[0]);
    const float endDistance = GetDistance(plane, pPoints[1]);
    const auto getIntersection = [&] {
        return pPoints[0] + (pPoints[1] - pPoints[0]) * (startDistance / (startDistance - endDistance));
    };
    if (endDistance <= 0.0f) {
        pResult[0] = startDistance <= 0.0f ? pPoints[0] : getIntersection();
        pResult[1] = pPoints[1];
    } else if (startDistance <= 0.0f) {
        pResult[0] = pPoints[0];
        pResult[1] = getIntersection();
    } else {
        *pResultCount = 0;
    }
}

/** pongShadowMap::ClipPolygon @ 0x82147D18 | size: 0x100 */
void pongShadowMap::ClipPolygon(int count, const cmVec4* pPoints, int* pResultCount, cmVec4* pResult,
                                const cmVec4* pPlanes, const cmVec4* pDirection) {
    cmVec4 points[kMaxPoints];
    for (int i = 0; i < 4; ++i) {
        points[i] = pPoints[i];
    }
    count = 4;
    for (int plane = 0; plane < kPlaneCount; ++plane) {
        if (FacesDirection(pPlanes[plane], pDirection)) {
            continue;
        }
        ClipPolygon(count, points, pResultCount, pResult, pPlanes[plane]);
        count = *pResultCount;
        if (count == 0) {
            break;
        }
        for (int i = 0; i < count; ++i) {
            points[i] = pResult[i];
        }
    }
}

/** pongShadowMap::ClipLine @ 0x82147E18 | size: 0xE0 */
void pongShadowMap::ClipLine(int count, const cmVec4* pPoints, int* pResultCount, cmVec4* pResult,
                             const cmVec4* pPlanes, const cmVec4* pDirection) {
    cmVec4 points[kMaxPoints];
    points[0] = pPoints[0];
    points[1] = pPoints[1];
    count = 2;
    for (int plane = 0; plane < kPlaneCount; ++plane) {
        if (FacesDirection(pPlanes[plane], pDirection)) {
            continue;
        }
        ClipLine(count, points, pResultCount, pResult, pPlanes[plane]);
        count = *pResultCount;
        if (count == 0) {
            break;
        }
        for (int i = 0; i < count; ++i) {
            points[i] = pResult[i];
        }
    }
}

/** pongShadowMap::GetViewPlanes @ 0x821480C0 | size: 0x118 */
void pongShadowMap::GetViewPlanes(float nearClip, float farClip, float fieldOfView, float aspectRatio, cmVec4* pPlanes,
                                  float offset) {
    static constexpr float kDegreesToHalfRadians = 0.008726646f;
    const float vertical = fieldOfView * kDegreesToHalfRadians;
    const float horizontal = vertical * aspectRatio;
    const float cosHorizontal = std::cos(horizontal);
    const float sinHorizontal = std::sin(horizontal);
    const float cosVertical = std::cos(vertical);
    const float sinVertical = std::sin(vertical);
    pPlanes[0] = {0.0f, 0.0f, 1.0f, nearClip};
    pPlanes[1] = {0.0f, 0.0f, -1.0f, -farClip};
    pPlanes[2] = {-cosHorizontal, 0.0f, sinHorizontal, -offset};
    pPlanes[3] = {cosHorizontal, 0.0f, sinHorizontal, -offset};
    pPlanes[4] = {0.0f, -cosVertical, sinVertical, -offset};
    pPlanes[5] = {0.0f, cosVertical, sinVertical, -offset};
}

/** pongShadowMap::ClipBounds @ 0x821481D8 | size: 0x42C */
bool pongShadowMap::ClipBounds(pongShadowBounds& bounds, const Matrix34& camera, float nearClip, float farClip,
                               float fieldOfView, float aspectRatio, const cmVec4* pDirection) {
    static const int s_faces[kPlaneCount][4] = {
        {0, 1, 3, 2}, {4, 5, 7, 6}, {2, 3, 7, 6}, {0, 1, 5, 4}, {0, 2, 6, 4}, {1, 3, 7, 5},
    };    // @ 0x825D4A90

    if (bounds.IsEmpty()) {
        return false;
    }
    cmVec4 corners[kCornerCount];
    pongGetBoxCorners(corners, bounds.m_center, bounds.m_size);
    Matrix34 view = camera;
    grcInvert(view);
    for (cmVec4& corner : corners) {
        corner = TransformPoint(corner, view);
    }
    cmVec4 planes[kPlaneCount];
    GetViewPlanes(Select(kMaxNearClip - nearClip, nearClip, kMaxNearClip), farClip, fieldOfView, aspectRatio, planes,
                  0.0f);

    PointRange range;
    cmVec4 visiblePoints[kMaxPoints];
    int pointCount = 0;
    for (const int (&face)[4] : s_faces) {
        cmVec4 points[4];
        for (int i = 0; i < 4; ++i) {
            points[i] = corners[face[i]];
        }
        int visibleCount = 0;
        ClipPolygon(4, points, &visibleCount, visiblePoints, planes, pDirection);
        pointCount += visibleCount;
        for (int i = 0; i < visibleCount; ++i) {
            visiblePoints[i] = TransformPoint(visiblePoints[i], camera);
            range.Add(visiblePoints[i]);
        }
    }
    if (pointCount == 0) {
        bounds.SetEmpty();
        return false;
    }
    bounds.m_size = range.GetSize();
    bounds.m_center = range.GetCenter();
    return true;
}

/** pongShadowMap::ClipBounds @ 0x82148608 | size: 0x9C */
bool pongShadowMap::ClipBounds(pongShadowBounds& bounds, const cmVec4* pDirection) {
    const cameraViewport& viewport = *pongCameraMgr_GetViewport(g_pCameraMgr);
    const float aspectRatio = viewport.GetAspectRatio();
    const float nearClip = kMaxNearClip - viewport.m_nearClip >= 0.0f ? viewport.m_nearClip : kMaxNearClip;
    return ClipBounds(bounds, viewport.m_camera, nearClip, viewport.m_farClip, viewport.m_fieldOfView, aspectRatio,
                      pDirection);
}

// ── What casts the shadows ───────────────────────────────────────────────────────────────────────

/** pongShadowMap::AimCaster @ 0x821486A8 | size: 0x7B0 */
bool pongShadowMap::AimCaster(pongShadowCaster& caster, const cmVec4& up) {
    static const cmVec4 s_planeMargin = {8.0f, 0.0f, 0.0f, 0.0f};    // @ 0x825CA498  degrees
    static const float s_nearMargin = 0.08f;                         // @ 0x825CA490
    static const float s_farMargin = 0.0f;                           // @ 0x825CA494
    static constexpr float kMinNearClip = 0.2f;
    static constexpr float kRadiansToDoubleDegrees = 114.59155f;

    // One box is used, but the code of the original has loops for several.
    const int player = caster.m_set == 1 ? 1 : 2;
    pongShadowBounds target = m_pLevel->m_bounds[player];
    if (target.IsEmpty()) {
        return false;
    }

    // Looks in the mean direction of the corners.
    cmVec4 corners[kCornerCount];
    pongGetBoxCorners(corners, target.m_center, target.m_size);
    cmVec4 direction = {};
    PointRange range(FLT_MAX);
    for (const cmVec4& corner : corners) {
        direction = direction + rage::NormalizeAsVectorUnit(corner - caster.m_camera.m_aRows[3]);
        range.Add(corner);
    }
    direction = direction * (1.0f / kCornerCount);
    pongShadowBounds bounds;
    bounds.Add(range.GetCenter(), range.GetSize());

    cmVec4* const rows = caster.m_camera.m_aRows;
    rows[2] = rage::NormalizeAsVectorUnit(cmVec4() - direction);
    rows[1] = rage::NormalizeAsVectorUnit(rage::CrossProduct(rows[2], up));
    rows[0] = rage::CrossProduct(rows[2], rows[1]);
    Matrix34 view = caster.m_camera;
    const Matrix34 camera = view;
    grcInvert(view, camera);

    // The view is as large as the box. It is larger for the shadows on the floor.
    pongGetBoxCorners(corners, bounds.m_center, bounds.m_size);
    float horizontalMargin = 0.0f;
    float verticalMargin = 0.0f;
    if (caster.m_set == 0) {
        horizontalMargin = s_planeMargin.x;
        verticalMargin = s_planeMargin.y;
    }
    float fieldOfView = 0.0f;
    float horizontalFieldOfView = 0.0f;
    for (cmVec4& corner : corners) {
        corner = TransformPoint(corner, view);
        const float vertical =
            std::fabs(std::atan2(corner.y, -corner.z) * kRadiansToDoubleDegrees) + verticalMargin;
        const float horizontal =
            std::fabs(std::atan2(corner.x, -corner.z) * kRadiansToDoubleDegrees) + horizontalMargin;
        if (vertical > fieldOfView) {
            fieldOfView = vertical;
        }
        if (horizontal > horizontalFieldOfView) {
            horizontalFieldOfView = horizontal;
        }
    }
    caster.m_fieldOfView = fieldOfView;
    caster.m_aspectRatio = horizontalFieldOfView / fieldOfView;

    if (caster.m_set == 0) {
        bounds.Add(m_sceneBounds);
        ClipBounds(bounds, caster.m_camera, kMaxNearClip, 1000.0f, caster.m_fieldOfView, caster.m_aspectRatio, nullptr);
    }
    pongGetBoxCorners(corners, bounds.m_center, bounds.m_size);
    PointRange depth(FLT_MAX);
    for (const cmVec4& corner : corners) {
        depth.Add(TransformPoint(corner, view));
    }
    const float nearClip = -depth.m_max.z - s_nearMargin;
    caster.m_nearClip = kMinNearClip - nearClip >= 0.0f ? kMinNearClip : nearClip;
    caster.m_farClip = -depth.m_min.z + s_farMargin;
    return true;
}

/** pongShadowMap::UpdateSceneBounds @ 0x82148E58 | size: 0x244 */
void pongShadowMap::UpdateSceneBounds(int set) {
    m_sceneBounds.m_center = cmVec4();
    m_sceneBounds.m_size = cmVec4();
    if (set == 0) {
        const bool showsOwnLevel = pongShowsFrontEndLevel();
        if (!showsOwnLevel && static_cast<const lvlLevelMgr*>(g_pLevelMgr)->m_pTable != nullptr) {
            m_sceneBounds.Add(m_pLevel->m_bounds[0]);
        }
        float radius = 0.0f;
        if (void* const pBallState = *g_gameBallStatePtr) {
            radius = rage::phInst_GetBound(pBallState)->m_radiusAboutCentroid;
        }
        pongShadowBounds& ball = m_pLevel->m_bounds[3];
        const phVec4& position = m_pBall->GetMatrix().row[3];
        ball.m_center = {position.x, position.y, position.z, position.w};
        const float size = radius * 2.0f + 0.1f;
        ball.m_size = {size, size, size, 0.0f};
        m_sceneBounds.Add(ball);
    }
    for (int player = 0; player < kPlayerCount; ++player) {
        if (set == 2 - player) {
            continue;    // the set of the other player
        }
        pongShadowBounds& bounds = m_pLevel->m_bounds[1 + player];
        if (HasPlayer(*this, player)) {
            UpdatePlayerBounds(player, bounds, set);
            m_sceneBounds.Add(bounds);
        } else {
            bounds.SetEmpty();
        }
    }
}

/** pongShadowMap::UpdatePlayerBounds @ 0x82149748 | size: 0xC00 */
bool pongShadowMap::UpdatePlayerBounds(int player, pongShadowBounds& bounds, int set) {
    static constexpr int kBoneLines = kShadowBoneCount / 2;
    static constexpr int kLines = kBoneLines + 4;
    static constexpr float kPlaneOffset = 0.05f;
    static const cmVec4 s_margin = {};                                   // @ 0x82606710  zero
    static const cmVec4 s_lineThickness = {0.16f, 0.1f, 0.16f, 0.0f};

    const bool isSelfShadow = set > 0;
    cmVec4 lightDirection;
    if (isSelfShadow) {
        for (int i = 0; i < m_pLevel->m_casterCount; ++i) {
            if (m_pLevel->m_casters[i].m_set == set) {
                lightDirection = rage::NormalizeAsVectorUnit(m_pLevel->m_casters[i].m_camera.m_aRows[3]);
                break;
            }
        }
    }
    const cmVec4* const pDirection = isSelfShadow ? &lightDirection : nullptr;

    PointRange range(FLT_MAX);
    bool isEmpty = true;
    if (const auto* const pPlayer = plrPlayerMgr::GetPlayer(player)) {
        const AnimSkeleton* const pSkeleton = pPlayer->m_creature->m_skeleton;
        const Matrix34* const pMatrices = reinterpret_cast<const Matrix34*>(pSkeleton->m_boneMatrices);
        const int32_t* const bones = g_shadowBones[player];

        // The player consists of the lines between bones, and four more around head, hips and chest.
        cmVec4 lines[kLines][2];
        for (int i = 0; i < kBoneLines; ++i) {
            lines[i][0] = pMatrices[bones[2 * i]].m_aRows[3];
            lines[i][1] = pMatrices[bones[2 * i + 1]].m_aRows[3];
        }
        const cmVec4* const head = pMatrices[bones[0]].m_aRows;
        const cmVec4* const neck = pMatrices[bones[1]].m_aRows;
        const cmVec4* const pelvis = pMatrices[bones[3]].m_aRows;
        const cmVec4* const spine = pMatrices[bones[6]].m_aRows;
        cmVec4(*const more)[2] = &lines[kBoneLines];
        more[0][0] = head[3] + neck[1] * 0.12f - spine[2] * 0.1f;
        more[0][1] = rage::AddScaled(head[3] + neck[1] * 0.06f, spine[2], 0.08f);
        const cmVec4 hips = pelvis[3] + pelvis[2] * 0.07f - pelvis[1] * 0.15f;
        more[1][0] = hips + pelvis[0] * 0.1f;
        more[1][1] = hips - pelvis[0] * 0.1f;
        const cmVec4 thighs = pelvis[3] + pelvis[2] * 0.07f - pelvis[1] * 0.35f;
        more[2][0] = thighs + pelvis[0] * 0.1f;
        more[2][1] = thighs - pelvis[0] * 0.1f;
        const cmVec4 chest = spine[3] - spine[2] * 0.125f - pelvis[1] * 0.05f;
        more[3][0] = chest + spine[0] * 0.1f;
        more[3][1] = chest - spine[0] * 0.1f;

        const cameraViewport& viewport = *pongCameraMgr_GetViewport(g_pCameraMgr);
        const Matrix34& camera = viewport.m_camera;
        cmVec4 planes[kPlaneCount];
        const float nearClip = kMaxNearClip - viewport.m_nearClip >= 0.0f ? viewport.m_nearClip : kMaxNearClip;
        GetViewPlanes(nearClip, viewport.m_farClip, viewport.m_fieldOfView, viewport.GetAspectRatio(), planes,
                      kPlaneOffset);
        Matrix34 view = camera;
        {
            const Matrix34 cameraCopy = view;    // the corners below use its place again
            grcInvert(view, cameraCopy);
        }

        cmVec4 visible[kMaxPoints];
        int visibleCount = 0;    // not set in the original, but ClipLine always writes it
        for (const cmVec4 (&line)[2] : lines) {
            if (!isSelfShadow) {
                range.Add(line[0]);
                range.Add(line[1]);
                isEmpty = false;
                continue;
            }
            const cmVec4 points[2] = {TransformPoint(line[0], view), TransformPoint(line[1], view)};
            ClipLine(2, points, &visibleCount, visible, planes, pDirection);
            if (visibleCount == 0) {
                continue;
            }
            isEmpty = false;    // even if ClipBounds leaves nothing below
            visible[0] = TransformPoint(visible[0], camera);
            if (visibleCount == 3) {
                // Never happens: a line keeps two ends.
                const cmVec4 difference = visible[0] - visible[1];
                if (rage::RefinedLength(rage::DotProduct3(difference, difference)) < 0.001f) {
                    visible[1] = visible[2];
                }
            }
            visible[1] = TransformPoint(visible[1], camera);
            const cmVec4 extent = visible[0] - visible[1];
            pongShadowBounds box;
            box.m_size = cmVec4{std::fabs(extent.x), std::fabs(extent.y), std::fabs(extent.z), 0.0f} + s_lineThickness;
            box.m_center = GetMiddle(visible[0], visible[1]);
            if (ClipBounds(box, pDirection)) {
                cmVec4 corners[kCornerCount];
                pongGetBoxCorners(corners, box.m_center, box.m_size);
                for (const cmVec4& corner : corners) {
                    range.Add(corner);
                }
            }
        }
    }
    if (isEmpty) {
        bounds.m_center = cmVec4();
        bounds.m_size = cmVec4();
    } else {
        bounds.m_size = range.GetSize() + s_margin;
        bounds.m_center = range.GetCenter();
    }
    bounds.m_offset = cmVec4();
    return isEmpty;
}

// ── Where the shadows are ────────────────────────────────────────────────────────────────────────

/** pongShadowMap::ProjectBounds @ 0x821493F8 | size: 0x350 */
void pongShadowMap::ProjectBounds(const pongShadowBounds& bounds, const pongShadowCaster& caster,
                                  pongShadowBounds& result, const cmVec4& limits) {
    static const cmVec4 s_floorMargin = {0.1f, 0.1f, 0.1f, 0.0f};    // @ 0x825CA420
    static constexpr float kMaxFloorHeight = 0.01f;

    if (bounds.IsEmpty()) {
        result.SetEmpty();
        return;
    }
    cmVec4 corners[kCornerCount];
    pongGetBoxCorners(corners, bounds.m_center + bounds.m_offset, bounds.m_size);
    const cmVec4& light = caster.m_camera.m_aRows[3];
    const float height = light.y - limits.y;
    PointRange range;
    for (const cmVec4& corner : corners) {
        const cmVec4 direction = rage::NormalizeAsVectorUnit(corner - light);
        const float distance = -1.0f / direction.y * height;
        cmVec4 point = rage::AddScaled(light, direction, distance);
        point.y = limits.y;
        range.Add(point);
    }
    range.m_max.x = Select(range.m_max.x - limits.x, limits.x, range.m_max.x);
    range.m_max.z = Select(range.m_max.z - limits.z, limits.z, range.m_max.z);
    range.m_min.x = Select(range.m_min.x - -limits.x, range.m_min.x, -limits.x);
    range.m_min.z = Select(range.m_min.z - -limits.z, range.m_min.z, -limits.z);
    if (range.m_max.x <= range.m_min.x || range.m_max.z <= range.m_min.z) {
        result.SetEmpty();
        return;
    }
    result.m_size = range.GetSize() + (limits.y < kMaxFloorHeight ? s_floorMargin : cmVec4());
    result.m_center = range.GetCenter();
    ClipBounds(result, nullptr);
}

/** pongShadowMap::UpdateShadowBounds @ 0x821490A0 | size: 0x358 */
void pongShadowMap::UpdateShadowBounds(int set, const pongShadowCaster& caster) {
    static constexpr float kInnerX = 3.75f;
    static constexpr float kInnerZ = 6.0f;

    m_shadowBounds.m_center = cmVec4();
    m_shadowBounds.m_size = cmVec4();
    const pongShadowBounds* const casters = &m_pLevel->m_bounds[1];
    if (set == 0) {
        cmVec4 limits = g_shadowTableLimits;
        for (int i = 0; i < 3; ++i) {
            ProjectBounds(casters[i], caster, m_current[kTable + i], limits);
        }
        limits.x = 4.0f;
        limits.y = 0.0f;
        limits.z = 8.0f;
        for (int i = 0; i < 3; ++i) {
            ProjectBounds(casters[i], caster, m_current[kFloor + i], limits);
        }
        for (int i = 0; i < 3; ++i) {
            m_shadowBounds.Add(m_current[kFloor + i]);
        }

        pongShadowBounds visible = m_shadowBounds;
        ClipBounds(visible, nullptr);
        const cmVec4 low = visible.m_center - visible.m_size * 0.5f;
        const cmVec4 high = visible.m_center + visible.m_size * 0.5f;
        m_bLeavesFloor = low.z < -kInnerZ || high.z > kInnerZ || low.x < -kInnerX || high.x > kInnerX;
        return;
    }
    for (int player = 0; player < kPlayerCount; ++player) {
        if (set != 2 - player && HasPlayer(*this, player)) {
            m_current[kPlayers + player] = casters[player];
            ClipBounds(m_current[kPlayers + player], nullptr);
            m_shadowBounds.Add(m_current[kPlayers + player]);
        }
    }
}
