/**
 * msh_mesh.cpp — meshes before they are packed for the GPU: construction, copies and the parts of a material
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/mesh/msh_mesh.hpp"

#include "rage/data/bit_set.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0  debug log, empty here

// ── Vertex ───────────────────────────────────────────────────────────────────────────────────────

/** grcMeshVertex::grcMeshVertex @ 0x8212B5B0 | size: 0xDC (was ConstructElement224) */
grcMeshVertex::grcMeshVertex() {
    for (int i = 0; i < 3; ++i) {
        m_position[i] = 0.0f;
        m_normal[i] = 0.0f;
    }
    for (int i = 0; i < 4; ++i) {
        m_binding.m_indices[i] = 0;
        m_binding.m_weights[i] = i == 0 ? 1.0f : 0.0f;
        m_diffuse[i] = 1.0f;
        m_tangents[0].m_tangent[i] = 0.0f;
        m_tangents[0].m_binormal[i] = 0.0f;
        m_reservedVector[i] = 0.0f;
    }
    m_texCoordCount = 0;
    m_tangentCount = 0;
    for (auto& texCoord : m_texCoords) {
        texCoord[0] = 0.0f;
        texCoord[1] = 0.0f;
    }
    m_reservedNumber = 0;
}

/** grcMeshVertex::operator= @ 0x8212B750 | size: 0xE0 (was CopyElement224) */
grcMeshVertex& grcMeshVertex::operator=(const grcMeshVertex& other) {
    memcpy(m_position, other.m_position, sizeof(m_position));
    m_binding = other.m_binding;
    memcpy(m_normal, other.m_normal, sizeof(m_normal));
    memcpy(m_diffuse, other.m_diffuse, sizeof(m_diffuse));
    m_texCoordCount = other.m_texCoordCount;
    m_tangentCount = other.m_tangentCount;
    memcpy(m_texCoords, other.m_texCoords, sizeof(m_texCoords));
    m_tangents[0] = other.m_tangents[0];
    m_reservedNumber = other.m_reservedNumber;
    memcpy(m_reservedVector, other.m_reservedVector, sizeof(m_reservedVector));
    return *this;
}

// ── Parts of a material ──────────────────────────────────────────────────────────────────────────

mshTextPair::~mshTextPair() {
    rage_free(m_pSecond);
    rage_free(m_pFirst);
}

/** Copies both texts. The original makes a copy too many of the second one and loses it. */
mshTextPair& mshTextPair::operator=(const mshTextPair& other) {
    rage_free(m_pSecond);
    char* const pCopy = rage_strDuplicate(other.m_pFirst);
    rage_free(m_pFirst);
    m_pFirst = pCopy;
    // m_pSecond is freed a second time here, as in the original. Nothing fills it, so it is always null.
    char* const pLost = rage_strDuplicate(other.m_pSecond);
    char* const pSecondCopy = rage_strDuplicate(pLost);
    rage_free(m_pSecond);
    m_pSecond = pSecondCopy;
    return *this;
}

mshChannel::~mshChannel() {
    delete[] m_pData;
}

/** mshChannel::operator= @ 0x8212B690 | size: 0xBC */
mshChannel& mshChannel::operator=(const mshChannel& other) {
    delete[] m_pData;
    m_id = other.m_id;
    m_count = other.m_count;
    m_wordsPerVertex = other.m_wordsPerVertex;
    const int wordCount = m_count * m_wordsPerVertex;
    m_pData = new uint32_t[wordCount];
    for (int i = 0; i < wordCount; ++i) {
        m_pData[i] = other.m_pData[i];
    }
    return *this;
}

/** mshChannel::SetVertexCount @ 0x82130048 | size: 0xE8. The data of new vertices is not initialised. */
void mshChannel::SetVertexCount(int count) {
    uint32_t* const pData = new uint32_t[count * m_wordsPerVertex];
    const int keptCount = m_count > count ? count : m_count;
    const int wordCount = keptCount * m_wordsPerVertex;
    for (int i = 0; i < wordCount; ++i) {
        pData[i] = m_pData[i];
    }
    delete[] m_pData;
    m_pData = pData;
    m_count = count;
}

// ── Material ─────────────────────────────────────────────────────────────────────────────────────

/** mshMaterial::~mshMaterial @ 0x820EEA70 | size: 0xA4 - only what the members do */
mshMaterial::~mshMaterial() {
}

/** mshMaterial::operator= @ 0x8212B830 | size: 0x134 */
mshMaterial& mshMaterial::operator=(const mshMaterial& other) {
    m_name = other.m_name;
    m_primitives = other.m_primitives;
    m_textPairs = other.m_textPairs;
    m_channels = other.m_channels;
    m_vertices = other.m_vertices;
    m_priority = other.m_priority;
    m_texCoordCount = other.m_texCoordCount;
    m_tangentCount = other.m_tangentCount;
    return *this;
}

/** mshMaterial::AddVertex @ 0x821310C8 | size: 0xE0 */
int mshMaterial::AddVertex(const float* pPosition, const grcMeshBinding& binding, const float* pNormal,
                           const float* pColor, int texCoordCount, const float (*pTexCoords)[2],
                           int /*tangentCount*/, const void* /*pTangents*/) {
    const int index = m_vertices.m_count;
    grcMeshVertex& vertex = m_vertices.Append();
    memcpy(vertex.m_position, pPosition, sizeof(vertex.m_position));
    vertex.m_binding = binding;
    memcpy(vertex.m_normal, pNormal, sizeof(vertex.m_normal));
    memcpy(vertex.m_diffuse, pColor, sizeof(vertex.m_diffuse));
    vertex.m_texCoordCount = texCoordCount;
    if (texCoordCount > m_texCoordCount) {
        m_texCoordCount = texCoordCount;
    }
    for (int i = 0; i < texCoordCount; ++i) {
        vertex.m_texCoords[i][0] = pTexCoords[i][0];
        vertex.m_texCoords[i][1] = pTexCoords[i][1];
    }
    vertex.m_reservedNumber = 0;
    return index;
}

/**
 * mshMaterial::Merge @ 0x82130518 | size: 0x480
 *
 * Indices must fit in 16 bits. Two more are counted for each primitive, because strips can later be joined with
 * repeated vertices. The last index is repeated here if the next strip would otherwise face the wrong way.
 */
bool mshMaterial::Merge(const mshMaterial& other) {
    constexpr int kMaxCount = 0xFFFF;

    if (m_channels.m_count != other.m_channels.m_count) {
        rage_DebugLog("Different number of channels in materials, cannot merge");
        return false;
    }
    for (int i = 0; i < m_channels.m_count; ++i) {
        if (m_channels[i].m_id != other.m_channels[i].m_id) {
            rage_DebugLog("Channel names don't match");
            return false;
        }
        if (m_channels[i].m_wordsPerVertex != other.m_channels[i].m_wordsPerVertex) {
            rage_DebugLog("Channel field counts don't match");
            return false;
        }
    }
    if (m_vertices.m_count + other.m_vertices.m_count >= kMaxCount) {
        rage_DebugLog("Cannot merge material, too many resulting vertices");
        return false;
    }

    int indexCount = 0;
    for (int i = 0; i < m_primitives.m_count; ++i) {
        indexCount += m_primitives[i].m_indices.m_count + 2;
    }
    mshPrimitive& last = m_primitives[m_primitives.m_count - 1];
    int nextType = last.m_type;
    if ((last.m_indices.m_count & 1) != 0) {
        if (nextType == mshPrimitive::kTriStrip) {
            nextType = mshPrimitive::kTriStrip2;
        } else if (nextType == mshPrimitive::kTriStrip2) {
            nextType = mshPrimitive::kTriStrip;
        }
    }
    const bool repeatsLast = nextType != other.m_primitives[0].m_type;
    if (repeatsLast) {
        ++indexCount;
    }
    for (int i = 0; i < other.m_primitives.m_count; ++i) {
        indexCount += other.m_primitives[i].m_indices.m_count + 2;
    }
    if (indexCount >= kMaxCount) {
        rage_DebugLog("Cannot merge material, too many resulting indices");
        return false;
    }

    const int firstVertex = m_vertices.m_count;
    m_vertices.Reallocate(firstVertex + other.m_vertices.m_count);
    for (int i = 0; i < other.m_vertices.m_count; ++i) {
        m_vertices.Append() = other.m_vertices[i];
    }

    for (int i = 0; i < m_channels.m_count; ++i) {
        mshChannel& channel = m_channels[i];
        const mshChannel& from = other.m_channels[i];
        const int firstRecord = channel.m_count;
        channel.SetVertexCount(firstRecord + from.m_count);
        for (int j = 0; j < from.m_count; ++j) {
            for (int field = 0; field < channel.m_wordsPerVertex; ++field) {
                channel.At(firstRecord + j, field) = from.At(j, field);
            }
        }
    }

    if (repeatsLast) {
        const int32_t index = last.m_indices[last.m_indices.m_count - 1];
        last.m_indices.Append() = index;
    }
    m_primitives.Reallocate(m_primitives.m_count + other.m_primitives.m_count);
    for (int i = 0; i < other.m_primitives.m_count; ++i) {
        mshPrimitive& primitive = m_primitives.Append();
        primitive = other.m_primitives[i];
        for (int j = 0; j < primitive.m_indices.m_count; ++j) {
            primitive.m_indices[j] += firstVertex;
        }
    }
    return true;
}

// ── Mesh ─────────────────────────────────────────────────────────────────────────────────────────

/** mshMesh::mshMesh @ 0x8212B968 | size: 0x9C */
mshMesh::mshMesh() : m_bSkinned(false) {
    m_sphere = {0.0f, 0.0f, 0.0f, 0.0f};
    m_boxMatrix[0].x = 1.0f;
    m_boxMatrix[0].y = 0.0f;
    m_boxMatrix[0].z = 0.0f;
    m_boxMatrix[1].x = 0.0f;
    m_boxMatrix[1].y = 1.0f;
    m_boxMatrix[1].z = 0.0f;
    m_boxMatrix[2].x = 0.0f;
    m_boxMatrix[2].y = 0.0f;
    m_boxMatrix[2].z = 1.0f;
    m_boxMatrix[3] = {0.0f, 0.0f, 0.0f, 0.0f};
    m_boxSize = {0.0f, 0.0f, 0.0f, 0.0f};
    m_reserved[0] = 0;
    m_reserved[1] = 0;
    m_reserved[2] = 0;
    m_reserved[3] = 0;
}

/** mshMesh::~mshMesh @ 0x820F12E0 | size: 0x68 - only what the members do; the original also frees the mesh */
mshMesh::~mshMesh() {
}

/** mshMesh::CleanUp @ 0x8212BE20 | size: 0x11C */
void mshMesh::CleanUp() {
    for (int i = 0; i < m_materials.m_count; ++i) {
        m_materials[i].MergeSameVertices();
    }
    for (int i = 0; i < m_materials.m_count; ++i) {
        m_materials[i].Triangulate();
    }
    for (int i = 0; i < m_materials.m_count; ++i) {
        m_materials[i].RemoveDegenerates();
        if (m_materials[i].m_primitives.m_count == 0) {
            m_materials.Delete(i);
            --i;
        }
    }
}

static bool s_bMergesAllMaterials = false;    // @ 0x826063C0  nothing sets it

static bool IsSameText(const char* pA, const char* pB) {
    return pA == pB || (pA != nullptr && pB != nullptr && strcmp(pA, pB) == 0);
}

/**
 * mshMesh::MergeSameMaterials @ 0x8212BA08 | size: 0x414
 *
 * With s_bMergesAllMaterials the names do not matter, and the textures of two materials share one texture: the first
 * gets the upper half, the second the lower half.
 */
void mshMesh::MergeSameMaterials() {
    mshArray<mshMaterial> merged(m_materials.m_count);
    rage::BitSet done(m_materials.m_count);

    if (s_bMergesAllMaterials && m_materials.m_count == 2) {
        mshArray<grcMeshVertex>& first = m_materials[0].m_vertices;
        for (int i = 0; i < first.m_count; ++i) {
            float (&texCoord)[2] = first[i].m_texCoords[0];
            float u = texCoord[0];
            const float v = texCoord[1] * 0.5f;
            if (u < 0.0f) {
                u += 1.0f;
            }
            texCoord[0] = u + 1.0f;
            texCoord[1] = 1.0f - (v + 1.0f);
        }
        mshArray<grcMeshVertex>& second = m_materials[1].m_vertices;
        for (int i = 0; i < second.m_count; ++i) {
            float (&texCoord)[2] = second[i].m_texCoords[0];
            texCoord[0] = texCoord[0] + 1.0f;
            texCoord[1] = 1.0f - (__builtin_fmaf(texCoord[1], 0.5f, 0.5f) + 1.0f);
        }
    }

    for (int i = 0; i < m_materials.m_count; ++i) {
        if (done.Test(i)) {
            continue;
        }
        done.Set(i);
        for (int j = i + 1; j < m_materials.m_count; ++j) {
            if (done.Test(j)) {
                continue;
            }
            if (!s_bMergesAllMaterials && !IsSameText(m_materials[i].m_name.m_pText, m_materials[j].m_name.m_pText)) {
                continue;
            }
            if (m_materials[i].Merge(m_materials[j])) {
                done.Set(j);
            }
        }
        merged.Append() = m_materials[i];
    }
    m_materials.TakeOver(merged);
}
