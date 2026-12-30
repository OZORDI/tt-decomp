/**
 * gl_objects.hpp — what the parts of the OpenGL renderer share
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The renderer needs OpenGL 4.5. Its commands come from one thread, the one that has the
 * context; see UseContext in gl_renderer.cpp.
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"

#include <GL/glew.h>

#include "platform/host_renderer.hpp"
#include "platform/opengl/glsl_translator.hpp"

namespace opengl {

// ── The window: host_window.cpp of the platform ──────────────────────────────────────────────────────────────────────

/** Gives the context to this thread. No other thread may have it. */
bool   MakeCurrent();
/** Takes it away again. */
void   ReleaseCurrent();
/** In pixels. */
void   GetWindowSize(int& width, int& height);
/** Shows what was drawn to the framebuffer 0. */
void   SwapWindow();
double GetRefreshRate();

// ── Textures: gl_textures.cpp ────────────────────────────────────────────────────────────────────────────────────────

struct Texture {
    GLuint      m_name;
    SamplerKind m_kind;
    uint32_t    m_width, m_height, m_levelCount;
    bool        m_isTarget;              // the destination of a resolve
    int         m_targetChannels[4];     // the part of the colour that each component gets in a resolve; -1: zero
    uint32_t    m_words[6];              // the description it was made from
};

/** With the contents that the game has in its memory. Null if the format is not known. */
const Texture* GetTexture(D3DResource* pResource);
/** For a resolve. */
const Texture* GetTargetTexture(D3DResource* pResource);
/** Zeros in all parts. */
GLuint         GetEmptyTexture(SamplerKind kind);
/** states: 20, by D3DSAMPLERSTATETYPE / 4. */
GLuint         GetSampler(const uint32_t* states);
/** Any thread. The texture itself goes with the next use of the textures. */
void           ForgetTexture(const D3DResource* pResource);

}  // namespace opengl
