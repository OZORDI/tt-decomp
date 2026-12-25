/**
 * msh_mesh_serialize.cpp — the .mesh file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The same functions read and write. Files are written in version 8. Up to version 4 a file had an array for each kind
 * of vertex data, and vertices with one index into each of them; those files are converted while they are read.
 */
#include "rage/mesh/msh_serializer.hpp"

#include "rage/fiAssetManager.hpp"
#include "rage/fiBinTokenizer.hpp"
#include "rage/rage_string.h"

#include <cstring>

bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);    // @ 0x822E5908

namespace {

constexpr uint8_t kVersion = 8;

uint8_t s_fileVersion;    // @ 0x826063C1  from version 5 on

const char* const s_primitiveTypes[] = {    // @ 0x825D47F4
    "POINTS", "LINES", "TRIANGLES", "TRISTRIP", "TRISTRIP2", "QUADS", "POLYGON",
};

// ── Files up to version 4 ────────────────────────────────────────────────────────────────────────

/** Which indices a vertex of an old file has besides that of the position: one for each array with elements. */
enum OldVertexFields {
    kOldNormal = 1 << 0,
    kOldTangents = 1 << 1,
    kOldColor = 1 << 2,
    kOldTexCoord0 = 1 << 3,
    kOldTexCoord1 = 1 << 4,
};
int s_oldVertexFields;    // @ 0x825EB2EC

/** 48 bytes. */
struct mshOldSkinnedPosition {
    float          m_position[4];    // +0x00
    grcMeshBinding m_binding;        // +0x10
};

/** 32 bytes. Only in version 2, and not used. */
struct mshOldTangents {
    float m_tangent[4];     // +0x00
    float m_binormal[4];    // +0x10

    void Serialize(mshSerializer& s) {
        s.Vector3(m_tangent);
        s.Vector3(m_binormal);
    }
};

/** Indices into the arrays. 12 bytes. */
struct mshOldVertex {
    uint16_t m_position;        // +0x00
    uint16_t m_normal;          // +0x02
    uint16_t m_tangents;        // +0x04
    uint16_t m_color;           // +0x06
    uint16_t m_texCoords[2];    // +0x08

    void Serialize(mshSerializer& s);
};

/** 20 bytes. */
struct mshOldPrimitive {
    int32_t            m_type;        // +0x00
    uint16_t           m_priority;    // +0x04
    mshArray<uint16_t> m_indices;     // +0x08

    void Serialize(mshSerializer& s);
};

/** 20 bytes. [vector destructor @ 0x8212DB60] */
struct mshOldMaterial {
    ConstString               m_name;          // +0x00
    uint16_t                  m_priority;      // +0x04
    mshArray<mshOldPrimitive> m_primitives;    // +0x08

    void Serialize(mshSerializer& s);
};

/** SerializeOldPosition @ 0x8212C380 | size: 0x1D4 */
void SerializeOldPosition(mshSerializer& s, mshOldSkinnedPosition& value) {
    if (s.m_bWriting) {
        s.m_tokenizer.WriteIndent();
    }
    s.Value(value.m_position[0]);
    s.Value(value.m_position[1]);
    s.Value(value.m_position[2]);
    for (int32_t& index : value.m_binding.m_indices) {
        uint8_t byte = static_cast<uint8_t>(index);
        s.Value(byte);
        index = byte;
    }
    for (float& weight : value.m_binding.m_weights) {
        s.Value(weight);
    }
    s.EndLine();
}

} // namespace

template <>
inline void mshSerializer::Value(mshOldSkinnedPosition& value) {
    SerializeOldPosition(*this, value);
}

namespace {

/** mshOldVertex::Serialize @ 0x8212BFB8 | size: 0x1D8 */
void mshOldVertex::Serialize(mshSerializer& s) {
    s.Label("P");
    s.Value(m_position);
    s.EndLine();
    if ((s_oldVertexFields & kOldNormal) != 0) {
        s.Label("N");
        s.Value(m_normal);
        s.EndLine();
    }
    if ((s_oldVertexFields & kOldTangents) != 0) {
        s.Label("TB0");
        s.Value(m_tangents);
        s.EndLine();
    }
    if ((s_oldVertexFields & kOldColor) != 0) {
        s.Label("C0");
        s.Value(m_color);
        s.EndLine();
    }
    if ((s_oldVertexFields & kOldTexCoord0) != 0) {
        s.Label("T0");
        s.Value(m_texCoords[0]);
        s.EndLine();
    }
    if ((s_oldVertexFields & kOldTexCoord1) != 0) {
        s.Label("T1");
        s.Value(m_texCoords[1]);
        s.EndLine();
    }
}

/**
 * SerializePrimitiveType @ 0x82133C88 | size: 0x134
 *
 * A byte in a binary file, a name in a text file. Unknown names count as POINTS.
 */
void SerializePrimitiveType(mshSerializer& s, int32_t& type) {
    if (s.m_bWriting) {
        if (s.m_tokenizer.IsBinary()) {
            s.m_tokenizer.WriteByte(type);
        } else {
            s.m_tokenizer.WriteString(s_primitiveTypes[type]);
        }
        return;
    }
    if (s.m_tokenizer.IsBinary()) {
        type = s.m_tokenizer.GetByte();
        return;
    }
    char name[32];
    s.m_tokenizer.GetToken(name, sizeof(name));
    for (int i = 0; i < 7; ++i) {
        if (_stricmp(name, s_primitiveTypes[i]) == 0) {
            type = i;
            return;
        }
    }
    type = mshPrimitive::kPoints;
}

/** mshOldPrimitive::Serialize @ 0x8212C288 | size: 0xF8 */
void mshOldPrimitive::Serialize(mshSerializer& s) {
    s.BeginBlock();
    s.Label("Type");
    SerializePrimitiveType(s, m_type);
    s.EndLine();
    s.Label("Priority");
    s.Value(m_priority);
    s.EndLine();
    s.Label("Idx");
    s.NumberArray(m_indices);
    s.EndLine();
    s.EndBlock();
}

/** mshOldMaterial::Serialize @ 0x8212C190 | size: 0xF8 */
void mshOldMaterial::Serialize(mshSerializer& s) {
    s.BeginBlock();
    s.Label("Name");
    s.Value(m_name);
    s.EndLine();
    s.Label("Priority");
    s.Value(m_priority);
    s.EndLine();
    s.Label("Prim");
    s.Array(m_primitives);
    s.EndLine();
    s.EndBlock();
}

} // namespace

// ── The present format ───────────────────────────────────────────────────────────────────────────

/** mshPrimitive::Serialize @ 0x82133DC0 | size: 0xF8 */
void mshPrimitive::Serialize(mshSerializer& s) {
    s.BeginBlock();
    s.Label("Type");
    SerializePrimitiveType(s, m_type);
    s.EndLine();
    s.Label("Priority");
    s.Value(m_priority);
    s.EndLine();
    s.Label("Idx");
    s.NumberArray(m_indices);
    s.EndLine();
    s.EndBlock();
}

/**
 * grcMeshBinding::Serialize @ 0x82131D10 | size: 0x108
 *
 * Up to four weights, each with a bone behind it. A weight of 0 ends the list.
 */
void grcMeshBinding::Serialize(mshSerializer& s) {
    if (!s.m_bWriting) {
        for (int i = 0; i < 4; ++i) {
            m_indices[i] = 0;
            m_weights[i] = i == 0 ? 1.0f : 0.0f;
        }
    }
    for (int i = 0; i < 4; ++i) {
        s.Value(m_weights[i]);
        if (m_weights[i] == 0.0f) {
            return;
        }
        if (s.m_tokenizer.IsBinary()) {
            uint8_t index = static_cast<uint8_t>(m_indices[i]);
            s.Value(index);
            m_indices[i] = index;
        } else {
            s.Value(m_indices[i]);
        }
    }
}

/**
 * grcMeshVertex::Serialize @ 0x82130B68 | size: 0x284
 *
 * The counts of the file are not checked: there is room for 8 texture coordinates and one tangent.
 */
void grcMeshVertex::Serialize(mshSerializer& s) {
    s.Vector3(m_position);
    s.Separator("/");
    m_binding.Serialize(s);
    s.Separator("/");
    s.UnitVector(m_normal, true);
    s.Separator("/");
    s.Vector4(m_diffuse);
    s.Value(m_texCoordCount);
    for (int i = 0; i < m_texCoordCount; ++i) {
        s.Vector2(m_texCoords[i]);
    }
    s.Separator("/");
    s.Value(m_tangentCount);
    for (int i = 0; i < m_tangentCount; ++i) {
        s.UnitVector(m_tangents[i].m_tangent, false);
        s.UnitVector(m_tangents[i].m_binormal, false);
    }
    if (s_fileVersion > 6) {
        s.Separator("/");
        s.Value(m_reservedNumber);
        for (float& value : m_reservedVector) {
            s.Value(value);
        }
    }
}

/** mshChannel::Serialize @ 0x82130DF0 | size: 0x108 */
void mshChannel::Serialize(mshSerializer& s) {
    s.Value(m_id);
    s.Separator(":");
    s.Value(m_count);
    s.Value(m_wordsPerVertex);
    s.BeginBlock();
    const int wordCount = m_wordsPerVertex * m_count;
    if (!s.m_bWriting) {
        delete[] m_pData;
        m_pData = new uint32_t[wordCount];
    }
    int32_t* const pWords = reinterpret_cast<int32_t*>(m_pData);
    for (int i = 0; i < wordCount; ++i) {
        s.Value(pWords[i]);
    }
    s.EndBlock();
}

/** mshMaterial::Serialize @ 0x82130EF8 | size: 0x1CC */
void mshMaterial::Serialize(mshSerializer& s) {
    s.BeginBlock();
    s.Label("Name");
    s.Value(m_name);
    s.EndLine();
    s.Label("Priority");
    s.Value(m_priority);
    s.EndLine();
    s.Label("Prim");
    s.Array(m_primitives);
    s.EndLine();
    s.Label("Verts");
    s.Array(m_vertices);
    s.EndLine();
    if (!s.m_bWriting) {
        for (int i = 0; i < m_vertices.m_count; ++i) {
            const grcMeshVertex& vertex = m_vertices[i];
            if (vertex.m_texCoordCount > m_texCoordCount) {
                m_texCoordCount = vertex.m_texCoordCount;
            }
            if (vertex.m_tangentCount > m_tangentCount) {
                m_tangentCount = vertex.m_tangentCount;
            }
        }
    }
    if (s_fileVersion >= 8) {
        s.Label("Channels");
        s.Array(m_channels);
        s.EndLine();
    }
    s.EndBlock();
}

/**
 * mshMesh::Serialize @ 0x8212C558 | size: 0xB1C
 *
 * A binary file starts with its version. In versions 0 and 1 that byte says whether the mesh has bones.
 */
void mshMesh::Serialize(mshSerializer& s) {
    uint8_t version = 0;
    if (s.m_bWriting) {
        version = kVersion;
        s.Label("Version");
        s.Value(version);
        s.EndLine();
    } else if (s.m_tokenizer.IsBinary() || fiAsciiTokenizer_CheckToken(&s.m_tokenizer, "Version", true)) {
        version = static_cast<uint8_t>(s.m_tokenizer.GetByte());
    }

    s.BeginBlock();
    if (!s.m_bWriting && s.m_tokenizer.IsBinary() && version < 2) {
        reinterpret_cast<uint8_t&>(m_bSkinned) = version;
        version = 0;
    } else {
        s.Label("Skinned");
        s.Value(reinterpret_cast<uint8_t&>(m_bSkinned));
        s.EndLine();
    }

    if (version < 5) {
        mshArray<mshOldSkinnedPosition> skinnedPositions;
        mshArray<mshVector3>            positions;
        mshArray<mshVector3>            normals;
        mshArray<mshOldTangents>        tangents;
        mshArray<grcVector4>            colors;
        mshArray<grcVector2>            texCoords0;
        mshArray<grcVector2>            texCoords1;
        mshArray<mshOldVertex>          vertices;
        mshArray<mshOldMaterial>        materials;

        s.Label("PosSkin");
        s.Array(skinnedPositions);
        s.EndLine();
        s.Label("Pos");
        s.Array(positions);
        s.EndLine();
        s.Label("Nrm");
        s.Array(normals);
        s.EndLine();
        if (version == 2) {
            s.Label("TanBi0");
            s.Array(tangents);
            s.EndLine();
        }
        s.Label("Cpv");
        s.Array(colors);
        s.EndLine();
        s.Label("Tex0");
        s.Array(texCoords0);
        s.EndLine();
        s.Label("Tex1");
        s.Array(texCoords1);
        s.EndLine();

        s_oldVertexFields = 0;
        if (normals.m_count != 0) {
            s_oldVertexFields |= kOldNormal;
        }
        if (tangents.m_count != 0) {
            s_oldVertexFields |= kOldTangents;
        }
        if (colors.m_count != 0) {
            s_oldVertexFields |= kOldColor;
        }
        if (texCoords0.m_count != 0) {
            s_oldVertexFields |= kOldTexCoord0;
        }
        if (texCoords1.m_count != 0) {
            s_oldVertexFields |= kOldTexCoord1;
        }
        s.Label("Adj");
        s.Array(vertices);
        s.EndLine();
        s.Label("Mtl");
        s.Array(materials);
        s.EndLine();

        const grcMeshBinding noBinding = {{0, 0, 0, 0}, {1.0f, 0.0f, 0.0f, 0.0f}};
        const float noNormal[4] = {0.0f, 0.0f, 0.0f};
        const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        for (int i = 0; i < materials.m_count; ++i) {
            const mshOldMaterial& from = materials[i];
            mshMaterial& material = m_materials.Append();
            material.m_name = from.m_name.m_pText;
            material.m_priority = from.m_priority;
            for (int j = 0; j < from.m_primitives.m_count; ++j) {
                const mshOldPrimitive& fromPrimitive = from.m_primitives[j];
                mshPrimitive& primitive = material.m_primitives.Append();
                primitive.m_type = fromPrimitive.m_type;
                primitive.m_priority = fromPrimitive.m_priority;
                for (int k = 0; k < fromPrimitive.m_indices.m_count; ++k) {
                    const mshOldVertex& vertex = vertices[fromPrimitive.m_indices[k]];
                    grcVector2 texCoords[2] = {};
                    int texCoordCount = 0;
                    if (texCoords0.m_count != 0) {
                        texCoords[0] = texCoords0[vertex.m_texCoords[0]];
                        texCoordCount = 1;
                    }
                    if (texCoords1.m_count != 0) {
                        texCoords[1] = texCoords1[vertex.m_texCoords[1]];
                        texCoordCount = 2;
                    }
                    const float* const pColor = colors.m_count != 0 ? &colors[vertex.m_color].x : white;
                    const float* const pNormal = normals.m_count != 0 ? &normals[vertex.m_normal].x : noNormal;
                    const grcMeshBinding& binding =
                        m_bSkinned ? skinnedPositions[vertex.m_position].m_binding : noBinding;
                    const float* const pPosition =
                        m_bSkinned ? skinnedPositions[vertex.m_position].m_position : &positions[vertex.m_position].x;
                    primitive.m_indices.Append() = material.AddVertex(
                        pPosition, binding, pNormal, pColor, texCoordCount,
                        reinterpret_cast<const float (*)[2]>(texCoords), 0, nullptr);
                }
            }
        }
        CleanUp();
        for (int i = 0; i < m_materials.m_count; ++i) {
            m_materials[i].MakeStrips();
        }
    } else {
        s_fileVersion = version;
        s.Label("Mtl");
        s.Array(m_materials);
        s.EndLine();
    }

    s.Label("Offset");
    s.Array(m_offsets);
    s.EndLine();
    if (version >= 6) {
        s.Label("Sphere");
        s.Vector4(&m_sphere.x);
        s.EndLine();
        s.Label("BoxMatrix.a");
        s.Vector3(&m_boxMatrix[0].x);
        s.EndLine();
        s.Label("BoxMatrix.b");
        s.Vector3(&m_boxMatrix[1].x);
        s.EndLine();
        s.Label("BoxMatrix.c");
        s.Vector3(&m_boxMatrix[2].x);
        s.EndLine();
        s.Label("BoxMatrix.d");
        s.Vector3(&m_boxMatrix[3].x);
        s.EndLine();
        s.Label("BoxSize");
        s.Vector3(&m_boxSize.x);
        s.EndLine();
    }
    if (version >= 7) {
        for (int32_t& value : m_reserved) {
            s.Value(value);
        }
    }
    s.EndBlock();
}

/**
 * mshLoadMesh @ 0x820F2028 | size: 0x134
 *
 * The first byte of a binary file is 0x1A. A carriage return at the start of a text file is skipped.
 */
bool mshLoadMesh(const char* pName, mshMesh& mesh) {
    constexpr uint8_t kBinaryMark = 0x1A;

    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "mesh", 0, true);
    if (pStream == nullptr) {
        return false;
    }
    uint8_t first;
    const int size = fiStreamBuf_Read(pStream, &first, 1);
    if (size == 1 && first == kBinaryMark) {
        rage::fiBinTokenizer tokenizer;
        tokenizer.Start(pName, pStream);
        mshSerializer s(tokenizer, false);
        mesh.Serialize(s);
    } else {
        if (size != 1 || first != '\r') {
            fiStreamBuf_Reset(pStream, 0);
        }
        rage::fiAsciiTokenizer tokenizer;
        tokenizer.Start(pName, pStream);
        mshSerializer s(tokenizer, false);
        mesh.Serialize(s);
    }
    fiStreamBuf_Close(pStream);
    return true;
}
