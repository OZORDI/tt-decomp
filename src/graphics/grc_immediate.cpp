/**
 * grc_immediate.cpp — drawing with vertices that are written straight into the command buffer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_immediate.hpp"

grcImmediateState g_grcImmediate = {};                          // @ 0x825EBA6C
uint32_t g_grcImmediateColor = 0xFFFFFFFF;                      // @ 0x825CA604

/** The vertex declaration that the device has. */
uintptr_t g_lastRenderStateId = 0;                              // @ 0x825EB98C

/** Declaration for grcImmediateVertex. */
void* g_pGrcImmediateDeclaration = nullptr;                     // @ 0x825EBA00

extern "C" {
extern int32_t g_grcState[22];                                  // @ 0x825EBBD8
extern uint32_t g_grmShaderFx_flushRequired;                    // @ 0x825EBB1C
extern uint32_t g_grmShaderFx_forceResetFlag;                   // @ 0x825EBAB4
extern uint32_t g_grmShaderFx_activeState;                      // @ 0x825EBA68  a shader is selected
void hudFlashBase_B138_g();                                     // @ 0x8215B138  sends the states that differ
}

/** Selects the shader for drawing without an effect. */
void grcSelectDefaultShader(bool lit, int unused);              // @ 0x8214F950

void D3DDevice_SetVertexDeclaration(void* device, void* declaration);   // @ 0x82357400
/** Reserves room for vertices in the command buffer. Returns null when there is none. */
void* D3DDevice_BeginVertices(void* device, uint32_t primitiveType, uint32_t vertexCount, uint32_t stride);
                                                                // @ 0x82357630

/** Primitive types of the device for each grcDrawMode. */
static const uint32_t s_primitiveTypes[] = {1, 2, 3, 4, 6, 5, 13};      // @ 0x825D4C64

/** grcBegin @ 0x82152A78 | size: 0xD4 */
void grcBegin(int mode, int vertexCount) {
    constexpr int kStateLighting = 1;

    if (g_grmShaderFx_flushRequired != 0 || g_grmShaderFx_forceResetFlag != 0) {
        hudFlashBase_B138_g();
    }
    if (g_grmShaderFx_activeState == 0) {
        grcSelectDefaultShader(g_grcState[kStateLighting] != 0, 0);
    }
    if (reinterpret_cast<uintptr_t>(g_pGrcImmediateDeclaration) != g_lastRenderStateId) {
        g_lastRenderStateId = reinterpret_cast<uintptr_t>(g_pGrcImmediateDeclaration);
        D3DDevice_SetVertexDeclaration(g_binkVideoPlayer, g_pGrcImmediateDeclaration);
    }
    g_grcImmediate.m_drawMode = mode;
    g_grcImmediate.m_wantedCount = vertexCount;
    g_grcImmediate.m_vertexCount = 0;
    g_grcImmediate.m_pNextVertex = static_cast<grcImmediateVertex*>(D3DDevice_BeginVertices(
        g_binkVideoPlayer, s_primitiveTypes[mode], vertexCount, sizeof(grcImmediateVertex)));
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
