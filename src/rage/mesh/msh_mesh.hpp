/**
 * msh_mesh.hpp — Meshes before they are packed for the GPU
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * They come from .mesh files. The game's own data has models as resources and does not need them.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_vertex_buffer.hpp"
#include "rage/const_string.hpp"

/** Array with 32-bit counts. Owns the elements unless the capacity is 0. */
template <class T>
struct mshArray {
    T*      m_pElements = nullptr;    // +0x00
    int32_t m_count = 0;              // +0x04
    int32_t m_capacity = 0;           // +0x08

    ~mshArray() {
        if (m_capacity != 0) {
            delete[] m_pElements;
        }
    }
    T& operator[](int index) const { return m_pElements[index]; }
};

/** Triangles, or a strip. 20 bytes. [vector destructor @ 0x8212DCE8] */
struct mshPrimitive {
    enum Type { kTriangles = 2 };    // everything else is a strip

    int32_t           m_type;        // +0x00
    int32_t           m_unk04;       // +0x04
    mshArray<int32_t> m_indices;     // +0x08
};

/** 8 bytes. [vector destructor @ 0x821AA680] */
struct mshUnk10 {
    void* m_pUnk00;    // +0x00
    void* m_pUnk04;    // +0x04

    ~mshUnk10();
};

/** More data for each vertex. 16 bytes. [vector destructor @ 0x820EE988] */
struct mshChannel {
    /** The channel for which the vertices must be stored as a shader writes them. */
    enum { kMemExport = 9 };

    int32_t  m_id;       // +0x00
    void*    m_pData;    // +0x04
    int32_t  m_count;    // +0x08
    int32_t  m_stride;   // +0x0C  words from one vertex to the next

    ~mshChannel();
};

/** The part of a mesh with one material. 64 bytes. [vector destructor @ 0x820EEA18] */
struct mshMaterial {
    ConstString             m_name;            // +0x00  number of the shader, with or without a '#' in front
    mshArray<mshPrimitive>  m_primitives;      // +0x04
    mshArray<mshUnk10>      m_unk10;           // +0x10
    mshArray<mshChannel>    m_channels;        // +0x1C
    mshArray<grcMeshVertex> m_vertices;        // +0x28
    uint32_t                m_unk34;           // +0x34
    int32_t                 m_texCoordCount;   // +0x38
    int32_t                 m_tangentCount;    // +0x3C

    ~mshMaterial();    // @ 0x820EEA70  the arrays, then the name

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
    mshArray<grcVector4>  m_offsets;      // +0x0C  one for each bone
    grcVector4            m_sphere;       // +0x20
    grcVector4            m_boxMatrix[4]; // +0x30
    grcVector4            m_boxSize;      // +0x70
    bool                  m_bSkinned;     // +0x80
    uint32_t              m_unk84[4];     // +0x84

    mshMesh();     // @ 0x8212B968
    ~mshMesh();    // @ 0x820F12E0, together with operator delete

    /** Puts materials that are the same together. TODO: not written @ 0x8212BA08 */
    void MergeSameMaterials();
};

/** Reads name.mesh. TODO: not written @ 0x820F2028 */
bool mshLoadMesh(const char* pName, mshMesh& mesh);

#if defined(__powerpc__)
static_assert(sizeof(mshPrimitive) == 20, "size of mshPrimitive");
static_assert(sizeof(mshMaterial) == 64, "size of mshMaterial");
static_assert(sizeof(mshMesh) == 160, "size of mshMesh");
#endif
