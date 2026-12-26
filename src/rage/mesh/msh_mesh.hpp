/**
 * msh_mesh.hpp — Meshes before they are packed for the GPU
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * They come from .mesh files. The game's own data has models as resources and does not need them.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_vertex_buffer.hpp"
#include "platform/platform.h"
#include "rage/const_string.hpp"
#include "rage/mesh/msh_array.hpp"

struct mshMaterial;
class mshSerializer;

/** Three coordinates that take the place of four. */
struct alignas(16) mshVector3 {
    float x, y, z, unused;
};

/** 20 bytes. [vector destructor @ 0x8212DCE8] */
struct mshPrimitive {
    /** The names of the types in a text file are the same without the 'k'. */
    enum Type {
        kPoints,
        kLines,
        kTriangles,
        kTriStrip,
        kTriStrip2,    // the first triangle of the strip is turned over
        kQuads,
        kPolygon,
    };

    int32_t           m_type;        // +0x00
    int32_t           m_priority;    // +0x04
    mshArray<int32_t> m_indices;     // +0x08

    void Serialize(mshSerializer& s);    // @ 0x82133DC0

    /**
     * Adds the triangles of this primitive to `triangles`, whose type and priority it sets. Quads are divided at the
     * corner next to `minimum`. Points and lines have no triangles: the result is false.
     */
    bool Triangulate(const mshMaterial& material, mshPrimitive& triangles, const float* pMinimum) const;    // @ 0x82133778
    /** Makes a copy without the triangles that have no area. The copy is empty if nothing is left. */
    void RemoveDegenerates(const mshMaterial& material, mshPrimitive& result) const;    // @ 0x82133188
    /** Adds strips made of these triangles to `strips`. Does nothing with other types. */
    bool MakeStrips(const mshMaterial& material, mshArray<mshPrimitive>& strips) const;    // @ 0x82133A28
};

/** Two texts for a material. The loader does not fill any, purpose unknown. 8 bytes. [vector destructor @ 0x821AA680] */
struct mshTextPair {
    char* m_pFirst = nullptr;    // +0x00
    char* m_pSecond = nullptr;    // +0x04

    mshTextPair() = default;
    mshTextPair(const mshTextPair&) = delete;
    ~mshTextPair();
    mshTextPair& operator=(const mshTextPair& other);
};

/** More data for each vertex. 16 bytes. [vector destructor @ 0x820EE988] */
struct mshChannel {
    /** The channel for which the vertices must be stored as a shader writes them. */
    enum { kMemExport = 9 };

    int32_t   m_id = 0;             // +0x00
    uint32_t* m_pData = nullptr;    // +0x04  numbers of either kind
    int32_t   m_count = 0;          // +0x08  of vertices
    int32_t   m_wordsPerVertex = 0; // +0x0C

    mshChannel() = default;
    mshChannel(const mshChannel&) = delete;
    ~mshChannel();
    mshChannel& operator=(const mshChannel& other);    // @ 0x8212B690

    void SetVertexCount(int count);      // @ 0x82130048
    void Serialize(mshSerializer& s);    // @ 0x82130DF0

    uint32_t& At(int vertex, int field) const { return m_pData[m_wordsPerVertex * vertex + field]; }
};

/** The part of a mesh with one material. 64 bytes. [vector destructor @ 0x820EEA18] */
struct mshMaterial {
    ConstString             m_name;                 // +0x00  number of the shader, with or without a '#' in front
    mshArray<mshPrimitive>  m_primitives;           // +0x04
    mshArray<mshTextPair>   m_textPairs;            // +0x10
    mshArray<mshChannel>    m_channels;             // +0x1C
    mshArray<grcMeshVertex> m_vertices;             // +0x28
    int32_t                 m_priority = 32;        // +0x34
    int32_t                 m_texCoordCount = 0;    // +0x38
    int32_t                 m_tangentCount = 0;     // +0x3C

    mshMaterial() = default;
    ~mshMaterial();    // @ 0x820EEA70  the arrays, then the name
    mshMaterial& operator=(const mshMaterial& other);    // @ 0x8212B830

    void Serialize(mshSerializer& s);    // @ 0x82130EF8

    /** Returns the index of the new vertex. The last two parameters are not used. @ 0x821310C8 */
    int AddVertex(const float* pPosition, const grcMeshBinding& binding, const float* pNormal, const float* pColor,
                  int texCoordCount, const float (*pTexCoords)[2], int tangentCount, const void* pTangents);

    /** Adds the vertices and primitives of another material. False if that is not possible. @ 0x82130518 */
    bool Merge(const mshMaterial& other);
    /** Rounds the vertices, keeps one of those that are equal and returns how many it removed. @ 0x82131838 */
    int  MergeSameVertices();
    bool Triangulate();          // @ 0x82130130  False if there are primitives without triangles
    void RemoveDegenerates();    // @ 0x821303C0  Removes the triangles without area
    bool MakeStrips();           // @ 0x821302F0  Makes strips of triangles

    /** Index of a channel, -1 if there is none. */
    int FindChannel(int id) const {
        for (int i = 0; i < m_channels.m_count; ++i) {
            if (m_channels[i].m_id == id) {
                return i;
            }
        }
        return -1;
    }
};

/** What encloses a mesh. 96 bytes. */
struct mshBounds {
    grcVector4 m_boxMatrix[4];    // +0x00
    grcVector4 m_sphere;          // +0x40
    grcVector4 m_boxSize;         // +0x50
};

/** 160 bytes. */
struct alignas(16) mshMesh {
    mshArray<mshMaterial> m_materials;    // +0x00
    mshArray<mshVector3>  m_offsets;      // +0x0C  one for each bone
    grcVector4            m_sphere;       // +0x20
    grcVector4            m_boxMatrix[4]; // +0x30
    grcVector4            m_boxSize;      // +0x70
    bool                  m_bSkinned;     // +0x80
    int32_t               m_reserved[4];  // +0x84  in files from version 7 on; nothing reads it, purpose unknown

    mshMesh();     // @ 0x8212B968
    ~mshMesh();    // @ 0x820F12E0, together with operator delete

    /** Reads the mesh from a file, or writes it. @ 0x8212C558 */
    void Serialize(mshSerializer& s);

    /** Turns the primitives into triangles without copies of vertices and without empty triangles. @ 0x8212BE20 */
    void CleanUp();

    /** Puts materials with the same name together. @ 0x8212BA08 */
    void MergeSameMaterials();
};

/** Reads name.mesh. False if there is no such file. @ 0x820F2028 */
bool mshLoadMesh(const char* pName, mshMesh& mesh);

#if TT_PLATFORM_XBOX360
static_assert(sizeof(mshPrimitive) == 20, "size of mshPrimitive");
static_assert(sizeof(mshMaterial) == 64, "size of mshMaterial");
static_assert(sizeof(mshMesh) == 160, "size of mshMesh");
#endif
