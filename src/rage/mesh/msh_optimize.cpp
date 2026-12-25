/**
 * msh_optimize.cpp — turns the primitives of a material into triangles and strips without useless vertices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/mesh/msh_mesh.hpp"
#include "rage/mesh/msh_strips.hpp"

#include "physics/ph_segment_tests.hpp"

#include <cmath>

namespace {

/** Lets three vertices follow. @ 0x82133FA8 */
void AppendTriangle(mshArray<int32_t>& indices, const int32_t& a, const int32_t& b, const int32_t& c) {
    if (indices.m_count + 3 >= indices.m_capacity) {
        indices.Reallocate(indices.m_capacity + mshArray<int32_t>::kGrowth);
    }
    indices.m_pElements[indices.m_count] = a;
    indices.m_pElements[indices.m_count + 1] = b;
    indices.m_pElements[indices.m_count + 2] = c;
    indices.m_count += 3;
}

/** @ 0x82133F30 */
void AppendPair(mshArray<int32_t>& indices, const int32_t& a, const int32_t& b) {
    if (indices.m_count + 2 >= indices.m_capacity) {
        indices.Reallocate(indices.m_capacity + mshArray<int32_t>::kGrowth);
    }
    indices.m_pElements[indices.m_count] = a;
    indices.m_pElements[indices.m_count + 1] = b;
    indices.m_count += 2;
}

bool IsSamePosition(const float* pA, const float* pB) {
    return pA[0] == pB[0] && pA[1] == pB[1] && pA[2] == pB[2];
}

// ── Equal vertices ───────────────────────────────────────────────────────────────────────────────

int                  s_vertexCount;    // @ 0x825EB2F0
const grcMeshVertex* s_pVertices;      // @ 0x825EB2F4
int                  s_wordCount;      // @ 0x825EB2F8  of a vertex

/** Vertices at one position. Those at others are below, one child for each octant. 64 bytes. */
struct alignas(16) VertexTree {
    float             m_position[4] = {};    // +0x00  the original leaves the fourth value alone
    mshArray<int32_t> m_indices;             // +0x10
    VertexTree*       m_children[8] = {};    // +0x1C

    ~VertexTree();
    int Insert(const float* pPosition, int index, const float* pCorner, float size);
};

/** VertexTree::~VertexTree @ 0x82131238 | size: 0x9C - the original also frees the tree */
VertexTree::~VertexTree() {
    for (VertexTree* pChild : m_children) {
        delete pChild;
    }
}

bool IsSameVertex(int a, int b) {
    const int32_t* pA = reinterpret_cast<const int32_t*>(s_pVertices) + s_wordCount * a;
    const int32_t* pB = reinterpret_cast<const int32_t*>(s_pVertices) + s_wordCount * b;
    for (int i = 0; i < s_wordCount; ++i) {
        if (pA[i] != pB[i]) {
            return false;
        }
    }
    return true;
}

/**
 * VertexTree::Insert @ 0x821312D8 | size: 0x314
 *
 * Returns the index of a vertex that is equal in every bit, or else `index`. The corner is that with the lowest
 * coordinates, the size that of the cube of this node.
 */
int VertexTree::Insert(const float* pPosition, int index, const float* pCorner, float size) {
    constexpr int kGrowth = 8;

    if (m_indices.m_count == 0) {
        for (int i = 0; i < 4; ++i) {
            m_position[i] = pPosition[i];
        }
        m_indices.AppendGrowing(kGrowth) = index;
        return index;
    }
    if (IsSamePosition(m_position, pPosition)) {
        for (int i = 0; i < m_indices.m_count; ++i) {
            if (IsSameVertex(m_indices[i], index)) {
                return m_indices[i];
            }
        }
        m_indices.AppendGrowing(kGrowth) = index;
        return index;
    }

    const float half = size * 0.5f;
    float corner[3];
    int octant = 0;
    for (int i = 0; i < 3; ++i) {
        const float middle = pCorner[i] + half;
        const bool isUpper = pPosition[i] >= middle;
        corner[i] = isUpper ? middle : pCorner[i];
        octant |= isUpper << i;
    }
    if (m_children[octant] == nullptr) {
        m_children[octant] = new VertexTree;
    }
    return m_children[octant]->Insert(pPosition, index, corner, half);
}

/** The original calls the search for an object without fields. What it works on is in the variables above. */
struct VertexFinder {
    int FindSame(int32_t* pNewIndices);
};

/**
 * VertexFinder::FindSame @ 0x821315F0 | size: 0x244
 *
 * For each vertex, its index after the vertices that are equal to an earlier one have been removed. Returns how many
 * those are.
 */
int VertexFinder::FindSame(int32_t* pNewIndices) {
    auto* const pTree = new VertexTree;

    // A cube around the origin with all vertices in it.
    float corner[3] = {-1.0f, -1.0f, -1.0f};    // @ 0x825C5938
    float size = 2.0f;
    for (int i = 0; i < s_vertexCount; ++i) {
        const float* const pPosition = s_pVertices[i].m_position;
        float largest = fabsf(pPosition[0]);
        if (fabsf(pPosition[1]) > largest) {
            largest = fabsf(pPosition[1]);
        }
        if (fabsf(pPosition[2]) > largest) {
            largest = fabsf(pPosition[2]);
        }
        while (-largest < corner[0]) {
            size *= 2.0f;
            for (float& coordinate : corner) {
                coordinate *= 2.0f;
            }
        }
    }

    int removedCount = 0;
    for (int i = 0; i < s_vertexCount; ++i) {
        pNewIndices[i] = pTree->Insert(s_pVertices[i].m_position, i, corner, size);
        if (pNewIndices[i] != i) {
            ++removedCount;
        }
    }
    if (removedCount != 0) {
        int removedBefore = 0;
        for (int i = 0; i < s_vertexCount; ++i) {
            if (pNewIndices[i] != i) {
                ++removedBefore;
                pNewIndices[i] = pNewIndices[pNewIndices[i]];
            } else {
                pNewIndices[i] -= removedBefore;
            }
        }
    }
    delete pTree;
    return removedCount;
}

/** Rounds to a multiple of 1 / scale. @ 0x821311A8 | size: 0x90 */
void Round(float& value, float scale) {
    value *= scale;
    if (value >= 0.0f) {
        value = static_cast<float>(floor(value + 0.5f));
    } else {
        // The ceil of the original has no negative zero, which would make equal vertices different.
        value = static_cast<float>(ceil(value - 0.5f) + 0.0);
    }
    value /= scale;
}

} // namespace

/** mshMaterial::MergeSameVertices @ 0x82131838 | size: 0x4D8 */
int mshMaterial::MergeSameVertices() {
    constexpr float kPositionScale = 2048.0f;
    constexpr float kUnitScale = 256.0f;    // normals and colours
    constexpr float kTexCoordScale = 1024.0f;

    const int oldCount = m_vertices.m_count;
    if (oldCount == 0) {
        return 0;
    }
    for (int i = 0; i < oldCount; ++i) {
        grcMeshVertex& vertex = m_vertices[i];
        for (int j = 0; j < 3; ++j) {
            Round(vertex.m_position[j], kPositionScale);
        }
        for (int j = 0; j < 3; ++j) {
            Round(vertex.m_normal[j], kUnitScale);
        }
        for (float& component : vertex.m_diffuse) {
            Round(component, kUnitScale);
        }
        for (int j = 0; j < vertex.m_texCoordCount; ++j) {
            Round(vertex.m_texCoords[j][0], kTexCoordScale);
            Round(vertex.m_texCoords[j][1], kTexCoordScale);
        }
    }

    int32_t* const pNewIndices = new int32_t[oldCount];
    s_vertexCount = oldCount;
    s_pVertices = m_vertices.m_pElements;
    s_wordCount = sizeof(grcMeshVertex) / sizeof(int32_t);
    VertexFinder finder;
    const int removedCount = finder.FindSame(pNewIndices);
    if (removedCount != 0) {
        const int newCount = oldCount - removedCount;
        mshArray<grcMeshVertex> vertices;
        if (newCount != 0) {
            vertices.Reallocate(newCount);
        }
        for (int i = 0; i < m_primitives.m_count; ++i) {
            mshArray<int32_t>& indices = m_primitives[i].m_indices;
            for (int j = 0; j < indices.m_count; ++j) {
                indices[j] = pNewIndices[indices[j]];
            }
        }
        for (int i = 0; i < m_vertices.m_count; ++i) {
            vertices[pNewIndices[i]] = m_vertices[i];
        }
        vertices.m_count = newCount;
        m_vertices.TakeOver(vertices);

        for (int i = 0; i < m_channels.m_count; ++i) {
            const mshChannel& from = m_channels[i];
            mshChannel channel;
            channel.m_id = from.m_id;
            channel.m_count = newCount;
            channel.m_wordsPerVertex = from.m_wordsPerVertex;
            channel.m_pData = new uint32_t[channel.m_wordsPerVertex * newCount];
            for (int j = 0; j < from.m_count; ++j) {
                for (int field = 0; field < from.m_wordsPerVertex; ++field) {
                    channel.At(pNewIndices[j], field) = from.At(j, field);
                }
            }
            m_channels[i] = channel;
        }
    }
    delete[] pNewIndices;
    return removedCount;
}

// ── Triangles ────────────────────────────────────────────────────────────────────────────────────

/** Divides a quad at the corner next to `minimum`. @ 0x82133598 | size: 0x1DC */
static void AppendQuad(const mshMaterial& material, mshPrimitive& triangles, int a, int b, int c, int d,
                       const float* pMinimum) {
    const int32_t corners[4] = {a, b, c, d};
    float distances[4];    // squared
    for (int i = 0; i < 4; ++i) {
        const float* const pPosition = material.m_vertices[corners[i]].m_position;
        const float x = pPosition[0] - pMinimum[0];
        const float y = pPosition[1] - pMinimum[1];
        const float z = pPosition[2] - pMinimum[2];
        distances[i] = x * x + y * y + z * z;
    }
    int first = 0;
    while (first < 3) {
        bool isNearest = true;
        for (int i = 0; i < 4; ++i) {
            isNearest = isNearest && distances[first] <= distances[i];
        }
        if (isNearest) {
            break;
        }
        ++first;
    }
    // The diagonal starts at the corner before the nearest one.
    const int32_t& last = corners[(first + 3) % 4];
    AppendTriangle(triangles.m_indices, corners[first], corners[(first + 1) % 4], last);
    AppendTriangle(triangles.m_indices, corners[(first + 1) % 4], corners[(first + 2) % 4], last);
}

/** mshPrimitive::Triangulate @ 0x82133778 | size: 0x2B0 */
bool mshPrimitive::Triangulate(const mshMaterial& material, mshPrimitive& triangles, const float* pMinimum) const {
    mshArray<int32_t>& out = triangles.m_indices;
    triangles.m_type = kTriangles;
    triangles.m_priority = m_priority;
    switch (m_type) {
    case kTriangles:
        for (int i = 0; i < m_indices.m_count; ++i) {
            out.Append() = m_indices[i];
        }
        return true;

    case kTriStrip:
    case kTriStrip2: {
        bool isTurned = m_type == kTriStrip2;
        for (int i = 2; i < m_indices.m_count; ++i) {
            if (isTurned) {
                AppendPair(out, m_indices[i - 1], m_indices[i - 2]);
            } else {
                AppendPair(out, m_indices[i - 2], m_indices[i - 1]);
            }
            out.Append() = m_indices[i];
            isTurned = !isTurned;
        }
        return true;
    }

    case kQuads:
        // The corners are in the order of a strip. A quad with 0 as its last index is a triangle.
        for (int i = 0; i < m_indices.m_count; i += 4) {
            if (m_indices[i + 3] != 0) {
                AppendQuad(material, triangles, m_indices[i], m_indices[i + 1], m_indices[i + 3], m_indices[i + 2],
                           pMinimum);
            } else {
                AppendTriangle(out, m_indices[i], m_indices[i + 1], m_indices[i + 2]);
            }
        }
        return true;

    case kPolygon:
        if (m_indices.m_count == 4) {
            AppendQuad(material, triangles, m_indices[0], m_indices[1], m_indices[2], m_indices[3], pMinimum);
        } else {
            for (int i = 2; i < m_indices.m_count; ++i) {
                AppendTriangle(out, m_indices[0], m_indices[i - 1], m_indices[i]);
            }
        }
        return true;

    default:
        return false;
    }
}

/**
 * mshMaterial::Triangulate @ 0x82130130 | size: 0x1C0
 *
 * Neighbouring primitives with the same priority become one. The material is unchanged if the result is false.
 */
bool mshMaterial::Triangulate() {
    if (m_primitives.m_count == 0) {
        return false;
    }
    mshArray<mshPrimitive> result;
    mshPrimitive* pTriangles = nullptr;
    int priority = -1;

    float minimum[3] = {1e10f, 1e10f, 1e10f};
    for (int i = 0; i < m_vertices.m_count; ++i) {
        const float* const pPosition = m_vertices[i].m_position;
        for (int j = 0; j < 3; ++j) {
            if (!(minimum[j] < pPosition[j])) {
                minimum[j] = pPosition[j];
            }
        }
    }

    for (int i = 0; i < m_primitives.m_count; ++i) {
        if (m_primitives[i].m_priority != priority) {
            priority = m_primitives[i].m_priority;
            pTriangles = &result.Append();
        }
        if (!m_primitives[i].Triangulate(*this, *pTriangles, minimum)) {
            return false;
        }
    }
    m_primitives.TakeOver(result);
    return true;
}

// ── Triangles without area ───────────────────────────────────────────────────────────────────────

/** mshPrimitive::RemoveDegenerates @ 0x82133188 | size: 0x410 */
void mshPrimitive::RemoveDegenerates(const mshMaterial& material, mshPrimitive& result) const {
    const auto positionOf = [&](int i) { return material.m_vertices[m_indices[i]].m_position; };

    mshArray<int32_t>& out = result.m_indices;
    result.m_type = m_type;
    result.m_priority = m_priority;
    out.Init(0);
    switch (m_type) {
    case kPoints:
    case kTriStrip:
    case kTriStrip2:
        out = m_indices;
        break;

    case kLines:
        for (int i = 0; i < m_indices.m_count - 2; i += 2) {    // the last line is lost
            if (!IsSamePosition(positionOf(i), positionOf(i + 1))) {
                AppendPair(out, m_indices[i], m_indices[i + 1]);
            }
        }
        break;

    case kTriangles:
        for (int i = 0; i < m_indices.m_count - 2; i += 3) {
            const float* const pA = positionOf(i);
            const float* const pB = positionOf(i + 1);
            const float* const pC = positionOf(i + 2);
            if (IsSamePosition(pA, pB) || IsSamePosition(pA, pC) || IsSamePosition(pB, pC)) {
                continue;
            }
            phVec4 plane;
            phPlane_FromPoints(&plane, reinterpret_cast<const phVec4*>(pA), reinterpret_cast<const phVec4*>(pB),
                               reinterpret_cast<const phVec4*>(pC));
            if (plane.x * plane.x + plane.y * plane.y + plane.z * plane.z + plane.w * plane.w != 0.0f) {
                AppendTriangle(out, m_indices[i], m_indices[i + 1], m_indices[i + 2]);
            }
        }
        break;

    case kPolygon: {
        const int lastIndex = m_indices.m_count - 1;
        for (int i = 0; i < lastIndex; ++i) {
            if (!IsSamePosition(positionOf(i), positionOf(i + 1))) {
                out.Append() = m_indices[i];
            }
        }
        if (out.m_count != 0 && out[0] != m_indices[lastIndex]) {
            out.Append() = m_indices[lastIndex];
        }
        if (out.m_count < 3) {
            out.Init(0);
        }
        break;
    }

    default:    // quads are lost
        break;
    }
}

/** mshMaterial::RemoveDegenerates @ 0x821303C0 | size: 0x154 */
void mshMaterial::RemoveDegenerates() {
    for (int i = 0; i < m_primitives.m_count; ++i) {
        mshPrimitive result;
        m_primitives[i].RemoveDegenerates(*this, result);
        if (result.m_indices.m_count != 0) {
            m_primitives[i] = result;
        } else {
            m_primitives.Delete(i);
            --i;
        }
    }
}

// ── Strips ───────────────────────────────────────────────────────────────────────────────────────

/**
 * mshPrimitive::MakeStrips @ 0x82133A28 | size: 0x25C
 *
 * The long strip is divided where an index is repeated. A part that starts at an odd place is turned over.
 */
bool mshPrimitive::MakeStrips(const mshMaterial& material, mshArray<mshPrimitive>& strips) const {
    if (m_type != kTriangles || material.m_vertices.m_count > 0xFFFE) {
        return false;
    }
    uint16_t* pStrips = nullptr;
    const int indexCount = m_indices.m_count;
    uint16_t* const pIndices = new uint16_t[indexCount];
    for (int i = 0; i < indexCount; ++i) {
        pIndices[i] = static_cast<uint16_t>(m_indices[i]);
    }
    const uint32_t length = mshMakeStrip(indexCount / 3, pIndices, 0, &pStrips, 1);
    delete[] pIndices;

    mshPrimitive* pStrip = nullptr;
    int count = 0;    // indices in pStrip
    for (uint32_t i = 0; i < length; ++i) {
        if (count == 0) {
            if (pStrips[i] == pStrips[i + 1]) {
                ++i;
            }
            pStrip = &strips.Append();
            pStrip->m_type = (i & 1) != 0 ? kTriStrip2 : kTriStrip;
            pStrip->m_priority = m_priority;
        }
        pStrip->m_indices.Append() = pStrips[i];
        ++count;
        if (i < length - 3 && pStrips[i] == pStrips[i + 1] && pStrips[i + 2] == pStrips[i + 3]) {
            count = 0;
            i += 2;
        }
    }
    delete[] pStrips;
    return true;
}

/** mshMaterial::MakeStrips @ 0x821302F0 | size: 0xCC. The material is unchanged if the result is false. */
bool mshMaterial::MakeStrips() {
    if (m_primitives.m_count == 0) {
        return false;
    }
    mshArray<mshPrimitive> strips;
    for (int i = 0; i < m_primitives.m_count; ++i) {
        if (!m_primitives[i].MakeStrips(*this, strips)) {
            return false;
        }
    }
    m_primitives.TakeOver(strips);
    return true;
}
