/**
 * grc_immediate.cpp — drawing with vertices that are written straight into the command buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_immediate.hpp"

#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/d3d_device.hpp"

namespace rage {
class grmShader;
}
using rage::grmShader;
extern grmShader* g_pActiveShader;                              // @ 0x825EBA68  its technique replaces the immediate one

grcImmediateState g_grcImmediate = {};                          // @ 0x825EBA6C
uint32_t g_grcImmediateColor = 0xFFFFFFFF;                      // @ 0x825CA604

/** Primitive types of the device for each grcDrawMode. */
static const uint32_t s_primitiveTypes[] = {1, 2, 3, 4, 6, 5, 13};      // @ 0x825D4C64

/** grcBegin @ 0x82152A78 | size: 0xD4 */
void grcBegin(int mode, int vertexCount) {
    grcState_FlushIfNeeded();
    if (g_pActiveShader == nullptr) {
        grcBindImmediateTechnique(g_grcState[grcsLighting] != 0, false);
    }
    grcDevice_SetVertexDeclaration(g_pImmediateDeclaration);
    g_grcImmediate.m_drawMode = mode;
    g_grcImmediate.m_wantedCount = vertexCount;
    g_grcImmediate.m_vertexCount = 0;
    g_grcImmediate.m_pNextVertex = static_cast<grcImmediateVertex*>(D3DDevice_BeginVertices(
        g_pD3DDevice, s_primitiveTypes[mode], vertexCount, sizeof(grcImmediateVertex)));
}

/** grcVertex @ 0x82152B50 | size: 0x6C */
void grcVertex(float x, float y, float z, float normalX, float normalY, float normalZ, uint32_t color,
               float u, float v) {
    grcImmediateState& state = g_grcImmediate;
    if (state.m_wantedCount == 0 || state.m_pNextVertex != nullptr) {
        grcImmediateVertex& vertex = *state.m_pNextVertex++;
        vertex.m_position[0] = x;
        vertex.m_position[1] = y;
        vertex.m_position[2] = z;
        vertex.m_color = color;
        vertex.m_normal[0] = normalX;
        vertex.m_normal[1] = normalY;
        vertex.m_normal[2] = normalZ;
        vertex.m_u = u;
        vertex.m_v = v;
    }
    ++state.m_vertexCount;
}

/** grcSetImmediateColor @ 0x823796B0 | size: 0x98 */
void grcSetImmediateColor(const float* rgba) {
    const auto toByte = [](float value) { return static_cast<uint32_t>(static_cast<int32_t>(value * 255.0f)) & 0xFF; };
    g_grcImmediateColor = toByte(rgba[3]) << 24 | toByte(rgba[0]) << 16 | toByte(rgba[1]) << 8 | toByte(rgba[2]);
}

/** grcVertex3 @ 0x82379748 | size: 0xA8 */
void grcVertex3(const float* position) {
    grcVertex(position[0], position[1], position[2], g_grcImmediate.m_normalX, g_grcImmediate.m_normalY,
              g_grcImmediate.m_normalZ, g_grcImmediateColor, g_grcImmediate.m_u, g_grcImmediate.m_v);
}
