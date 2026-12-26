/**
 * msh_strips.hpp — turns a list of triangles into one strip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The strips are found one after the other, each from the triangle with the fewest neighbors. They are then joined in
 * the order that makes the best use of the vertex cache of the GPU.
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"

/**
 * Makes one strip of triangleCount triangles, with an odd number of triangles skipped where the winding needs it.
 * Returns the number of indices. The caller deletes them. The last and the third parameter are not read. @ 0x821358B8
 */
uint32_t mshMakeStrip(int triangleCount, const uint16_t* pIndices, int unused1, uint16_t** ppStrip, int unused2);

/** A strip and the triangles it consists of. 24 bytes. */
struct mshStrip {
    int32_t   m_winding;          // +0x00  1 if the first triangle has the order of the list, else 0
    int32_t   m_triangleCount;    // +0x04
    int32_t*  m_pTriangles;       // +0x08
    uint32_t  m_indexCount;       // +0x0C
    uint16_t* m_pIndices;         // +0x10
    uint32_t  m_reserved;         // +0x14  never set, purpose unknown

    /** The caller sets the winding and fills the arrays. @ 0x821342A0 */
    mshStrip(int triangleCount, int indexCount);
    ~mshStrip();
};

/** The vertices that the GPU has transformed last. 136 bytes. */
struct mshVertexCache {
    enum { kSize = 18 };
    /** What a vertex was used for. A vertex counts as a hit only if the use has changed. */
    enum Use { kUsed = 1, kTried = 2 };
    enum Result { kHit, kMiss, kReplacedUnused };

    int32_t  m_hitCount;         // +0x00
    uint16_t m_indices[kSize];   // +0x04  0xFFFF = none
    int32_t  m_uses[kSize];      // +0x28
    int32_t  m_next;             // +0x70  the entry that is replaced next
    bool     m_wasHit[kSize];    // +0x74

    mshVertexCache();
    /** Looks a vertex up and adds it if it is not there. The result is not used. @ 0x821357B8 */
    Result Access(int use, int index);
};

/** The strips that are not joined yet. 8 bytes. */
struct mshStripList {
    mshStrip** m_pStrips;    // +0x00
    uint32_t   m_count;      // +0x04

    explicit mshStripList(uint32_t capacity);    // @ 0x82134408
    ~mshStripList();                             // @ 0x821350B8, together with operator delete

    /** Deletes a strip. The others keep their order. @ 0x82134350 */
    void Remove(mshStrip** pPosition);
    /**
     * Moves the strip with the most hits in the cache to the front and returns its place, or null if there is none
     * left. Only strips like the first one are compared. A strip may be turned around if that is better.
     * @ 0x82134C10
     */
    mshStrip** ChooseNext(const mshVertexCache& cache);
};

/** Which triangles have an edge in common. 16 bytes. */
struct mshTriangleNeighbors {
    struct Entry {
        int32_t m_triangle[3];    // +0x00  across each edge, -1 = none
        int32_t m_edge[3];        // +0x0C  the number that the edge has there
    };

    int32_t         m_count;        // +0x00
    const uint16_t* m_pIndices;     // +0x04
    Entry*          m_pEntries;     // +0x08
    int32_t*        m_pMarks;       // +0x0C  not 0 = the triangle is in a strip

    mshTriangleNeighbors(int count, const uint16_t* pIndices);     // @ 0x82135648
    ~mshTriangleNeighbors();

    /** Finds the triangle at an edge among those that come later. @ 0x821354D0 */
    void FindNeighbor(int triangle, int edge);
    /** Number of neighbors that are not in a strip. @ 0x82134490 */
    int CountFree(int triangle) const;
    /**
     * Follows a strip that starts at an edge. Where the next triangle is not the best, the strip may turn to the other
     * side, which costs one more index: `turnsForFewerFree` allows that for a triangle with fewer free neighbors,
     * `turnsAtEnd` if the strip would end otherwise. No triangle stays marked. Returns their number. @ 0x82134538
     */
    int Follow(int triangle, int edge, int maxIndexCount, int* pTurnCount, bool turnsForFewerFree, bool turnsAtEnd,
               int winding, int* pTriangles);
    /** The indices of a strip. Returns their number. @ 0x821348D8 */
    int WriteIndices(int winding, int triangleCount, const int* pTriangles, uint16_t* pStrip) const;
    /** Puts all triangles in strips. @ 0x82135138 */
    void FindStrips(mshStripList& strips, int maxIndexCount, bool turnsForFewerFree, bool turnsAtEnd,
                    bool alternatesWinding);
    /** Joins all strips and deletes them. There must be one. Returns the number of indices. @ 0x82134E90 */
    uint32_t JoinStrips(mshStripList& strips, uint16_t** ppIndices) const;

private:
    int  GetIndex(int triangle, int corner) const { return m_pIndices[triangle * 3 + corner % 3]; }
    bool IsFree(int triangle) const { return triangle != -1 && m_pMarks[triangle] == 0; }
};

#if TT_PLATFORM_XBOX360
static_assert(sizeof(mshStrip) == 24, "size of mshStrip");
static_assert(sizeof(mshVertexCache) == 136, "size of mshVertexCache");
static_assert(sizeof(mshTriangleNeighbors::Entry) == 24, "size of mshTriangleNeighbors::Entry");
#endif
