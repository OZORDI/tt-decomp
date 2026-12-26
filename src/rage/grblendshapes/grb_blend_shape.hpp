/**
 * grb_blend_shape.hpp — Other shapes of parts of a model, to blend them with the usual one
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the classes and of the fields are ours. The game loads the shapes and works out weights for
 * them, but never blends.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_vertex_buffer.hpp"
#include "graphics/grc_vertex_format.hpp"
#include "platform/platform.h"
#include "rage/at_array.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/resource_pointer.hpp"

/** What one shape adds to each vertex. 112 bytes. */
struct grbTarget {
    static constexpr int kNameSize = 64;

    /** Loads pName.bsd. Without the file the target has no vertices. @ 0x8241F980 */
    explicit grbTarget(const char* pName);
    /** For an object in a resource file. @ 0x8241FE58 */
    explicit grbTarget(const grcResourceMap& map);

    char                m_name[kNameSize];    // +0x00
    bool                m_bHasPositions;      // +0x40  otherwise the elements are 0; the same for the next ones
    bool                m_bHasNormals;        // +0x41
    bool                m_bHasTangents;       // +0x42
    bool                m_bHasBinormals;      // +0x43
    bool                m_bHasColors;         // +0x44
    bool                m_reservedFlags[3];   // +0x45  only cleared, purpose unknown
    atArray<grcVector4> m_positions;          // +0x48
    atArray<grcVector4> m_normals;            // +0x50
    atArray<grcVector4> m_tangents;           // +0x58  named by its place between normals and colors, and
    atArray<grcVector4> m_binormals;          // +0x60  by the tangent channel of the vertex buffers
    atArray<grcVector4> m_colors;             // +0x68

    int GetVertexCount() const;
};

struct grbBlendShape;

/** The shapes of one part of a model. 92 bytes. */
struct grbMorphable {
    static constexpr int kBufferCount = 2;

    grbMorphable(grbBlendShape& owner, rage::fiBaseTokenizer& tokenizer);    // @ 0x8241ED40
    explicit grbMorphable(const grcResourceMap& map) : m_targets(map, true) {}
    ~grbMorphable();                                                          // @ 0x8241EEC0

    /** Creates the vertex buffers, with those channels of a format that can be blended. @ 0x8241F0C0 */
    void CreateBuffers(const grcFvf& format);
    int GetVertexCount() const;                                               // @ 0x8241F038

    char                                    m_name[64];                  // +0x00
    int32_t                                 m_geometry;                  // +0x40  index of the part in the model
    atArray<rage::ResourceOwner<grbTarget>> m_targets;                   // +0x44
    rage::ResourcePointer<grbBlendShape>    m_pOwner;                    // +0x4C
    rage::ResourceOwner<grcVertexBuffer>    m_pBuffers[kBufferCount];    // +0x50
    rage::ResourceOwner<grcFvf>             m_pFormat;                   // +0x58
};

/** The shapes of a model. 144 bytes. */
struct grbBlendShape {
    explicit grbBlendShape(rage::fiBaseTokenizer& tokenizer);    // @ 0x8241F578
    explicit grbBlendShape(const grcResourceMap& map) : m_morphables(map, true) {}
    ~grbBlendShape();

    char                                       m_name[128];     // +0x00
    int32_t                                    m_lod;           // +0x80  level of detail of the drawable
    int32_t                                    m_model;         // +0x84  index in it
    atArray<rage::ResourceOwner<grbMorphable>> m_morphables;    // +0x88
};

#if TT_PLATFORM_XBOX360
static_assert(sizeof(grbTarget) == 112, "size of grbTarget");
static_assert(sizeof(grbMorphable) == 92, "size of grbMorphable");
static_assert(sizeof(grbBlendShape) == 144, "size of grbBlendShape");
#endif
