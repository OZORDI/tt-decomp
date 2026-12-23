/**
 * fx_cloth_build.cpp - makes a cloth from a part of a drawable and its mesh
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game's own data has cloth in resource files and does not need this.
 * Vertices are those of the drawable, points those of the simulation: vertices
 * at the same position share a point.
 */

#include "fx_cloth.hpp"

#include "game/pong_drawable.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "physics/ph_bound_geometry.hpp"
#include "physics/ph_cloth_topology.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/memory/alternate_allocator.hpp"
#include "rage/mesh/msh_mesh.hpp"

#include <cmath>
#include <new>

extern "C" void nop_8240E6D0(const char* message, ...);
extern "C" char* rage_strDuplicate(const char* text);    // @ 0x820C29E0

extern uint32_t g_grmWriteFrame;  // @ 0x82606348

/** Stores the vertices the way a shader writes them to memory. @ 0x821576E0 */
extern void grcVertexBuffer_ConvertToMemExport(grcVertexBuffer* vertices);

namespace {

/** The additional data of a mesh that a cloth reads, one number for each vertex. */
enum ClothChannel {
    kPullOffset = 9,  // 1 = fixed to the skeleton if the largest distance is 0
    kUnknownChannel = 10,
    kMaxDistance = 21,
    kPullFactor = 22,
    kCompressWeight = 23,
    kSecondLengthScale = 24,
    kSecondCompressWeight = 25,
};

constexpr float kSamePosition = 1e-6f;         // @ 0x82079B10, for each coordinate
constexpr float kAdjacencyTolerance = 1e-12f;  // @ 0x82079C58
constexpr float kKeptVelocity = 0.975f;        // @ 0x82079FE4
constexpr float kFixedWeight = 0.999999f;      // @ 0x82079D58
constexpr int   kUnkC0Size = 32;

phVec4 ToVector(const grcVector3& v) {
    return {v.x, v.y, v.z, 0.0f};
}

bool IsNear(float a, float b) {
    return a >= b - kSamePosition && b + kSamePosition >= a;
}

float Read(const mshChannel& channel, int vertex) {
    return reinterpret_cast<const float&>(channel.At(vertex, 0));
}

int GetIndex(grcIndexBuffer& indices, int position) {
    if (!indices.m_bLocked) {
        indices.Lock();
    }
    return indices.m_indexSize == 2 ? static_cast<const uint16_t*>(indices.m_pLocked)[position]
                                    : static_cast<const int32_t*>(indices.m_pLocked)[position];
}

void SetIndex(grcIndexBuffer& indices, int position, int index) {
    indices.Lock();
    indices.Set(position, index);
}

template <class T> void Exchange(T& a, T& b) {
    const T old = a;
    a = b;
    b = old;
}

/** For arrays that may be missing. */
void Exchange(float* values, int a, int b) {
    if (values != nullptr) {
        Exchange(values[a], values[b]);
    }
}

void Exchange(float (*vectors)[4], int a, int b) {
    Exchange(reinterpret_cast<phVec4&>(vectors[a]), reinterpret_cast<phVec4&>(vectors[b]));
}

void SetAll(float (&vector)[4], float value) {
    reinterpret_cast<phVec4&>(vector) = phSplat(value);
}

}  // namespace

// ---------------------------------------------------------------------------
// The whole
// ---------------------------------------------------------------------------

/** fxCloth::fxCloth @ 0x820F95B0 | size: 0x7C0 (was rage_95B0) */
fxCloth::fxCloth(pongDrawable* drawable, const char* name, const mshMesh& mesh, int model, int unk64)
    : m_simulation(nullptr), m_pointOfVertex(nullptr), m_vertexOfPoint(nullptr), m_drawable(drawable), m_lod(0),
      m_model(model), m_geometry(0), m_timeStep(0.0f), m_isRunning(0), m_unk64(unk64), m_limitsDistance(1),
      m_unkDD(1), m_unkDE(0), m_thread(-1) {
    (void)name;

    phBoundGeometryLayout* bound;
    {
        AlternateAllocatorScope usesTemporaryMemory;
        bound = CreateBound();
    }
    const phPolygonLayout* const polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    rage::phVerletCloth* const simulation = new rage::phVerletCloth;
    phVerletCloth_Construct(simulation);
    m_simulation = reinterpret_cast<ClothSimulation*>(simulation);
    phVerletCloth_Init(simulation, phGuestPtr<const phVec4>(bound->m_pVertices), bound->m_vertexCount, polygons,
                       bound->m_polygonCount);
    simulation->m_keptVelocity = kKeptVelocity;
    {
        AlternateAllocatorScope usesTemporaryMemory;
        m_topology = new rage::phClothTopology();
        phClothTopology_Allocate(m_topology, simulation->m_simulatedCount, simulation->m_edgeCount,
                                 bound->m_polygonCount);
        phClothTopology_Build(m_topology, polygons, bound->m_polygonCount);
    }
    MatchPoints();
    {
        AlternateAllocatorScope usesTemporaryMemory;
        int vertexCount = 0;
        for (int i = 0; i < mesh.m_materials.m_count; ++i) {
            vertexCount += mesh.m_materials[i].m_vertices.m_count;
        }
        m_unkCC = new float[vertexCount];
        m_secondCompressWeights = new float[vertexCount];
        m_secondLengthScales = new float[vertexCount];
        m_compressWeights = new float[vertexCount];
        ReadOrDelete(m_secondLengthScales, mesh, kSecondLengthScale, 1.0f);
        ReadOrDelete(m_secondCompressWeights, mesh, kSecondCompressWeight, 0.7f);
        ReadOrDelete(m_unkCC, mesh, kUnknownChannel, 0.0f);
        ReadOrDelete(m_compressWeights, mesh, kCompressWeight, 0.25f);
    }
    FixPoints(mesh);
    BuildSecondEdges();

    for (int i = 0; i < 3; ++i) {
        m_unkE0[i][0] = m_unkE0[i][1] = m_unkE0[i][2] = 0.0f;
        m_unk104[i][0] = 0.25f;
        m_unk104[i][1] = 0.7f;
        m_unk104[i][2] = 1.0f;
    }

    // Each frame gets vertices of its own, which the CPU can write.
    grmGeometry& geometry = GetGeometry();
    geometry.m_bUsesFrames = true;
    geometry.CreateFrames();
    for (int i = 0; i < g_grmMemExportFrameCount; ++i) {
        if (geometry.m_pBuffers->m_pVertices[i] != nullptr) {
            grcVertexBuffer_ConvertToMemExport(geometry.m_pBuffers->m_pVertices[i]);
        }
    }
    geometry.m_format = *geometry.m_pBuffers->m_pVertices[0]->m_pFormat;
    grmReleaseDeclaration(geometry.m_pDeclaration);
    geometry.m_pDeclaration = grmGetDeclaration(&geometry.m_format, nullptr);

    grcVertexBuffer& vertices = GetVertices();
    m_restVertices = grcVertexBuffer::Create(vertices.m_count, 0, *vertices.m_pFormat, false);
    m_restVertices->CopyFrom(vertices);
    m_restVertices->Unlock();
    vertices.Unlock();
    (*drawable->m_lodGroup.m_pLods[0])[m_model]->m_bSkinned = false;
    {
        AlternateAllocatorScope usesTemporaryMemory;
        phGuestVCall<0>(bound, 1);
    }
    m_unkC0 = new char[kUnkC0Size];
    m_unkC0[0] = '\0';
}

// ---------------------------------------------------------------------------
// Bound
// ---------------------------------------------------------------------------

/**
 * fxCloth::CreateBound @ 0x820FB3C8 | size: 0x4F0 (was ph_B3C8)
 *
 * A mesh bound of the triangles. It comes from the alternate allocator, which
 * the caller has selected; what the buffers need does not.
 */
phBoundGeometryLayout* fxCloth::CreateBound() const {
    grcVertexBuffer& vertices = GetVertices();
    grcIndexBuffer& indices = GetIndices();
    const int vertexCount = vertices.m_count;
    const int triangleCount = indices.m_count / 3;

    phBoundGeometryLayout* const bound =
        static_cast<phBoundGeometryLayout*>(phBoundGeometry_Constructor(::operator new(sizeof(phBoundGeometryLayout))));
    phBoundGeometry_Allocate(bound, vertexCount, 1, triangleCount);
    phVec4* const corners = phGuestPtr<phVec4>(bound->m_pVertices);
    {
        UsualAllocatorScope usesUsualMemory;
        for (int i = 0; i < vertexCount; ++i) {
            corners[i] = ToVector(vertices.GetPosition(i));
        }
        vertices.Unlock();
    }
    for (int i = vertexCount; i < ((vertexCount + 3) & ~3); ++i) {
        corners[i] = phSplat(0.0f);
    }
    *phGuestPtr<uint32_t>(bound->m_pMaterials) = 0;
    {
        UsualAllocatorScope usesUsualMemory;
        // The original leaves the neighbours undefined if g_physicsDisabled (0x826064E0) is set.
        phPolygonLayout polygon = {{0.0f, 0.0f, 0.0f}, 0.0f, {0, 0, 0, 0}, {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}};
        for (int i = 0; i < triangleCount; ++i) {
            for (int corner = 0; corner < 3; ++corner) {
                polygon.m_vertex[corner] = static_cast<uint16_t>(GetIndex(indices, i * 3 + corner));
            }
            polygon.m_vertex[3] = 0;
            phPolygon_ComputeNormalAndArea(&polygon, corners);
            phGuestPtr<phPolygonLayout>(bound->m_pPolygons)[i] = polygon;
        }
        indices.Unlock();
    }
    phGuestVCall<40>(bound);
    alignas(16) phVec4 centre;
    phGuestVCall<38>(bound, &centre);
    bound->m_cgOffset = centre;
    bound->m_hasCGOffset = 1;
    return bound;
}

// ---------------------------------------------------------------------------
// Vertices and points
// ---------------------------------------------------------------------------

grcIndexBuffer& fxCloth::GetIndices() const {
    const grmGeometry& geometry = GetGeometry();
    return *geometry.m_pBuffers->m_pIndices[geometry.m_bUsesFrames ? g_grmWriteFrame : 0];
}

/** What to add to a point to get the position of its vertices. The first vertex must be at the first point. */
phVec4 fxCloth::GetPointOffset() const {
    return ToVector(GetVertices().GetPosition(0)) - reinterpret_cast<phVec4&>(m_simulation->m_points.m_positions[0]);
}

/** The first point at a position, -1 if there is none. */
int fxCloth::FindPoint(const phVec4& position, const phVec4& offset) const {
    const ClothPoints& points = m_simulation->m_points;
    for (int i = 0; i < points.m_count; ++i) {
        const float* const point = points.m_positions[i];
        if (IsNear(position.x, point[0] + offset.x) && IsNear(position.y, point[1] + offset.y) &&
            IsNear(position.z, point[2] + offset.z)) {
            return i;
        }
    }
    return -1;
}

/** Fills m_vertexOfPoint: the last vertex at each point, or -1. */
void fxCloth::InvertPointOfVertex() {
    const int vertexCount = GetVertices().m_count;
    for (int point = 0; point < m_simulation->m_points.m_count; ++point) {
        m_vertexOfPoint[point] = -1;
        for (int i = 0; i < vertexCount; ++i) {
            if (m_pointOfVertex[i] == point) {
                m_vertexOfPoint[point] = i;
            }
        }
    }
}

/** fxCloth::MatchPoints @ 0x820FB8B8 | size: 0x29C (was xe_B8B8) */
void fxCloth::MatchPoints() {
    grcVertexBuffer& vertices = GetVertices();
    vertices.CreateAdjacency(kAdjacencyTolerance);
    m_pointOfVertex = new int32_t[vertices.m_count];
    m_vertexOfPoint = new int32_t[m_simulation->m_points.m_count];
    const phVec4 offset = GetPointOffset();
    for (int i = 0; i < vertices.m_count; ++i) {
        m_pointOfVertex[i] = FindPoint(ToVector(vertices.GetPosition(i)), offset);
    }
    InvertPointOfVertex();
}

// ---------------------------------------------------------------------------
// Data of the vertices
// ---------------------------------------------------------------------------

/**
 * fxCloth::ReadVertexData @ 0x820FBC28 | size: 0x1B0 (was SinglesNetworkClient_BC28_fw)
 *
 * Returns false if a material of the mesh does not have the channel. Each
 * material starts again with the first number; only the last one counts.
 */
bool fxCloth::ReadVertexData(float* values, const mshMesh& mesh, int channelId, float defaultValue) const {
    for (int i = 0; i < mesh.m_materials.m_count; ++i) {
        const mshMaterial& material = mesh.m_materials[i];
        const int index = material.FindChannel(channelId);
        if (index < 0) {
            return false;
        }
        const mshChannel& channel = material.m_channels[index];
        for (int point = 0; point < m_simulation->m_points.m_count; ++point) {
            values[point] = defaultValue;
        }
        for (int vertex = 0; vertex < channel.m_count; ++vertex) {
            values[vertex] = Read(channel, vertex);
        }
    }
    return true;
}

/** Without the data there is no array. */
void fxCloth::ReadOrDelete(float*& values, const mshMesh& mesh, int channelId, float defaultValue) const {
    if (!ReadVertexData(values, mesh, channelId, defaultValue)) {
        delete[] values;
        values = nullptr;
    }
}

/** fxCloth::CopyToPoints @ 0x820FBDD8 | size: 0x98 (was pongShadowMap_BDD8_p42) */
void fxCloth::CopyToPoints(const float* ofVertices, float* ofPoints) const {
    const int vertexCount = GetVertices().m_count;
    for (int i = 0; i < vertexCount; ++i) {
        ofPoints[m_pointOfVertex[i]] = ofVertices[i];
    }
}

// ---------------------------------------------------------------------------
// Fixed points
// ---------------------------------------------------------------------------

/**
 * Reads how far the vertices may get from the skeleton and how they are pulled
 * back. Lists the ones that may not move at all and returns their number.
 */
int fxCloth::ReadPulls(const mshMesh& mesh, int* fixedVertices) {
    int fixedCount = 0;
    for (int i = 0; i < mesh.m_materials.m_count; ++i) {
        const mshMaterial& material = mesh.m_materials[i];
        const int offsets = material.FindChannel(kPullOffset);
        const int distances = material.FindChannel(kMaxDistance);
        const int factors = material.FindChannel(kPullFactor);
        if (offsets < 0) {
            continue;
        }
        const bool hasDistances = distances >= 0;  // the factors must be there too then
        const mshChannel& offsetChannel = material.m_channels[offsets];
        for (int vertex = 0; vertex < offsetChannel.m_count; ++vertex) {
            const float offset = Read(offsetChannel, vertex);
            const float maxDistance = hasDistances ? Read(material.m_channels[distances], vertex) : 0.0f;
            SetAll(m_pullOffsets[vertex], offset);
            SetAll(m_maxDistances[vertex], maxDistance);
            SetAll(m_pullFactors[vertex], hasDistances ? Read(material.m_channels[factors], vertex) : 0.0f);
            if (offset >= kFixedWeight && std::fabs(maxDistance) < kSamePosition) {
                fixedVertices[fixedCount++] = vertex;
            }
        }
    }
    return fixedCount;
}

/** Leaves only the first of the listed vertices at each point. Returns the new number. */
int fxCloth::RemoveSamePoints(int* list, int count) const {
    for (int i = 1; i < count; ++i) {
        for (int k = 0; k < i; ++k) {
            if (m_pointOfVertex[list[i]] == m_pointOfVertex[list[k]]) {
                --count;
                for (int next = i; next < count; ++next) {
                    list[next] = list[next + 1];
                }
                --i;
                break;
            }
        }
    }
    return count;
}

/** Exchanges two vertices of the drawable and everything that is kept for them, except m_pointOfVertex. */
void fxCloth::MoveVertexToFront(int vertex, int place) {
    grcIndexBuffer& indices = GetIndices();
    for (int i = 0; i < indices.m_count; ++i) {
        const int index = GetIndex(indices, i);
        if (index == vertex) {
            SetIndex(indices, i, place);
        } else if (index == place) {
            SetIndex(indices, i, vertex);
        }
    }
    GetVertices().SwapVertices(vertex, place);
    Exchange(m_pullOffsets, vertex, place);
    Exchange(m_maxDistances, vertex, place);
    Exchange(m_pullFactors, vertex, place);
    Exchange(m_unkCC, vertex, place);
    Exchange(m_secondCompressWeights, vertex, place);
    Exchange(m_secondLengthScales, vertex, place);
    Exchange(m_compressWeights, vertex, place);
}

/**
 * fxCloth::FixPoints @ 0x820FBE70 | size: 0xC18 (was grc_BE70)
 *
 * Puts the vertices that follow the skeleton, and their points, before all
 * others. The numbers in the list are not changed when a listed vertex has to
 * make room for another one.
 */
void fxCloth::FixPoints(const mshMesh& mesh) {
    grcVertexBuffer& vertices = GetVertices();
    int* const fixedVertices = static_cast<int*>(__builtin_alloca(vertices.m_count * sizeof(int)));
    m_pullOffsets = new float[vertices.m_count][4];
    m_maxDistances = new float[vertices.m_count][4];
    m_pullFactors = new float[vertices.m_count][4];
    const phVec4 offset = GetPointOffset();
    m_fixedVertexCount = RemoveSamePoints(fixedVertices, ReadPulls(mesh, fixedVertices));

    int32_t* fixedPoints = nullptr;
    if (m_fixedVertexCount != 0) {
        AlternateAllocatorScope usesTemporaryMemory;
        fixedPoints = new int32_t[m_fixedVertexCount];
    }
    for (int i = 0; i < m_fixedVertexCount; ++i) {
        fixedPoints[i] = m_pointOfVertex[fixedVertices[i]];
    }
    float* compressWeights = nullptr;
    if (m_compressWeights != nullptr) {
        AlternateAllocatorScope usesTemporaryMemory;
        compressWeights = new float[m_simulation->m_points.m_count];
        CopyToPoints(m_compressWeights, compressWeights);
    }
    const uint16_t pointCount = static_cast<uint16_t>(m_fixedVertexCount);
    rage::phClothArray list = {phGuestAddress(fixedPoints), pointCount, pointCount};
    const rage::phClothSwapCallback callback = {phGuestAddress(this),
                                                phGuestAddress(reinterpret_cast<const void*>(&fxCloth::SwapPoints))};
    phVerletCloth_FixVertices(m_simulation->AsVerletCloth(), &list, m_topology, &callback, compressWeights);

    for (int i = 0; i < m_fixedVertexCount; ++i) {
        MoveVertexToFront(fixedVertices[i], i);
    }
    for (int i = 0; i < vertices.m_count; ++i) {
        const int point = FindPoint(ToVector(vertices.GetPosition(i)), offset);
        if (point >= 0) {
            m_pointOfVertex[i] = point;
        } else {
            nop_8240E6D0("Failed to match vertex %d", i);
        }
    }
    InvertPointOfVertex();
    GetIndices().Unlock();
    vertices.Unlock();
    {
        AlternateAllocatorScope usesTemporaryMemory;
        delete[] compressWeights;
    }
    delete[] fixedPoints;
}

// ---------------------------------------------------------------------------
// Bone names
// ---------------------------------------------------------------------------

/** fxCloth::AllocateBoneNames @ 0x820FCEA8 | size: 0xD0 (was rage_CEA8) */
void fxCloth::AllocateBoneNames(int count) {
    m_boneNameCapacity = count;
    m_boneNameCount = 0;
    AlternateAllocatorScope usesTemporaryMemory;
    m_boneNames = new char*[static_cast<uint32_t>(count)];
}

/** fxCloth::AddBoneName @ 0x820FCF78 | size: 0xB0 (was rage_CF78) */
void fxCloth::AddBoneName(const char* name) {
    AlternateAllocatorScope usesTemporaryMemory;
    m_boneNames[m_boneNameCount++] = rage_strDuplicate(name);
}

/**
 * fxCloth::SwapPoints @ 0x820FBB58 | size: 0xD0 (was pongShadowMap_BB58_p44)
 *
 * Called after two points of the simulation have changed places. The original passes a jump to it (0x820FD1A0).
 */
void fxCloth::SwapPoints(fxCloth* cloth, int a, int b) {
    const int vertexCount = cloth->GetVertices().m_count;
    for (int i = 0; i < vertexCount; ++i) {
        int32_t& point = cloth->m_pointOfVertex[i];
        if (point == a) {
            point = b;
        } else if (point == b) {
            point = a;
        }
    }
    Exchange(cloth->m_vertexOfPoint[a], cloth->m_vertexOfPoint[b]);
}

// ---------------------------------------------------------------------------
// Second edges
// ---------------------------------------------------------------------------

/** Like CopyToPoints. If the vertices have no numbers, the array for the points is deleted. */
void fxCloth::CopyToPointsOrDelete(const float* ofVertices, float*& ofPoints) const {
    if (ofVertices != nullptr) {
        CopyToPoints(ofVertices, ofPoints);
    } else {
        AlternateAllocatorScope usesTemporaryMemory;
        delete[] ofPoints;
        ofPoints = nullptr;
    }
}

/**
 * fxCloth::BuildSecondEdges @ 0x820FCA88 | size: 0x298 (was xe_CA88)
 *
 * Makes the edges between points that are two edges apart. The caller also passes the mesh, which is not used.
 */
void fxCloth::BuildSecondEdges() {
    float* lengthScales;
    float* compressWeights;
    {
        AlternateAllocatorScope usesTemporaryMemory;
        lengthScales = new float[m_simulation->m_points.m_count];
        compressWeights = new float[m_simulation->m_points.m_count];
    }
    CopyToPointsOrDelete(m_secondLengthScales, lengthScales);
    CopyToPointsOrDelete(m_secondCompressWeights, compressWeights);
    phVerletCloth_BuildSecondEdges(m_simulation->AsVerletCloth(), m_topology, compressWeights, lengthScales);
    AlternateAllocatorScope usesTemporaryMemory;
    delete[] lengthScales;
    delete[] compressWeights;
}
