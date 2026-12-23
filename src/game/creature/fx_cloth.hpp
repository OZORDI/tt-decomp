/**
 * fx_cloth.hpp - a part of a drawable that moves as cloth
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

struct AnimSkeleton;
class pongDrawable;
struct grcIndexBuffer;
struct grcVertexBuffer;
struct grmGeometry;
class grmModel;
struct mshMesh;
namespace rage {
struct phClothTopology;
struct phVerletCloth;
}
struct phBoundGeometryLayout;
struct phVec4;

/** The physics instance that a cloth follows, as far as it is used here. */
struct ClothInstance {
    struct Archetype {
        uint8_t m_pad00[0x0C];  // +0x00
        void*   m_bound;        // +0x0C
    };
    uint32_t   m_vtable;      // +0x00
    Archetype* m_archetype;   // +0x04
    uint8_t    m_pad08[8];    // +0x08
    float      m_matrix[16];  // +0x10
};

/** The points a cloth consists of. */
struct ClothPoints {
    uint8_t  m_pad00[0x10];              // +0x00
    float  (*m_positions)[4];            // +0x10
    uint16_t m_count;                    // +0x14
    float  (*m_previousPositions)[4];    // +0x18
};

/** The start of the rage::phVerletCloth of src/physics. */
struct ClothSimulation {
    ClothInstance* m_instance;                // +0x000
    uint8_t        m_pad004[4];               // +0x004
    int32_t        m_firstFree;               // +0x008  the points before this one are not simulated
    ClothPoints    m_points;                  // +0x00C
    uint8_t        m_pad028[0x10];            // +0x028
    uint16_t       m_iterations;              // +0x038
    uint16_t       m_iterationsPerCollision;  // +0x03A
    uint8_t        m_pad03C[0x14];            // +0x03C
    float          m_slowFriction[4];         // +0x050  the same number four times
    uint8_t        m_pad060[0x50];            // +0x060
    float          m_lastMatrix[16];          // +0x0B0  of the instance
    float          m_lastPosition[4];         // +0x0F0  one step older than the matrix
    int32_t*       m_collisionParts;          // +0x100  parts of the composite bound of the instance
    uint16_t       m_collisionPartCount;      // +0x104
    uint8_t        m_pad106[0x6A];            // +0x106
    float          m_lastTimeStep;            // +0x170

    /** Makes the cloth follow a jump of the instance at once instead of trailing behind. */
    void SetMatrix(const float* matrix);

    /** The whole object. */
    rage::phVerletCloth* AsVerletCloth() { return reinterpret_cast<rage::phVerletCloth*>(this); }
};

/**
 * Moves the vertices of one part of a drawable with a cloth simulation, which
 * runs in a thread of its own. The simulated points that belong to the first
 * vertices are fixed to the skeleton.
 */
class fxCloth : public rage::datBase {  // vtable @ 0x8202FF28
public:
    /**
     * Makes a cloth of the first part of a model. The mesh is the one the model was made of; its additional data say
     * which vertices are fixed and how the others behave. `name` is not read. @ 0x820F95B0
     */
    fxCloth(pongDrawable* drawable, const char* name, const mshMesh& mesh, int model, int unk64);
    /** For an object that was loaded as a resource. @ 0x820F9DC0 */
    explicit fxCloth(const rage::ResourceMap& map);
    ~fxCloth() override;  // [0] @ 0x820F9D70 (body 0x820FA388)

    /** Puts the cloth on an instance in the pose of the skeleton and starts the thread. @ 0x820FA560 */
    void Start(ClothInstance* instance, const AnimSkeleton* skeleton, int player, bool isSecond);
    /** Moves all points to where the skeleton alone would put them. @ 0x820FAB78 */
    void Reset(const AnimSkeleton* skeleton);

    // Both use the alternate allocator.
    void AllocateBoneNames(int count);            // @ 0x820FCEA8
    void AddBoneName(const char* name);           // @ 0x820FCF78

    void StartThread(int player, bool isSecond);  // @ 0x820FAF28
    void StopThread();                            // @ 0x820FB320

private:
    static void RunThread(void* cloth);           // @ 0x820FAE38
    static void MoveFixedPoints(fxCloth* cloth);  // @ 0x820FB028
    void PushOutward(const atArray<int32_t>& points);  // @ 0x820FA628
    void UpdateVertices();                        // @ 0x820FCD20

    // fx_cloth_build.cpp
    phBoundGeometryLayout* CreateBound() const;                       // @ 0x820FB3C8
    void MatchPoints();                                               // @ 0x820FB8B8
    bool ReadVertexData(float* values, const mshMesh& mesh, int channel, float defaultValue) const;  // @ 0x820FBC28
    void ReadOrDelete(float*& values, const mshMesh& mesh, int channel, float defaultValue) const;
    void CopyToPoints(const float* ofVertices, float* ofPoints) const;  // @ 0x820FBDD8
    void FixPoints(const mshMesh& mesh);                              // @ 0x820FBE70
    int  FindPoint(const phVec4& position, const phVec4& offset) const;
    phVec4 GetPointOffset() const;
    void InvertPointOfVertex();
    int  ReadPulls(const mshMesh& mesh, int* fixedVertices);
    int  RemoveSamePoints(int* list, int count) const;
    static void SwapPoints(fxCloth* cloth, int a, int b);             // @ 0x820FBB58
    void CopyToPointsOrDelete(const float* ofVertices, float*& ofPoints) const;
    void BuildSecondEdges();                                          // @ 0x820FCA88
    void MoveVertexToFront(int vertex, int place);
    grcIndexBuffer& GetIndices() const;

    grmModel& GetModel() const;
    grmGeometry& GetGeometry() const;
    /** The vertices for the current frame. */
    grcVertexBuffer& GetVertices() const;
    grcVertexBuffer& SkinVertices(const AnimSkeleton* skeleton) const;
    grcVertexBuffer& SkinVertices(const float (*matrices)[16]) const;

public:
    atArray<uint32_t>  m_unk04;                // +0x04
    atArray<uint32_t>  m_unk0C;                // +0x0C
    atArray<int32_t>   m_outwardPoints[2];     // +0x14  see PushOutward
    ClothSimulation*   m_simulation;           // +0x24
    int32_t*           m_pointOfVertex;        // +0x28
    int32_t*           m_vertexOfPoint;        // +0x2C
    float            (*m_pullOffsets)[4];      // +0x30  see MoveFixedPoints
    float            (*m_maxDistances)[4];     // +0x34
    float            (*m_pullFactors)[4];      // +0x38
    pongDrawable*      m_drawable;             // +0x3C
    int32_t            m_lod;                  // +0x40
    int32_t            m_model;                // +0x44
    int32_t            m_geometry;             // +0x48
    void*              m_stopEvent;            // +0x4C
    void*              m_stoppedEvent;         // +0x50
    void*              m_startEvent;           // +0x54  set to wake the thread for one step
    void*              m_doneEvent;            // +0x58
    float              m_timeStep;             // +0x5C
    uint8_t            m_isRunning;            // +0x60
    uint8_t            m_pad61[3];             // +0x61
    int32_t            m_unk64;                // +0x64  0 = the fixed points are moved during the step
    int32_t            m_fixedVertexCount;     // +0x68
    grcVertexBuffer*   m_restVertices;         // +0x6C  not skinned
    char**             m_boneNames;            // +0x70  from the *.type file, never read; not set without them
    int32_t            m_boneNameCapacity;     // +0x74
    int32_t            m_boneNameCount;        // +0x78
    AnimSkeleton*      m_skeleton;             // +0x7C
    uint8_t            m_pad80[0x28];          // +0x80
    atArray<uint32_t>  m_unkA8;                // +0xA8
    atArray<uint32_t>  m_unkB0;                // +0xB0
    uint8_t            m_padB8[8];             // +0xB8
    char*              m_unkC0;                // +0xC0  room for 32, an empty string at first
    uint8_t            m_padC4[4];             // +0xC4
    // The constructor makes the next five with the alternate allocator. The arrays have a number for each vertex.
    rage::phClothTopology* m_topology;         // +0xC8
    float*             m_unkCC;                // +0xCC
    float*             m_secondCompressWeights;  // +0xD0
    float*             m_secondLengthScales;   // +0xD4
    float*             m_compressWeights;      // +0xD8
    uint8_t            m_limitsDistance;       // +0xDC
    uint8_t            m_unkDD;                // +0xDD
    uint8_t            m_unkDE;                // +0xDE
    uint8_t            m_padDF;                // +0xDF
    float              m_unkE0[3][3];          // +0xE0
    float              m_unk104[3][3];         // +0x104  0.25, 0.7 and 1 each time
    atArray<uint32_t>  m_unk128[9];            // +0x128
    int32_t            m_thread;               // +0x170  -1 = none
};
