/**
 * grm_edge_model.cpp — The edges of a model, for shadow volumes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/grmodel/grm_edge_model.hpp"

#include <cstring>

#include "graphics/grc_texture.hpp"
#include "platform/platform.h"
#include "rage/at_array.hpp"
#include "rage/fiBinTokenizer.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/memory/alternate_allocator.hpp"
#include "platform/resource_arrays.hpp"

#if TT_PLATFORM_XBOX360
static_assert(sizeof(grmEdgeModel) == 0x3C, "size of grmEdgeModel");
static_assert(sizeof(grmEdgeModel::Packet) == 0x20, "size of grmEdgeModel::Packet");
#endif

using Vertex = grmEdgeModel::Vertex;
using Triangle = grmEdgeModel::Triangle;
using Edge = grmEdgeModel::Edge;
using Packet = grmEdgeModel::Packet;

// ── Packets ──────────────────────────────────────────────────────────────────────────────────────

Packet::Packet()
    : m_pVertices(nullptr), m_pTriangles(nullptr), m_pEdges(nullptr), m_reservedArray(0), m_vertexCount(0),
      m_triangleCount(0), m_edgeCount(0), m_reservedCount(0) {
}

/** Inlined in the function that deletes an array of packets (0x82375E30). */
Packet::~Packet() {
    delete[] m_pVertices;
    delete[] m_pTriangles;
    delete[] m_pEdges;
}

template <class T>
static void CopyArray(T*& pTarget, const T* pSource, int count) {
    delete[] pTarget;
    pTarget = new T[count];
    for (int i = 0; i < count; ++i) {
        pTarget[i] = pSource[i];
    }
}

/** grmEdgeModel::Packet::operator= @ 0x82376130 | size: 0x370 */
Packet& Packet::operator=(const Packet& other) {
    m_vertexCount = other.m_vertexCount;
    CopyArray(m_pVertices, other.m_pVertices, m_vertexCount);
    m_triangleCount = other.m_triangleCount;
    CopyArray(m_pTriangles, other.m_pTriangles, m_triangleCount);
    m_edgeCount = other.m_edgeCount;
    CopyArray(m_pEdges, other.m_pEdges, m_edgeCount);
    return *this;
}

// ── Division into packets ────────────────────────────────────────────────────────────────────────

namespace {

/** What the packet that is being filled has. The arrays hold indices in the arrays of the whole model; the maps
 *  give the index in the packet for each index in the model. */
struct PacketBuilder {
    static constexpr int kGrowBy = 16;

    PacketBuilder(int vertexCount, int triangleCount) {
        FillMap(m_vertexMap, vertexCount);
        FillMap(m_triangleMap, triangleCount);
    }

    static void FillMap(atArray<uint16_t>& map, int count) {
        for (int i = 0; i < count; ++i) {
            map.Append(kGrowBy) = 0xFFFF;
        }
    }
    void ResetIndices() {
        m_vertices.Reset();
        m_triangles.Reset();
        m_edges.Reset();
    }
    /** For the next packet. */
    void Reset(int vertexCount, int triangleCount) {
        ResetIndices();
        m_vertexMap.Reset();
        FillMap(m_vertexMap, vertexCount);
        m_triangleMap.Reset();
        FillMap(m_triangleMap, triangleCount);
    }

    static bool Has(const atArray<int32_t>& indices, int index) {
        for (int i = 0; i < indices.GetCount(); ++i) {
            if (indices[i] == index) {
                return true;
            }
        }
        return false;
    }
    void AddVertex(int vertex) {
        m_vertexMap[vertex] = static_cast<uint16_t>(m_vertices.GetCount());
        m_vertices.Append(kGrowBy) = vertex;
    }
    void AddTriangle(int triangle) {
        m_triangleMap[triangle] = static_cast<uint16_t>(m_triangles.GetCount());
        m_triangles.Append(kGrowBy) = triangle;
    }

    void Finish(Packet& packet, const atArray<Vertex>& vertices, atArray<Triangle>& triangles,
                const atArray<Edge>& edges) const;

    atArray<int32_t>  m_vertices;
    atArray<int32_t>  m_triangles;
    atArray<int32_t>  m_edges;
    atArray<uint16_t> m_vertexMap;
    atArray<uint16_t> m_triangleMap;
};

void PacketBuilder::Finish(Packet& packet, const atArray<Vertex>& vertices, atArray<Triangle>& triangles,
                           const atArray<Edge>& edges) const {
    packet.m_pVertices = new Vertex[m_vertices.GetCount()];
    packet.m_vertexCount = m_vertices.GetCount();
    for (int i = 0; i < packet.m_vertexCount; ++i) {
        packet.m_pVertices[i] = vertices[m_vertices[i]];
    }
    packet.m_pTriangles = new Triangle[m_triangles.GetCount()];
    packet.m_triangleCount = m_triangles.GetCount();
    for (int i = 0; i < packet.m_triangleCount; ++i) {
        Triangle& source = triangles[m_triangles[i]];
        Triangle& target = packet.m_pTriangles[i];
        for (int j = 0; j < 3; ++j) {
            target.m_vertices[j] = static_cast<int16_t>(m_vertexMap[source.m_vertices[j]]);
        }
        target.m_isOwned = source.m_isOwned;
        source.m_isOwned = 0;
    }
    packet.m_pEdges = new Edge[m_edges.GetCount()];
    packet.m_edgeCount = m_edges.GetCount();
    for (int i = 0; i < packet.m_edgeCount; ++i) {
        const Edge& source = edges[m_edges[i]];
        Edge& target = packet.m_pEdges[i];
        target.m_vertices[0] = static_cast<int16_t>(m_vertexMap[source.m_vertices[0]]);
        target.m_vertices[1] = static_cast<int16_t>(m_vertexMap[source.m_vertices[1]]);
        target.m_triangles[0] = static_cast<int16_t>(m_triangleMap[source.m_triangles[0]]);
        target.m_triangles[1] =
            source.m_triangles[1] < 0 ? int16_t(-1) : static_cast<int16_t>(m_triangleMap[source.m_triangles[1]]);
    }
}

}  // namespace

/** Fills packets, which must be empty, and returns how many. Part of grmEdgeModel::Load. */
static int DivideEdges(Packet* pPackets, PacketBuilder& builder, const atArray<Vertex>& vertices,
                       atArray<Triangle>& triangles, const atArray<Edge>& edges) {
    static constexpr int kMaxSize = grmEdgeModel::kMaxPacketSize;
    int packetCount = 0;
    for (int i = 0; i < edges.GetCount(); ++i) {
        const Edge& edge = edges[i];
        // The original also takes the triangle -1 of a border for a new one if the packet is empty: it reads what is in
        // memory before the first triangle and writes before the map of triangles. This is left out on purpose. The
        // game has no *.em files, so its data never comes here.
        bool isNewTriangle[2];
        bool isNewVertex[2][3];
        int newTriangleCount = 0;
        int newVertexCount = 0;
        const auto findNew = [&] {
            newTriangleCount = newVertexCount = 0;
            for (int side = 0; side < 2; ++side) {
                const int triangle = edge.m_triangles[side];
                isNewTriangle[side] = triangle >= 0 && !PacketBuilder::Has(builder.m_triangles, triangle);
                newTriangleCount += isNewTriangle[side];
                for (int j = 0; j < 3; ++j) {
                    // A new vertex of both triangles is added twice; the second copy is the one in use.
                    isNewVertex[side][j] = isNewTriangle[side] && !PacketBuilder::Has(builder.m_vertices,
                                                                                      triangles[triangle].m_vertices[j]);
                    newVertexCount += isNewVertex[side][j];
                }
            }
        };
        findNew();
        if (builder.m_edges.GetCount() == kMaxSize ||
            builder.m_triangles.GetCount() + newTriangleCount > kMaxSize ||
            builder.m_vertices.GetCount() + newVertexCount > kMaxSize) {
            builder.Finish(pPackets[packetCount++], vertices, triangles, edges);
            builder.Reset(vertices.GetCount(), triangles.GetCount());
            findNew();
        }

        builder.m_edges.Append(PacketBuilder::kGrowBy) = i;
        for (int side = 0; side < 2; ++side) {
            if (isNewTriangle[side]) {
                builder.AddTriangle(edge.m_triangles[side]);
            }
        }
        for (int side = 0; side < 2; ++side) {
            for (int j = 0; j < 3; ++j) {
                if (isNewVertex[side][j]) {
                    builder.AddVertex(triangles[edge.m_triangles[side]].m_vertices[j]);
                }
            }
        }
    }
    if (builder.m_edges.GetCount() != 0) {
        builder.Finish(pPackets[packetCount++], vertices, triangles, edges);
        builder.ResetIndices();
    }
    return packetCount;
}

// ── The model ────────────────────────────────────────────────────────────────────────────────────

grmEdgeModel::grmEdgeModel(const grcResourceMap& map) {
    PlacePackets(map, m_pPackets, m_packetCount);
}

/** grmEdgeModel::PlacePackets @ 0x82378118 | size: 0x100 */
void grmEdgeModel::PlacePackets(const grcResourceMap& map, Packet*& pPackets, int count) {
    map.Fixup(pPackets);
    for (int i = 0; pPackets != nullptr && i < count; ++i) {
        map.Fixup(pPackets[i].m_pVertices);
        map.Fixup(pPackets[i].m_pTriangles);
        map.Fixup(pPackets[i].m_pEdges);
    }
}

/** grmEdgeModel::~grmEdgeModel @ 0x82375DB8 | size: 0x74 */
grmEdgeModel::~grmEdgeModel() {
    hostResource_DeleteArray(m_pPackets, m_packetCount);
}

/** grmEdgeModel::Load @ 0x823764A0 | size: 0x176C (growing the arrays: 0x82377C10, 0x82377D88, 0x82377EE8, 0x82378040) */
void grmEdgeModel::Load(rage::fiBaseTokenizer& tokenizer) {
    static constexpr int kGrowBy = 16;
    const int vertexCount = tokenizer.MatchIntField("verts:");
    const int triangleCount = tokenizer.MatchIntField("tris:");
    const int edgeCount = tokenizer.MatchIntField("edges:");
    m_bIsOptimized = tokenizer.MatchIntField("optimized:") != 0;

    // Everything but the final packets is in temporary memory.
    ThreadAllocators::SelectAlternate();
    atArray<Vertex> vertices;
    m_boneCount = 0;
    for (int i = 0; i < vertexCount; ++i) {
        Vertex& vertex = vertices.Append(kGrowBy);
        tokenizer.MatchVector3NoStageField("v", vertex.m_position);
        vertex.m_bone = tokenizer.GetInt();
        m_boneCount = m_boneCount > vertex.m_bone ? m_boneCount : vertex.m_bone;
    }
    ++m_boneCount;
    atArray<Triangle> triangles;
    for (int i = 0; i < triangleCount; ++i) {
        Triangle& triangle = triangles.Append(kGrowBy);
        triangle.m_vertices[0] = static_cast<int16_t>(tokenizer.MatchIntField("tri"));
        triangle.m_vertices[1] = static_cast<int16_t>(tokenizer.GetInt());
        triangle.m_vertices[2] = static_cast<int16_t>(tokenizer.GetInt());
        triangle.m_isOwned = 1;
    }
    atArray<Edge> edges;
    for (int i = 0; i < edgeCount; ++i) {
        Edge& edge = edges.Append(kGrowBy);
        tokenizer.SkipToken("e");
        edge.m_vertices[0] = static_cast<int16_t>(tokenizer.GetInt());
        edge.m_vertices[1] = static_cast<int16_t>(tokenizer.GetInt());
        edge.m_triangles[0] = static_cast<int16_t>(tokenizer.GetInt());
        edge.m_triangles[1] = static_cast<int16_t>(tokenizer.GetInt());
    }
    Packet packets[kMaxPackets];
    PacketBuilder builder(vertices.GetCount(), triangles.GetCount());
    m_packetCount = DivideEdges(packets, builder, vertices, triangles, edges);
    ThreadAllocators::Restore();

    m_pPackets = new Packet[m_packetCount];
    for (int i = 0; i < m_packetCount; ++i) {
        m_pPackets[i] = packets[i];
    }
    if (m_packetCount > 1) {
        rage_DebugLog(
            "Edgemodel packet count > 1, can cause shadow volume artifacts!  May need to increase packet size");
    }
    // The arrays above are freed with this allocator selected. The caller ends it.
    ThreadAllocators::SelectAlternate();
}

/** grmEdgeModel::Create @ 0x82375F40 | size: 0x1F0 */
grmEdgeModel* grmEdgeModel::Create(fiStream* pStream, const char* pName) {
    static constexpr int kVersionLength = 12;    // the version is the tenth character
    if (pStream == nullptr) {
        return nullptr;
    }
    char version[kVersionLength];
    fiStream_Read(pStream, version, kVersionLength);
    grmEdgeModel* pModel;
    if (version[9] == '1') {
        pModel = new grmEdgeModel;
        rage::fiAsciiTokenizer tokenizer;
        tokenizer.Start(pName, pStream);
        pModel->Load(tokenizer);
        ThreadAllocators::Restore();
    } else if (version[9] == '2') {
        pModel = new grmEdgeModel;
        rage::fiBinTokenizer tokenizer;
        tokenizer.Start(pName, pStream);
        pModel->Load(tokenizer);
        ThreadAllocators::Restore();
    } else {
        rage_DebugLog("grmEdgeModel::Create - '%s' is not an em file", pName);
        return nullptr;
    }
    strcpy(pModel->m_name, pName);
    return pModel;
}
