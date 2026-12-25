/**
 * grc_immediate.hpp — drawing with vertices that are written straight into the command buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * grcBegin, one call per vertex, grcEnd. The names are ours.
 */
#pragma once

#include <cstdint>

enum grcDrawMode {
    grcdmPoints = 0,
    grcdmLines = 1,
    grcdmLineStrip = 2,
    grcdmTriangles = 3,
    grcdmTriangleStrip = 4,
    grcdmTriangleFan = 5,
    grcdmQuads = 6,
};

struct grcImmediateVertex {
    float m_position[3];                // +0x00
    float m_normal[3];                  // +0x0C
    uint32_t m_color;                   // +0x18  ARGB
    float m_u, m_v;                     // +0x1C
};
static_assert(sizeof(grcImmediateVertex) == 0x24, "grcImmediateVertex size");

/** The primitive that is being drawn, and the values of vertices that are not given one by one. */
struct grcImmediateState {
    float m_normalX;                    // +0x00
    float m_v;                          // +0x04
    grcImmediateVertex* m_pNextVertex;  // +0x08  null when there was no room
    float m_u;                          // +0x0C
    int32_t m_drawMode;                 // +0x10
    float m_normalY;                    // +0x14
    int32_t m_wantedCount;              // +0x18  0: not between grcBegin and grcEnd
    int32_t m_vertexCount;              // +0x1C
    float m_normalZ;                    // +0x20
};

extern grcImmediateState g_grcImmediate;                        // @ 0x825EBA6C
extern uint32_t g_grcImmediateColor;                            // @ 0x825CA604
struct D3DDevice;
extern "C" D3DDevice* g_pD3DDevice;                             // @ 0x825EB988

/** @ 0x82152A78 */
void grcBegin(int mode, int vertexCount);

/** @ 0x82152B50 */
void grcVertex(float x, float y, float z, float normalX, float normalY, float normalZ, uint32_t color,
               float u, float v);

/** Colour of the next vertices, from red, green, blue and alpha between 0 and 1. @ 0x823796B0 */
void grcSetImmediateColor(const float* rgba);

/** Vertices with the current normal, colour and texture coordinates. */
void grcVertex3(const float* position);     // @ 0x82379748
/** The original also has a copy that is not inlined. @ 0x82406010 */
inline void grcVertex2(float x, float y) {
    grcImmediateState& state = g_grcImmediate;
    if (state.m_wantedCount == 0 || state.m_pNextVertex != nullptr) {
        grcImmediateVertex& vertex = *state.m_pNextVertex++;
        vertex.m_position[0] = x;
        vertex.m_position[1] = y;
        vertex.m_position[2] = 0.0f;
        vertex.m_color = g_grcImmediateColor;
        vertex.m_normal[0] = state.m_normalX;
        vertex.m_normal[1] = state.m_normalY;
        vertex.m_normal[2] = state.m_normalZ;
        vertex.m_u = state.m_u;
        vertex.m_v = state.m_v;
    }
    ++state.m_vertexCount;
}

inline void grcEnd() {
    if (g_grcImmediate.m_pNextVertex != nullptr) {
        // The device goes on after the reserved vertices.
        struct CommandBuffer {
            uint32_t* m_pNext;          // +0x0000
            uint8_t m_skippedBeforeVerticesEnd[0x3550];
            uint32_t* m_pVerticesEnd;   // +0x3554
        };
        auto* const buffer = reinterpret_cast<CommandBuffer*>(g_pD3DDevice);
        g_grcImmediate.m_pNextVertex = nullptr;
        buffer->m_pNext = buffer->m_pVerticesEnd;
    }
    g_grcImmediate.m_wantedCount = 0;
}
