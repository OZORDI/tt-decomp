/**
 * camera_viewport.cpp — Projection and matrices of one view
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "camera_viewport.hpp"

#include <cmath>
#include <cstddef>

#include "rage/animation/anim_math.hpp"

static_assert(offsetof(cameraViewport, m_projection) == 0x240, "cameraViewport::m_projection");
static_assert(offsetof(cameraViewport, m_width) == 0x330, "cameraViewport::m_width");
static_assert(offsetof(cameraViewport, m_topBottomNormals) == 0x374, "cameraViewport::m_topBottomNormals");

// The viewport being drawn. @ 0x825EBAA0
extern void* g_pHudOverlay;

// Sends the matrices of the viewport to the graphics device. Not decompiled.
void game_2E80(void* pViewport);  // @ 0x82152E80

static cameraMatrix44 Multiply(const cameraMatrix44& a, const cameraMatrix44& b) {
    cameraMatrix44 result;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            float sum = 0.0f;
            for (int i = 0; i < 4; ++i) {
                sum += a.m[row][i] * b.m[i][column];
            }
            result.m[row][column] = sum;
        }
    }
    return result;
}

/** Adds the column (0, 0, 0, 1) to a 3x4 matrix. */
static cameraMatrix44 To44(const rage::cmMatrix34& matrix) {
    cameraMatrix44 result;
    for (int row = 0; row < 4; ++row) {
        const rage::cmVec4& source = matrix.m_aRows[row];
        result.m[row][0] = source.x;
        result.m[row][1] = source.y;
        result.m[row][2] = source.z;
        result.m[row][3] = row == 3 ? 1.0f : 0.0f;
    }
    return result;
}

cameraViewport::~cameraViewport() {
    if (g_pHudOverlay == this) {
        g_pHudOverlay = nullptr;
    }
}

/**
 * cameraViewport::GetAspectRatio @ 0x82143E98 | size: 0x74
 *
 * The aspect ratio that was set, or else one derived from the size.
 */
float cameraViewport::GetAspectRatio() const {
    if (m_aspectRatio != 0.0f) {
        return m_aspectRatio;
    }
    if (m_fullWindow.m_height == 0.0f) {
        return 1.0f;
    }
    return static_cast<float>(m_width) * m_fullWindow.m_width / (static_cast<float>(m_height) * m_fullWindow.m_height);
}

/**
 * cameraViewport::UpdateMatrices @ 0x82153070 | size: 0x2A8
 *
 * Updates the combined matrices after a change to one of their parts.
 */
void cameraViewport::UpdateMatrices() {
    m_worldView = Multiply(m_world, m_view);
    m_worldViewProjection = Multiply(m_worldView, m_projection);
    m_worldToScreen = Multiply(m_worldViewProjection, m_screen);

    if (g_pHudOverlay == this) {
        game_2E80(this);
    }
}

/** Normals, in two dimensions, of the two planes at half an angle either side of the view direction. */
static void SetPlaneNormals(float (&normals)[2][2], float halfAngle) {
    const float cosine = std::cos(halfAngle);
    const float sine = std::sin(halfAngle);
    const float scale = 1.0f / std::sqrt(sine * sine + cosine * cosine);
    normals[0][0] = -(scale * cosine);
    normals[0][1] = -(scale * sine);
    normals[1][0] = scale * cosine;
    normals[1][1] = -(scale * sine);
}

/**
 * cameraViewport::UpdatePerspective @ 0x82153598 | size: 0x1E4
 *
 * Builds the projection matrix and the side planes of the view from the field of
 * view, the aspect ratio and the clip distances.
 */
void cameraViewport::UpdatePerspective() {
    constexpr float kDegreesToHalfRadians = 0.008726646f;  // @ 0x82079D28

    const float aspectRatio = GetAspectRatio();
    const float halfVertical = m_fieldOfView * kDegreesToHalfRadians;
    m_tanHalfVertical = std::tan(halfVertical);
    m_tanHalfHorizontal = m_tanHalfVertical * aspectRatio;
    const float halfHorizontal = std::atan(m_tanHalfHorizontal) * 2.0f * 0.5f;

    SetPlaneNormals(m_sideNormals, halfHorizontal);
    SetPlaneNormals(m_topBottomNormals, halfVertical);

    const float cotangent = 1.0f / m_tanHalfVertical;
    const float depthScale = m_farClip / (m_nearClip - m_farClip);
    m_projection = {};
    m_projection.m[0][0] = cotangent / aspectRatio * m_scaleX;
    m_projection.m[1][1] = m_scaleY * cotangent;
    m_projection.m[2][0] = m_offsetX;
    m_projection.m[2][1] = m_offsetY;
    m_projection.m[2][2] = depthScale;
    m_projection.m[2][3] = -1.0f;
    m_projection.m[3][2] = depthScale * m_nearClip;
    UpdateMatrices();
}

void cameraViewport::SetPerspective(float fieldOfView, float aspectRatio, float nearClip, float farClip) {
    m_fieldOfView = fieldOfView;
    m_unk360 = true;
    m_aspectRatio = aspectRatio;
    m_nearClip = nearClip;
    m_farClip = farClip;
    UpdatePerspective();
}

/** cameraViewport::SetCameraMatrix @ 0x821539F0 | size: 0x204 */
void cameraViewport::SetCameraMatrix(const rage::cmMatrix34* pMatrix) {
    m_camera = *pMatrix;
    m_cameraToWorld = To44(*pMatrix);

    rage::cmMatrix34 inverse;
    Matrix_InvertOrthonormal(&inverse.m_aRows[0].x, &pMatrix->m_aRows[0].x);
    m_view = To44(inverse);
    m_viewFlippedZ = m_view;
    for (auto& row : m_viewFlippedZ.m) {
        row[2] = -row[2];
    }
    UpdateMatrices();
}

struct AspectMode {
    int32_t     m_mode;
    const char* m_pName;
    float       m_ratio;
};
static const AspectMode s_modes[] = {  // @ 0x825CB75C
    {0, "1:1", 1.0f},
    {1, "4:3", 1.3333334f},
    {2, "8:7", 1.1428572f},
    {3, "16:9", 1.7777778f},
};

int FindAspectMode(float aspectRatio) {
    for (const AspectMode& mode : s_modes) {
        if (std::fabs(aspectRatio - mode.m_ratio) < 0.001f) {
            return mode.m_mode;
        }
    }
    return -1;
}

/** GetDisplayAspectRatio @ 0x82228EA0 | size: 0x90 */
float GetDisplayAspectRatio(const displaySettings* pSettings) {
    for (const AspectMode& mode : s_modes) {
        if (mode.m_mode == pSettings->m_aspectMode) {
            return pSettings->m_aspectScale * mode.m_ratio;
        }
    }
    // The original divides the int at 0x825C9014 (1 in the image) by itself here.
    return pSettings->m_aspectScale;
}
