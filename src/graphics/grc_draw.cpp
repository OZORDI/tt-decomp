/**
 * grc_draw.cpp — Lines and simple shapes, drawn with grcBegin and grcEnd
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_draw.hpp"

#include <cmath>

#include "game/camera/camera_viewport.hpp"
#include "graphics/grc_immediate.hpp"

extern void* g_pHudOverlay;    // @ 0x825EBAA0  the current cameraViewport

/** grcVertex3f @ 0x8214AC78 | size: 0x9C */
void grcVertex3f(float x, float y, float z) {
    grcImmediateState& state = g_grcImmediate;
    if (state.m_wantedCount == 0 || state.m_pNextVertex != nullptr) {
        grcImmediateVertex& vertex = *state.m_pNextVertex++;
        vertex.m_position[0] = x;
        vertex.m_position[1] = y;
        vertex.m_position[2] = z;
        vertex.m_normal[0] = state.m_normalX;
        vertex.m_normal[1] = state.m_normalY;
        vertex.m_normal[2] = state.m_normalZ;
        vertex.m_color = g_grcImmediateColor;
        vertex.m_u = state.m_u;
        vertex.m_v = state.m_v;
    }
    ++state.m_vertexCount;
}

/** grcDrawLine @ 0x82152568 | size: 0x90 */
void grcDrawLine(const rage::cmVec4& start, const rage::cmVec4& end, uint32_t color) {
    grcBegin(grcdmLines, 2);
    g_grcImmediateColor = color;
    grcVertex3f(start.x, start.y, start.z);
    grcVertex3f(end.x, end.y, end.z);
    grcEnd();
}

/** grcDrawCircle @ 0x82152788 | size: 0x150 */
void grcDrawCircle(float radius, const rage::cmVec4& center, const rage::cmVec4& axisX, const rage::cmVec4& axisY) {
    const int kPointCount = 12;
    const float kStep = 0.5711987f;    // 2 * pi / 11, so the last point is the first one again
    grcBegin(grcdmLineStrip, kPointCount);
    for (int i = 0; i < kPointCount; ++i) {
        const float angle = static_cast<float>(i) * kStep;
        const float x = static_cast<float>(cos(angle)) * radius;
        const float y = static_cast<float>(sin(angle)) * radius;
        grcVertex3f(axisY.x * y + axisX.x * x + center.x, axisY.y * y + axisX.y * x + center.y,
                    axisY.z * y + axisX.z * x + center.z);
    }
    grcEnd();
}

/** grcDrawBox @ 0x821525F8 | size: 0x190 */
void grcDrawBox(const rage::cmVec4& size, const rage::cmMatrix34& matrix, uint32_t color) {
    const float x = size.x * 0.5f;
    const float y = size.y * 0.5f;
    const float z = size.z * 0.5f;
    const float corners[8][3] = {
        {-x, -y, -z}, {x, -y, -z}, {x, y, -z}, {-x, y, -z},
        {-x, -y, z},  {x, -y, z},  {x, y, z},  {-x, y, z},
    };
    static const uint8_t kBoxEdges[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0},    // back
        {0, 4}, {1, 5}, {2, 6}, {3, 7},    // from back to front
        {4, 5}, {5, 6}, {6, 7}, {7, 4},    // front
    };

    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(matrix, matrix);
    grcBegin(grcdmLines, 24);
    g_grcImmediateColor = color;
    for (const uint8_t (&edge)[2] : kBoxEdges) {
        for (uint8_t corner : edge) {
            grcVertex3f(corners[corner][0], corners[corner][1], corners[corner][2]);
        }
    }
    grcEnd();
}
