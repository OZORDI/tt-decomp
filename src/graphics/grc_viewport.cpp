/**
 * grc_viewport.cpp — Viewports: the part that only the renderer uses
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The matrices themselves are updated in game/camera/camera_viewport.cpp.
 */

#include <cmath>

#include "game/camera/camera_viewport.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_device.hpp"

extern void* g_pHudOverlay;              // @ 0x825EBAA0  the current cameraViewport

static void SetIdentity(cameraMatrix44& matrix) {
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            matrix.m[row][column] = row == column ? 1.0f : 0.0f;
        }
    }
}

/** Leaves w of the axes alone, as the original does. */
static void SetIdentity(rage::cmMatrix34& matrix) {
    for (int row = 0; row < 3; ++row) {
        matrix.m_aRows[row].x = row == 0 ? 1.0f : 0.0f;
        matrix.m_aRows[row].y = row == 1 ? 1.0f : 0.0f;
        matrix.m_aRows[row].z = row == 2 ? 1.0f : 0.0f;
    }
    matrix.m_aRows[3] = {0.0f, 0.0f, 0.0f, 0.0f};
}

/** (x, y, z, w) * matrix */
static void Transform(const float (&vector)[4], const cameraMatrix44& matrix, float (&result)[4]) {
    float sums[4];
    for (int column = 0; column < 4; ++column) {
        sums[column] = vector[0] * matrix.m[0][column] + vector[1] * matrix.m[1][column] +
                       vector[2] * matrix.m[2][column] + vector[3] * matrix.m[3][column];
    }
    for (int column = 0; column < 4; ++column) {
        result[column] = sums[column];
    }
}

/** Matrix that maps -1..1 to the pixels of a window. y points up before and down after it. */
static void SetScreenMatrix(cameraMatrix44& matrix, int x, int y, int width, int height, float minZ) {
    matrix.m[0][0] = static_cast<float>(width >> 1);
    matrix.m[0][1] = 0.0f;
    matrix.m[0][2] = 0.0f;
    matrix.m[0][3] = 0.0f;
    matrix.m[1][0] = 0.0f;
    matrix.m[1][1] = static_cast<float>(-height >> 1);
    matrix.m[1][2] = 0.0f;
    matrix.m[1][3] = 0.0f;
    matrix.m[3][0] = static_cast<float>((width >> 1) + x);
    matrix.m[3][1] = static_cast<float>((height >> 1) + y);
    matrix.m[3][2] = minZ;
    matrix.m[3][3] = 1.0f;
}

/** cameraViewport::cameraViewport @ 0x82152BC0 | size: 0x270 */
cameraViewport::cameraViewport() {
    SetIdentity(m_world34);
    SetIdentity(m_world);
    SetIdentity(m_unk0C0);
    SetIdentity(m_camera);
    SetIdentity(m_cameraToWorld);
    SetIdentity(m_view);
    SetIdentity(m_screen);
    m_width = 0;
    m_height = 0;
    m_fieldOfView = 60.0f;    // @ 0x825C4948
    m_aspectRatio = 0.0f;
    m_nearClip = 1.0f;
    m_farClip = 1000.0f;
    m_scaleX = 1.0f;
    m_scaleY = 1.0f;
    m_offsetX = 0.0f;
    m_offsetY = 0.0f;
    m_unk360 = true;
    // The original updates the screen matrix with a window that is not set yet.
    UpdateScreenMatrix();
    SetWindow(0, 0, m_width, m_height);
}

/** cameraViewport::SetWindow @ 0x82153318 | size: 0x280 */
void cameraViewport::SetWindow(int /*x*/, int /*y*/, int width, int height) {
    int visibleWidth = width > m_width ? m_width : width;
    int visibleHeight = height > m_height ? m_height : height;
    if (visibleWidth < 0) {
        visibleWidth = 0;
    }
    if (visibleHeight < 0) {
        visibleHeight = 0;
    }

    const float screenWidth = static_cast<float>(m_width);
    const float screenHeight = static_cast<float>(m_height);
    m_window = {0.0f / screenWidth, 0.0f / screenHeight, static_cast<float>(visibleWidth) / screenWidth,
                static_cast<float>(visibleHeight) / screenHeight, 0.0f, 1.0f};
    m_fullWindow = {0.0f / screenWidth, 0.0f / screenHeight, static_cast<float>(width) / screenWidth,
                    static_cast<float>(height) / screenHeight, 0.0f, 1.0f};

    SetScreenMatrix(m_screen, 0, 0, visibleWidth, visibleHeight, 0.0f);
    m_screen.m[2][0] = 0.0f;
    m_screen.m[2][1] = 0.0f;
    m_screen.m[2][2] = 1.0f;
    m_screen.m[2][3] = 0.0f;

    // The projection covers the full window, so it is moved and stretched for the visible part.
    if (visibleWidth != 0) {
        const float inverse = 1.0f / static_cast<float>(visibleWidth);
        m_scaleX = static_cast<float>(width) * inverse;
        m_offsetX = static_cast<float>(width - visibleWidth) * inverse;
    } else {
        m_scaleX = 1.0f;
        m_offsetX = 0.0f;
    }
    if (visibleHeight != 0) {
        const float inverse = 1.0f / static_cast<float>(visibleHeight);
        m_scaleY = static_cast<float>(height) * inverse;
        m_offsetY = static_cast<float>(height - visibleHeight) * inverse;
    } else {
        m_scaleY = 1.0f;
        m_offsetY = 0.0f;
    }

    if (m_unk360) {
        UpdatePerspective();
    }
    if (this == g_pHudOverlay) {
        grcDevice_SetViewport(m_window);
    }
}

/** cameraViewport::UpdateScreenMatrix @ 0x82152EE0 | size: 0x190 */
void cameraViewport::UpdateScreenMatrix() {
    if (m_width == g_screenWidth && m_height == g_screenHeight) {
        return;
    }
    const float screenWidth = static_cast<float>(g_screenWidth);
    const float screenHeight = static_cast<float>(g_screenHeight);
    SetScreenMatrix(m_screen, static_cast<int>(m_window.m_x * screenWidth), static_cast<int>(m_window.m_y * screenHeight),
                    static_cast<int>(m_window.m_width * screenWidth), static_cast<int>(m_window.m_height * screenHeight),
                    m_window.m_minZ);
    m_width = g_screenWidth;
    m_height = g_screenHeight;
}

/** cameraViewport::SetOrtho @ 0x82153780 | size: 0x140 */
void cameraViewport::SetOrtho(float left, float right, float bottom, float top, float /*near*/, float far) {
    const float kUnk = 4.0f;    // @ 0x825C90BC, not written
    m_sideNormals[0][0] = left != 0.0f ? kUnk / left : 0.0f;
    m_sideNormals[0][1] = 0.0f;
    m_sideNormals[1][0] = right != 0.0f ? kUnk / right : 0.0f;
    m_sideNormals[1][1] = 0.0f;
    m_topBottomNormals[0][0] = bottom != 0.0f ? kUnk / bottom : 0.0f;
    m_topBottomNormals[0][1] = 0.0f;
    m_topBottomNormals[1][0] = top != 0.0f ? kUnk / top : 0.0f;
    m_topBottomNormals[1][1] = 0.0f;

    const float near = 0.0f;
    m_nearClip = near;
    m_farClip = far;
    m_projection.m[0][0] = m_scaleX * (1.0f / (right - left)) * 2.0f;
    m_projection.m[0][1] = 0.0f;
    m_projection.m[0][2] = 0.0f;
    m_projection.m[0][3] = 0.0f;
    m_projection.m[1][0] = 0.0f;
    m_projection.m[1][1] = m_scaleY * (1.0f / (top - bottom)) * 2.0f;
    m_projection.m[1][2] = 0.0f;
    m_projection.m[1][3] = 0.0f;
    m_projection.m[2][0] = m_offsetX;
    m_projection.m[2][1] = m_offsetY;
    m_projection.m[2][2] = 1.0f / -far;
    m_projection.m[2][3] = 0.0f;
    m_projection.m[3][0] = (left + right) * (1.0f / (left - right));
    m_projection.m[3][1] = (bottom + top) * (1.0f / (bottom - top));
    m_projection.m[3][2] = near / -far;
    m_projection.m[3][3] = 1.0f;
    m_unk360 = false;
    UpdateMatrices();
}

/** Adds the column (0, 0, 0, 1). */
static void SetMatrix(cameraMatrix44& matrix, const rage::cmMatrix34& source) {
    for (int row = 0; row < 4; ++row) {
        matrix.m[row][0] = source.m_aRows[row].x;
        matrix.m[row][1] = source.m_aRows[row].y;
        matrix.m[row][2] = source.m_aRows[row].z;
        matrix.m[row][3] = row == 3 ? 1.0f : 0.0f;
    }
}

/** cameraViewport::SetWorldMatrix @ 0x821538C0 | size: 0x130 */
void cameraViewport::SetWorldMatrix(const rage::cmMatrix34& world, const rage::cmMatrix34& second) {
    m_world34 = world;
    SetMatrix(m_world, m_world34);
    SetMatrix(m_unk0C0, second);
    UpdateMatrices();
}

/** cameraViewport::IsSphereVisible @ 0x82153BF8 | size: 0x120 — pDepth, if given, receives the distance. */
int cameraViewport::IsSphereVisible(float x, float y, float z, float radius, float* pDepth) const {
    const cameraMatrix44& view = m_viewFlippedZ;
    const float viewX = x * view.m[0][0] + y * view.m[1][0] + z * view.m[2][0] + view.m[3][0];
    const float viewY = x * view.m[0][1] + y * view.m[1][1] + z * view.m[2][1] + view.m[3][1];
    const float depth = x * view.m[0][2] + y * view.m[1][2] + z * view.m[2][2] + view.m[3][2];
    if (pDepth != nullptr) {
        *pDepth = depth;
    }
    const bool isVisible = depth + radius - m_nearClip >= 0.0f && m_farClip - (depth - radius) >= 0.0f &&
                           radius - (m_sideNormals[0][0] * viewX + m_sideNormals[0][1] * depth) >= 0.0f &&
                           radius - (m_sideNormals[1][0] * viewX + m_sideNormals[1][1] * depth) >= 0.0f &&
                           radius - (m_topBottomNormals[0][0] * viewY + m_topBottomNormals[0][1] * depth) >= 0.0f &&
                           radius - (m_topBottomNormals[1][0] * viewY + m_topBottomNormals[1][1] * depth) >= 0.0f;
    return isVisible ? kInside : kOutside;
}

/** cameraViewport::TestSphere @ 0x82153D18 | size: 0x1B8 */
int cameraViewport::TestSphere(const float (&sphere)[4]) const {
    const float center[4] = {sphere[0], sphere[1], sphere[2], 1.0f};
    float viewCenter[4];
    Transform(center, m_worldView, viewCenter);

    // The radius grows with the scale of the x axis.
    float radius = sphere[3];
    const float* const pAxis = m_worldView.m[0];
    const float squaredScale = pAxis[0] * pAxis[0] + pAxis[1] * pAxis[1] + pAxis[2] * pAxis[2] + pAxis[3] * pAxis[3];
    if (squaredScale < 0.99999f || squaredScale > 1.00001) {
        radius *= static_cast<float>(sqrt(squaredScale));
    }

    const float depth = -viewCenter[2];
    if (radius + depth < m_nearClip || depth - radius > m_farClip) {
        return kOutside;
    }
    const float left = m_sideNormals[0][0] * viewCenter[0] + m_sideNormals[0][1] * depth;
    const float right = m_sideNormals[1][0] * viewCenter[0] + m_sideNormals[1][1] * depth;
    const float top = m_topBottomNormals[0][0] * viewCenter[1] + m_topBottomNormals[0][1] * depth;
    const float bottom = m_topBottomNormals[1][0] * viewCenter[1] + m_topBottomNormals[1][1] * depth;
    if (left > radius || right > radius || top > radius || bottom > radius) {
        return kOutside;
    }
    if (fabsf(depth - m_nearClip) < radius || fabsf(m_farClip - depth) < radius || fabsf(left) < radius ||
        fabsf(right) < radius || fabsf(top) < radius || fabsf(bottom) < radius) {
        return kIntersects;
    }
    return kInside;
}

/** Sends world, m_unk0C0, world-view, world-view-projection and camera matrix to registers 0 to 19. @ 0x82152E80 */
void game_2E80(void* pViewport) {
    const float* const pMatrices = &static_cast<cameraViewport*>(pViewport)->m_world.m[0][0];
    D3DDevice_SetVertexShaderConstantF(g_pD3DDevice, 0, pMatrices, 20);
    D3DDevice_SetPixelShaderConstantF(g_pD3DDevice, 0, pMatrices, 20);
}

/** Makes the current viewport known to the device. @ 0x82152E30 | size: 0x50 */
void grcViewport_Apply() {
    cameraViewport* const pViewport = static_cast<cameraViewport*>(g_pHudOverlay);
    pViewport->UpdateScreenMatrix();
    game_2E80(pViewport);
    grcDevice_SetViewport(pViewport->m_window);
}

/**
 * grcViewport_ProjectPoint @ 0x821528D8 | size: 0x1A0
 *
 * Position of a point in pixels. Returns 0 if it is behind the camera (then x and y are not set),
 * 1 if it is outside the window, 2 if it is inside.
 */
int grcViewport_ProjectPoint(const float (&point)[3], float& x, float& y, const cameraMatrix44& pointToView,
                             const cameraViewport& viewport) {
    float projected[4] = {point[0], point[1], point[2], 1.0f};
    Transform(projected, pointToView, projected);
    Transform(projected, viewport.m_projection, projected);
    if (!(projected[3] > 0.0f)) {
        return 0;
    }

    const float inverseW = 1.0f / projected[3];
    const cameraViewport::Window& window = viewport.m_window;
    const int width = static_cast<int>(static_cast<float>(viewport.m_width) * window.m_width);
    const int height = static_cast<int>(static_cast<float>(viewport.m_height) * window.m_height);
    const float windowX = (inverseW * projected[0] + 1.0f) * (window.m_width * 0.5f) + window.m_x;
    const float windowY =
        (window.m_height * 0.5f - inverseW * projected[1] * (window.m_height * 0.5f)) + window.m_y;
    x = static_cast<float>(width) * windowX;
    y = static_cast<float>(height) * windowY;
    const bool isInside = windowX >= window.m_x && windowX < window.m_x + window.m_width && windowY >= window.m_y &&
                          windowY < window.m_y + window.m_height;
    return isInside ? 2 : 1;
}
