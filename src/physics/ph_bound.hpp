/**
 * ph_bound.hpp — collision bounds: the shapes that objects touch each other with.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * phBound
 *   phBoundSphere, phBoundCapsule, phBoundTaperedCapsule   round shapes
 *   phBoundPolyhedron                                      polygons and vertices
 *     phBoundBox                                           with the arrays inside the object
 *     phBoundGeometry                                      a mesh of any shape
 *       phBoundGeomCullable, phBoundOctree, phBoundQuadtree  that can list the polygons near a place
 *       phMorphGeometry (ph_bound_morph.hpp)
 *   phBoundOTGrid       a grid of octrees
 *   phBoundRibbon       a strip between two curves
 *   phBoundSurface      a height field
 *   phBoundComposite    other bounds, each with a matrix
 *
 * The offsets are those of the original, where the vtable pointer has four bytes
 * too. Pointers inside a bound are 32-bit addresses, see phGuestPtr.
 *
 * A "part index" is a polygon, an edge or a vertex of one bound; a "component" is
 * a child of a composite or a cell of a grid. "World space" functions use the
 * copies that UpdateWorldSpace makes.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "platform/layout.h"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"
#include "physics/ph_material_mgr.hpp"

namespace rage {
struct Vector3;
}
using rage::Vector3;
template <class T> class cvCurve;
struct phImpactListLayout;
struct phMeshCut;
struct phOctree;
union phPolytreeCell;
struct phQuadtree;

enum phBoundType : uint8_t {
    PH_BOUND_SPHERE = 0,
    PH_BOUND_CAPSULE = 1,
    PH_BOUND_BOX = 2,
    PH_BOUND_GEOMETRY = 3,
    PH_BOUND_OCTREE = 4,
    PH_BOUND_QUADTREE = 5,
    PH_BOUND_OTGRID = 6,
    PH_BOUND_RIBBON = 7,
    PH_BOUND_SURFACE = 8,
    PH_BOUND_COMPOSITE = 9,
    PH_BOUND_MORPH_GEOMETRY = 12,
    PH_BOUND_TAPERED_CAPSULE = 13,
    PH_BOUND_UNSET = 0xFF,
};

namespace rage {

/** rage::phBoundBase. The image has no table of it. */
struct phBoundBase : datBase {};

/** rage::phBound [vtable @ 0x82057EF4] */
struct phBound : phBoundBase {
    /** Leaves m_worldCentroid as it is. @ 0x8228CE50 */
    phBound();
    /** For a bound in a resource, which has its fields already. */
    explicit phBound(const ResourceMap& /*map*/) {}
    phBound(const phBound&) = delete;
    phBound& operator=(const phBound& source);                                                      // @ 0x8228DA50

    /** Whether UpdateWorldSpace does anything. */
    virtual void SetUpdatesWorldSpace(bool updates);                                                // [1]  @ 0x8228CE18
    virtual bool UpdatesWorldSpace() const;                                                         // [2]  @ 0x8228CE20
    /** Computes the world-space copies for a bound at `matrix`. */
    virtual void UpdateWorldSpace(const phMat44* matrix);                                           // [3]  @ 0x8228D0E8
    virtual bool GetReservedAfterUpdateWorldSpace() const { return true; }                          // [4]  shared; no caller found, purpose unknown
    /** True only for a grid. */
    virtual bool IsOTGrid() const { return false; }                                                  // [5]  shared; no caller found, named after the class that returns true
    virtual void SetCentroidOffset(const phVec4* offset);                                           // [6]  @ 0x8228D178
    virtual void AddCentroidOffset(const phVec4* /*offset*/) {}                                     // [7]  shared
    virtual float GetVolume() const { return 0.0f; }                                                // [8]  shared
    /** Principal moments about the centroid. */
    virtual phVec4 GetInertia(float mass) const;                                                    // [9]  @ 0x8228CE38
    virtual int GetMaterialCount() const { return 1; }                                              // [10] shared
    virtual const phMaterial* GetMaterial(int index) const = 0;                                     // [11]
    virtual uint32_t GetMaterialId(int index) const = 0;                                            // [12]
    /** Uses one material for all of the bound. */
    virtual void SetMaterial(uint32_t /*materialId*/) {}                                            // [13] shared
    virtual const phMaterial* GetMaterialFromPartIndex(int partIndex, int component = 0) const;     // [14] @ 0x8228D2F0
    virtual const phMaterial* GetComponentMaterial(int component) const;                            // [15] the same
    virtual int GetMaterialIndexFromPartIndex(int /*partIndex*/, int /*component*/ = 0) const { return 0; }  // [16] shared
    virtual bool IsPolygonal(int /*component*/) const { return false; }                             // [17] shared

    // Tests in the space of the bound. `hit` may be null in all of them.

    /** Whether a point is inside. The hit tells how to push it out. */
    virtual bool ContainsPoint(const phVec4* /*point*/, phSegmentHit* /*hit*/) { return false; }    // [18] shared
    /** Where a segment enters, before `maxT`. */
    virtual bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) = 0;          // [19]
    /** Where a segment enters before `maxT` and leaves after `minT`. Returns the number of hits. */
    virtual int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                                    float minT) = 0;                                                // [20]
    virtual bool TestSphere(const phVec4* /*center*/, float /*radius*/, phSegmentHit* /*hit*/) { return false; }  // [21] shared
    /**
     * A sphere that moves by `travel`, which is `travelLength` long. With `firstContact` the hit is where the
     * surfaces first meet, otherwise where the sphere is deepest.
     */
    virtual bool TestMovingSphere(const phVec4* /*start*/, const phVec4* /*travel*/, float /*radius*/,
                                  float /*travelLength*/, phSegmentHit* /*hit*/, bool /*firstContact*/) {
        return false;
    }                                                                                               // [22] shared

    // The same in world space.

    /** With the values in vector registers: each component of `radius` and `outDepth` is the same. */
    virtual bool TestWorldSphereVec(const phVec4* /*center*/, phVec4* /*outPosition*/, phVec4* /*outNormal*/,
                                    phVec4* /*outDepth*/, const phVec4* /*radius*/) {
        return false;
    }                                                                                               // [23] shared
    virtual bool TestWorldSphere(const phVec4* /*center*/, float /*radius*/, phSegmentHit* /*hit*/) { return false; }  // [24] shared
    /** Tests a batch of segments and lists those that hit. Returns whether there are any. */
    virtual bool TestSegments(phBoundSegmentQuery* query);                                          // [25] @ 0x8228D450
    /** Whether an object with this bound can move. */
    virtual bool CanBecomeActive() const { return false; }                                          // [26] shared

    // Contacts of this bound, object A of the list, with object B. They return whether there are any.

    /** Picks one of the functions below. */
    virtual bool FindImpacts(phImpactListLayout* impacts);                                          // [27] @ 0x8228D978
    virtual bool FindImpactsToSphere(phImpactListLayout* /*impacts*/) { return false; }             // [28] shared
    virtual bool FindImpactsToCapsule(phImpactListLayout* /*impacts*/) { return false; }            // [29] shared
    virtual bool FindImpactsToBox(phImpactListLayout* /*impacts*/) { return false; }                // [30] shared
    virtual bool FindImpactsToPoly(phImpactListLayout* /*impacts*/) { return false; }               // [31] shared
    virtual bool FindReservedImpacts(phImpactListLayout* /*impacts*/) { return false; }             // [32] shared; FindImpacts does not know a type for it

    /** How far the bound reaches along `direction`, from its centroid or from the origin. */
    virtual float GetReach(const phVec4* direction, bool fromCentroid) const;                       // [33] @ 0x8228D9F8
    /** Makes this bound a copy with one reference. `source` must have the same type. */
    virtual void Copy(const phBound* source);                                                       // [34] @ 0x8228DA18
    virtual phBound* Clone() const;                                                                 // [35] @ 0x8228DB08
    /** Reads the rest of a text file of version 1.10, after the type. */
    virtual bool Load_v110(void* tokenizer);                                                        // [36] @ 0x8228DB60
    /** Computes the box and both radii from the shape. */
    virtual void CalculateExtents();                                                                // [37] @ 0x8228D438

    bool HasCentroidOffset() const;                                                                 // @ 0x8228DD88
    /**
     * Drops one reference, and with the last one deletes the bound if `destroy` is set. Returns the number of
     * references left. Without reference counting it does nothing and returns 1. @ 0x8228CEE0
     */
    int Release(bool destroy);
    void AddRef();
    void SetCGOffset(const phVec4* offset);                                                         // @ 0x8228D1B8
    void GetWorldCentroid(const phMat44* matrix, phVec4* outCentroid) const;                        // @ 0x8228D1D0
    /** The position in `matrix` unless the bound has an offset for its center of gravity. */
    void GetWorldCG(const phMat44* matrix, phVec4* outCG) const;                                    // @ 0x8228D250
    /** Puts the centroid in the middle of the box and computes both radii from the box. */
    void CenterOnBox();                                                                             // @ 0x8228CF78

    /** Null for a type that the library has no class for. @ 0x8228C1F0 */
    static phBound* CreateByType(uint8_t type);
    /**
     * Loads NAME.bnd, NAME/bound.bnd or NAME/bound/bound.bnd. Returns null without a file or for one that cannot
     * be read. @ 0x8228C3C0
     */
    static phBound* LoadFile(const char* name);
    /** Reads a bound that is part of a larger file. @ 0x8228CA78 */
    static phBound* LoadFromTokenizer(void* tokenizer);
    /** Makes a bound that came with a resource a live object. @ 0x8228DBC0 */
    static void Place(const ResourceMap& map, phBound* bound);

    uint8_t  m_type;                 // +0x04  phBoundType
    bool     m_hasCentroidOffset;    // +0x05  m_centroidOffset is not zero
    bool     m_hasCGOffset;          // +0x06
    bool     m_updatesWorldSpace;    // +0x07
    float    m_radiusAboutCentroid;  // +0x08
    float    m_radiusAboutOrigin;    // +0x0C
    phVec4   m_boxMax;               // +0x10
    phVec4   m_boxMin;               // +0x20
    phVec4   m_centroidOffset;       // +0x30
    phVec4   m_worldCentroid;        // +0x40
    phVec4   m_cgOffset;             // +0x50  center of gravity
    uint16_t m_refCount;             // +0x60
    uint16_t m_reservedAfterRefCount[7];  // +0x62  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBound, m_updatesWorldSpace, 0x07);
PH_CHECK_OFFSET32(phBound, m_boxMax, 0x10);
PH_CHECK_OFFSET32(phBound, m_centroidOffset, 0x30);
PH_CHECK_OFFSET32(phBound, m_refCount, 0x60);
TT_ASSERT_SIZE(phBound, 0x70);

/** rage::phBoundSphere [vtable @ 0x82058584]. Its radius is m_radiusAboutCentroid. */
struct phBoundSphere : phBound {
    /** Radius 1. @ 0x822954C8 */
    phBoundSphere();
    explicit phBoundSphere(const ResourceMap& map) : phBound(map) {}

    void SetCentroidOffset(const phVec4* offset) override {
        phBound::SetCentroidOffset(offset);
        CalculateExtents();
    }                                                                                               // [6]  shared
    void AddCentroidOffset(const phVec4* offset) override;                                          // [7]  @ 0x82295548
    float GetVolume() const override;                                                               // [8]  @ 0x822954A8
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x82295678
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x82295478
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x82295498
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x822954A0
    const phMaterial* GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/ = 0) const override {
        return GetMaterial(0);
    }                                                                                               // [14] shared
    const phMaterial* GetComponentMaterial(int /*component*/) const override { return GetMaterial(0); }  // [15] shared
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x82295C70
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x82295DC8
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x82295FA0
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x82296300
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x82296438
    bool TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal, phVec4* outDepth,
                            const phVec4* radius) override;                                         // [23] @ 0x82296B38
    bool TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) override;           // [24] @ 0x82296A10
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x82295898
    float GetReach(const phVec4* direction, bool fromCentroid) const override;                      // [33] @ 0x82295860
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822956A8
    void CalculateExtents() override;                                                               // [37] @ 0x82295598

    phVec4   m_radius;      // +0x70  in each component
    uint32_t m_materialId;  // +0x80
    uint32_t m_reservedAfterMaterial[3];    // +0x84  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundSphere, m_materialId, 0x80);
TT_ASSERT_SIZE(phBoundSphere, 0x90);

/**
 * rage::phBoundCapsule [vtable @ 0x82058AAC]: along the local y axis. Its parts are 0 for the cap at -y, 1 for the
 * cap at +y and 2 for the side.
 */
struct phBoundCapsule : phBound {
    /** Radius and length 1. @ 0x822A2E08 */
    phBoundCapsule();
    explicit phBoundCapsule(const ResourceMap& map) : phBound(map) {}

    void UpdateWorldSpace(const phMat44* matrix) override;                                          // [3]  @ 0x822A30C8
    void SetCentroidOffset(const phVec4* offset) override {
        phBound::SetCentroidOffset(offset);
        CalculateExtents();
    }                                                                                               // [6]  shared
    void AddCentroidOffset(const phVec4* offset) override {
        const phVec4 moved = m_centroidOffset + *offset;
        SetCentroidOffset(&moved);
    }                                                                                               // [7]  shared
    float GetVolume() const override;                                                               // [8]  @ 0x822A2DB0
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x822A3258
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x822A2DE0
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x8256FBD0
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x822A2E00
    const phMaterial* GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/ = 0) const override {
        return GetMaterial(0);
    }                                                                                               // [14] shared
    const phMaterial* GetComponentMaterial(int /*component*/) const override { return GetMaterial(0); }  // [15] shared
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x822A32B8
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x822A3490
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x822A3648
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822A3948
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x822A3DB0
    bool TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal, phVec4* outDepth,
                            const phVec4* radius) override;                                         // [23] @ 0x822A3C70
    bool TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) override;           // [24] @ 0x822A3B10
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x822A48D8
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x822A4DC8
    float GetReach(const phVec4* direction, bool fromCentroid) const override;                      // [33] @ 0x822A3268
    void Copy(const phBound* source) override;                                                      // [34] @ 0x822A2F28
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822A6828
    void CalculateExtents() override;                                                               // [37] @ 0x822A2FE8

    /** Sets the radius and the distance between the cap centers. The capsule is then centered on the origin. @ 0x822A2EA0 */
    void SetDimensions(float radius, float length);

    // In the frame of the capsule, where it is centered at the origin.
    bool ContainsPointInFrame(const phVec4* point) const;                                           // @ 0x822A4288
    /**
     * Crossings of a segment with the surface. Returns how many of them lie on the segment; a single one is always
     * stored as the near one. For each it gives the parameter, the place along the axis (0 at the -y cap center, 1
     * at the +y one; taken from the infinite cylinder) and the part. @ 0x822A4338
     */
    int ClipSegment(const phVec4* start, const phVec4* end, float* outNear, float* outFar, float* outAlongNear,
                    float* outAlongFar, int* outPartNear, int* outPartFar) const;
    /** Unit normal at a point on the surface of the given part. @ 0x822A4808 */
    phVec4 GetNormalAt(const phVec4* point, int part) const;

    phVec4   m_radius;      // +0x70  in each component
    phVec4   m_length;      // +0x80  in each component; distance between the cap centers
    phVec4   m_worldEndA;   // +0x90  cap center at local +y
    phVec4   m_worldEndB;   // +0xA0  cap center at local -y
    phVec4   m_worldAxis;   // +0xB0  unit vector from A to B
    uint32_t m_materialId;  // +0xC0
    uint32_t m_reservedAfterMaterial[3];  // +0xC4  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundCapsule, m_worldAxis, 0xB0);
PH_CHECK_OFFSET32(phBoundCapsule, m_materialId, 0xC0);
TT_ASSERT_SIZE(phBoundCapsule, 0xD0);

/**
 * rage::phBoundTaperedCapsule [vtable @ 0x82064FBC]: two balls of different radius on the local y axis, end A at -y
 * and end B at +y, joined by a cone. Its parts are 0 for the ball at end A, 1 for the one at end B and 2 for the side.
 *
 * Only the functions of slots 19, 23 and 24 treat it as tapered. The others use the code of the plain capsule with
 * the radius of end A.
 */
struct alignas(16) phBoundTaperedCapsule : phBound {
    phBoundTaperedCapsule() = default;
    explicit phBoundTaperedCapsule(const ResourceMap& map) : phBound(map) {}

    // [0] @ 0x820C9168, made by the compiler, deletes arrays too.
    void UpdateWorldSpace(const phMat44* matrix) override;                                          // [3]  @ 0x8233AB98
    void SetCentroidOffset(const phVec4* offset) override;                                          // [6]  @ 0x8233AB08
    void AddCentroidOffset(const phVec4* offset) override;                                          // [7]  @ 0x8233AB50
    float GetVolume() const override;                                                               // [8]  @ 0x8233A898
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x8233AD38
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x8233A8C8
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x8233A8E8
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x8233A8F0
    const phMaterial* GetMaterialFromPartIndex(int partIndex, int component = 0) const override;    // [14] @ 0x8233A8F8
    const phMaterial* GetComponentMaterial(int component) const override;                           // [15] the same
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x8233B020
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x8233B1F8
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x8233ADA8
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x8233B6F8
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x8233BC28
    bool TestWorldSphereVec(const phVec4* center, phVec4* outPosition, phVec4* outNormal, phVec4* outDepth,
                            const phVec4* radius) override;                                         // [23] @ 0x8233BA48
    bool TestWorldSphere(const phVec4* center, float radius, phSegmentHit* hit) override;           // [24] @ 0x8233B8B8
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x8233C760
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x8233CC50
    float GetReach(const phVec4* direction, bool fromCentroid) const override;                      // [33] @ 0x8233AD48
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x8233E688
    void CalculateExtents() override;                                                               // [37] @ 0x8233AA00

    /** Sets the radii and the distance between the ends. The capsule is then centered on the origin. @ 0x8233A910 */
    void SetDimensions(float radiusA, float radiusB, float length);

    // In the frame of the capsule, see phBoundCapsule.
    bool ContainsPointInFrame(const phVec4* point) const;                                           // @ 0x8233C0F8
    int ClipSegment(const phVec4* start, const phVec4* end, float* outNear, float* outFar, float* outAlongNear,
                    float* outAlongFar, int* outPartNear, int* outPartFar) const;                   // @ 0x8233C1C0
    phVec4 GetNormalAt(const phVec4* point, int part) const;                                        // @ 0x8233C690

    float LargerRadius() const { return phSelect(m_radiusA.x - m_radiusB.x, m_radiusA.x, m_radiusB.x); }

    phVec4   m_radiusA;      // +0x70  in each component, as the next four
    phVec4   m_radiusB;      // +0x80
    phVec4   m_length;       // +0x90
    phVec4   m_taperSine;    // +0xA0  (radiusA - radiusB) / length
    phVec4   m_taperCosine;  // +0xB0
    phVec4   m_worldEndA;    // +0xC0
    phVec4   m_worldEndB;    // +0xD0
    phVec4   m_worldAxis;    // +0xE0  unit vector from A to B
    uint32_t m_materialId;   // +0xF0
    uint32_t m_reservedAfterMaterial[3];  // +0xF4  purpose unknown
};
PH_CHECK_OFFSET32(phBoundTaperedCapsule, m_worldEndA, 0xC0);
PH_CHECK_OFFSET32(phBoundTaperedCapsule, m_materialId, 0xF0);
TT_ASSERT_SIZE(phBoundTaperedCapsule, 0x100);

/**
 * rage::phBoundPolyhedron [vtable @ 0x82058DD4]: polygons over an array of vertices. A test looks at all polygons or,
 * if m_isCulled is set, at the listed ones.
 */
struct phBoundPolyhedron : phBound {
    phBoundPolyhedron()
        : m_pVertices(0), m_pWorldVertices(0), m_pPolygons(0), m_pWorldPolygons(0), m_isCulled(false),
          m_listedPolygonCount(kNoList), m_pListedPolygons(0), m_listedVertexCount(kNoList), m_pListedVertices(0),
          m_vertexCount(0), m_NumPolygons(0) {}
    explicit phBoundPolyhedron(const ResourceMap& map);                                             // @ 0x822AFFD8
    /** The copy shares the arrays. @ 0x82294100 */
    phBoundPolyhedron& operator=(const phBoundPolyhedron& source);

    void UpdateWorldSpace(const phMat44* matrix) override;                                          // [3]  @ 0x822B00D0
    float GetVolume() const override;                                                               // [8]  @ 0x822B9468
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x822B9918
    const phMaterial* GetMaterial(int index) const override = 0;                                    // [11]
    uint32_t GetMaterialId(int /*index*/) const override { return 0; }                              // [12] shared
    bool IsPolygonal(int /*component*/) const override { return true; }                             // [17] shared
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x822B9AD8
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x822B9D40
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x822B9DE8
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822BA048
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x822BA0B0
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x822B08A8
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x822B0F10
    bool FindImpactsToBox(phImpactListLayout* impacts) override;                                    // [30] @ 0x822AD8C8
    bool FindImpactsToPoly(phImpactListLayout* impacts) override;                                   // [31] @ 0x822B29B0
    float GetReach(const phVec4* direction, bool fromCentroid) const override;                      // [33] @ 0x822B0818
    /** The arrays of this bound have to be large enough. */
    void Copy(const phBound* source) override;                                                      // [34] @ 0x822B99F0

    uint32_t GetVertexCount() const;                                                                // @ 0x820F95A8

    /** Center of the volume of a closed mesh, or of the surface of an open one. */
    virtual void CalculateCenter(phVec4* outCenter) const;                                          // [38] @ 0x822B94D0
    /**
     * Finds where the edges of this bound go through the polygons of another one, and with `withPaths` also where
     * its vertices came through them during the step. Only what reaches `limit` along `direction` is looked at.
     */
    virtual void FindCuts(phBoundPolyhedron* other, const phMat44* matrix, const phMat44* lastMatrix,
                          const phMat44* otherMatrix, const phMat44* otherLastMatrix, phMeshCut* cuts,
                          int32_t* outCount, float limit, const phVec4* direction, const phVec4* lastDirection,
                          bool withPaths);                                                          // [39] @ 0x822BA530

    /**
     * The smallest sphere and box around all vertices. Either box pointer may be null. Without vertices all results
     * are zero. @ 0x822B7288
     */
    void ComputeSphereAndBox(phVec4* outCenter, float* outRadius, phVec4* outMin, phVec4* outMax) const;

    /** Counts of the lists until the first search. */
    static constexpr uint32_t kNoList = 0xFFFFFFFF;

    uint32_t m_pVertices;           // +0x70  phVec4[]
    uint32_t m_pWorldVertices;      // +0x74  phVec4[], may be null
    uint32_t m_pPolygons;           // +0x78  phPolygon[]
    uint32_t m_pWorldPolygons;      // +0x7C  phPolygon[], may be null
    bool     m_isCulled;            // +0x80  tests use only the listed polygons; true for an octree or quadtree
    uint8_t  m_paddingAfterIsCulled[3];  // +0x81  not written by the constructors
    uint32_t m_listedPolygonCount;  // +0x84
    uint32_t m_pListedPolygons;     // +0x88  uint16_t[]
    uint32_t m_listedVertexCount;   // +0x8C  corners of the listed polygons
    uint32_t m_pListedVertices;     // +0x90  uint16_t[]
    uint32_t m_vertexCount;         // +0x94
    uint32_t m_NumPolygons;         // +0x98
    uint8_t  m_paddingAfterPolygonCount[4];  // +0x9C  not written by the constructors
};
PH_CHECK_OFFSET32(phBoundPolyhedron, m_listedPolygonCount, 0x84);
PH_CHECK_OFFSET32(phBoundPolyhedron, m_vertexCount, 0x94);
TT_ASSERT_SIZE(phBoundPolyhedron, 0xA0);

/** rage::phBoundBox [vtable @ 0x82058B8C]. Its vertices and polygons are inside the object. */
struct phBoundBox : phBoundPolyhedron {
    explicit phBoundBox(const phVec4& size);                                                        // @ 0x822A7450
    explicit phBoundBox(const ResourceMap& map);

    /** Moves the corners too. */
    void SetCentroidOffset(const phVec4* offset) override;                                          // [6]  @ 0x822A77E0
    void AddCentroidOffset(const phVec4* offset) override;                                          // [7]  @ 0x822A7898
    float GetVolume() const override;                                                               // [8]  @ 0x822A6A10
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x822A7AA0
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x822A69E0
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x822A6A00
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x822A6A08
    const phMaterial* GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/ = 0) const override {
        return GetMaterial(0);
    }                                                                                               // [14] shared
    const phMaterial* GetComponentMaterial(int /*component*/) const override { return GetMaterial(0); }  // [15] shared
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x822AACF0
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x822AAEB0
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x822AB018
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822AB2E0
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x822ABA68
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x822A7B10
    bool FindImpactsToBox(phImpactListLayout* impacts) override;                                    // [30] @ 0x822A8000
    float GetReach(const phVec4* direction, bool fromCentroid) const override;                      // [33] @ 0x822A7A00
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822A75D0
    void CalculateExtents() override;                                                               // [37] @ 0x822A78D0

    phVec4   m_size;                // +0xA0  full edge lengths
    phVec4   m_corners[8];          // +0xB0
    phPolygon m_polygons[6];  // +0x130
    uint32_t m_materialId;          // +0x1F0
    uint32_t m_reservedAfterMaterial[3];  // +0x1F4  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundBox, m_size, 0xA0);
PH_CHECK_OFFSET32(phBoundBox, m_materialId, 0x1F0);
TT_ASSERT_SIZE(phBoundBox, 0x200);

/** rage::phBoundGeometry [vtable @ 0x82058494] */
struct phBoundGeometry : phBoundPolyhedron {
    /** m_currentMaterial if there is none. */
    static constexpr uint32_t kNoMaterial = 0xFFFFFFFF;

    phBoundGeometry();                                                                              // @ 0x82290F78
    explicit phBoundGeometry(const ResourceMap& map);                                               // @ 0x82291310
    /** [0] @ 0x82291008; the destructor itself is @ 0x82291058 */
    ~phBoundGeometry() override;
    /** The copy shares the arrays. @ 0x82294070 */
    phBoundGeometry& operator=(const phBoundGeometry& source);

    /** Moves the mesh so that its centroid is at `offset`. */
    void SetCentroidOffset(const phVec4* offset) override;                                          // [6]  @ 0x82293D88
    void AddCentroidOffset(const phVec4* offset) override;                                          // [7]  @ 0x82293E10
    int GetMaterialCount() const override;                                                          // [10] @ 0x82290F60
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x822912A8
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x82290F68
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x82293D50
    const phMaterial* GetMaterialFromPartIndex(int partIndex, int component = 0) const override;    // [14] @ 0x82293BE8
    const phMaterial* GetComponentMaterial(int component) const override;                           // [15] @ 0x82293CF8
    int GetMaterialIndexFromPartIndex(int partIndex, int component = 0) const override;             // [16] @ 0x82293C48
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    /** Allocates arrays for the copy, except those for world space, which are shared. */
    void Copy(const phBound* source) override;                                                      // [34] @ 0x822941D0
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x82291738
    void CalculateExtents() override;                                                               // [37] @ 0x82293E98

    /** Calls CalculateExtents. */
    virtual bool RecalculateExtents();                                                                          // [40] @ 0x82291260
    /** Whether an octree loads its mesh to the base heap. False for all classes in the image. */
    virtual bool LoadsToBaseHeap() const { return false; }                                                   // [41] shared

    /** Makes the arrays, those for world space included. @ 0x822910D0 */
    void Allocate(uint32_t vertexCount, uint8_t materialCount, uint32_t polygonCount);
    /** Reads a mesh file of an older version. @ 0x822920D0 */
    bool LoadFile(const char* name, const float* scale);
    /** Reads NAME.bnd of version 1.01 or 1.10. @ 0x82292110 */
    bool LoadAscii(const char* name, const float* scale);
    /** Reads all of a mesh in one step. Only version 110 is known. @ 0x82292EA8 */
    bool Load(void* tokenizer, int version);
    /** Reads the counts at the start of a version 1.10 mesh. Load_v110 does it if this was not called. @ 0x822914F8 */
    static void LoadHeader(void* tokenizer);
    /** Fills in the polygon across each edge. `fileName` is for the message about edges with too many. @ 0x822B02A0 */
    void FindNeighbors(const char* fileName);

    uint32_t m_pMaterials;       // +0xA0  uint32_t[], ids
    uint32_t m_currentMaterial;  // +0xA4  for a part index that is not a polygon
    uint8_t  m_materialCount;    // +0xA8
    uint8_t  m_reservedAfterMaterialCount[7];  // +0xA9  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundGeometry, m_pMaterials, 0xA0);
PH_CHECK_OFFSET32(phBoundGeometry, m_materialCount, 0xA8);
TT_ASSERT_SIZE(phBoundGeometry, 0xB0);

/**
 * rage::phBoundGeomCullable [vtable @ 0x82058E7C]. The two derived classes have the same fields; that they belong to
 * this class is inferred.
 */
struct phBoundGeomCullable : phBoundGeometry {
    phBoundGeomCullable() = default;
    explicit phBoundGeomCullable(const ResourceMap& map) : phBoundGeometry(map) {}

    ~phBoundGeomCullable() override;                                                               // [0]
    bool CanBecomeActive() const override { return false; }                                         // [26] shared

    uint32_t m_pTree;     // +0xB0  phPolytree
    uint32_t m_reservedAfterTree[3];  // +0xB4  zeroed by the constructor of the octree only, purpose unknown
};
PH_CHECK_OFFSET32(phBoundGeomCullable, m_pTree, 0xB0);
TT_ASSERT_SIZE(phBoundGeomCullable, 0xC0);

/** rage::phBoundOctree [vtable @ 0x8205872C] */
struct alignas(16) phBoundOctree : phBoundGeomCullable {
    typedef phOctree Tree;
    /** Whether the search for cuts stops when a table is full. */
    static const bool kStopsWhenFull = true;

    phBoundOctree();                                                                                // @ 0x822971A8
    explicit phBoundOctree(const ResourceMap& map);                                                 // @ 0x82298F50
    /** [0] @ 0x8229B6F8, which also deletes arrays; the destructor itself is @ 0x82297220 */
    ~phBoundOctree() override;

    bool ContainsPoint(const phVec4* /*point*/, phSegmentHit* /*hit*/) override { return false; }    // [18] shared
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x82298DB8
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x82298DC0
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x82298E10
    bool TestSegments(phBoundSegmentQuery* query) override;                                         // [25] @ 0x82298F18
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x82297660
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x82297790
    bool FindImpactsToPoly(phImpactListLayout* impacts) override;                                   // [31] @ 0x822978C0
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822973D0

    /** Makes the tree and reads its cells. @ 0x82297298 */
    void LoadTree(void* tokenizer, int cellCount, int indexCount, int maxHeight, int maxPerCell, float maxDuplication,
                  const phVec4* boxMin, const phVec4* boxMax);

    // See phBoundTreeCode.
    static void FreeRoot(phPolytreeCell* root);
    void ListNear(const phMat44* otherMatrix, const phMat44* otherLastMatrix, const phBound* other,
                  const phMat44* matrix, const phVec4* center, bool withBox);                       // @ 0x82297C18
    int CutOwnEdges(phBoundPolyhedron* other, const phMat44* otherMatrix, const phVec4* center, const phMat44* matrix,
                    phMeshCut* cuts, int maxCount, int32_t* outCount);                              // @ 0x82297F38
    int CutOtherEdges(phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal, bool withPaths,
                      phMeshCut* cuts, int maxCount, int32_t* outCount);                            // @ 0x82298280
    bool FindTreeCuts(phImpactListLayout* impacts, phMeshCut* ownCuts, int maxOwnCuts, int32_t* outOwnCount,
                      phMeshCut* otherCuts, int maxOtherCuts, int32_t* outOtherCount);              // @ 0x822979B0
};

/** rage::phBoundQuadtree [vtable @ 0x82058C34] */
struct phBoundQuadtree : phBoundGeomCullable {
    typedef phQuadtree Tree;
    static const bool kStopsWhenFull = false;

    phBoundQuadtree();                                                                              // @ 0x822AD088
    explicit phBoundQuadtree(const ResourceMap& map);                                               // @ 0x822AD610
    /** [0] @ 0x822AD0F0; the destructor itself is @ 0x822AD140 */
    ~phBoundQuadtree() override;

    bool ContainsPoint(const phVec4* /*point*/, phSegmentHit* /*hit*/) override { return false; }    // [18] shared
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x822AED40
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822AEDB0
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x822AEE00
    bool TestSegments(phBoundSegmentQuery* query) override;                                         // [25] @ 0x822AED78
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x822AD668
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x822AD798
    bool FindImpactsToPoly(phImpactListLayout* impacts) override;                                   // [31] @ 0x822AD8D8
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822AD358

    /** Makes the tree and reads its cells. @ 0x822AD220 */
    void LoadTree(void* tokenizer, int cellCount, int indexCount, int maxHeight, int maxPerCell, float maxDuplication,
                  const phVec4* boxMin, const phVec4* boxMax);

    // See phBoundTreeCode.
    static void FreeRoot(phPolytreeCell* root);
    void ListNear(const phMat44* otherMatrix, const phMat44* otherLastMatrix, const phBound* other,
                  const phMat44* matrix, const phVec4* center, bool withBox);                       // @ 0x822ADBD8
    int CutOwnEdges(phBoundPolyhedron* other, const phMat44* otherMatrix, const phVec4* center, const phMat44* matrix,
                    phMeshCut* cuts, int32_t* outCount);                                            // @ 0x822ADEF8
    int CutOtherEdges(phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal, phMeshCut* cuts,
                      int32_t* outCount, bool withPaths);                                           // @ 0x822AE238
    // With a limit, as in the octree. The tables have one size only.
    int CutOwnEdges(phBoundPolyhedron* other, const phMat44* otherMatrix, const phVec4* center, const phMat44* matrix,
                    phMeshCut* cuts, int /*maxCount*/, int32_t* outCount) {
        return CutOwnEdges(other, otherMatrix, center, matrix, cuts, outCount);
    }
    int CutOtherEdges(phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal, bool withPaths,
                      phMeshCut* cuts, int /*maxCount*/, int32_t* outCount) {
        return CutOtherEdges(other, toLocal, lastToLocal, cuts, outCount, withPaths);
    }
    bool FindTreeCuts(phImpactListLayout* impacts, phMeshCut* ownCuts, int32_t* outOwnCount, phMeshCut* otherCuts,
                      int32_t* outOtherCount);                                                      // @ 0x822AD980
};

/** rage::phBoundOTGrid [vtable @ 0x82058854]: a grid of octrees in the xz plane, for large static meshes. */
struct phBoundOTGrid : phBound {
    phBoundOTGrid();                                                                                // @ 0x8229B4E0
    explicit phBoundOTGrid(const ResourceMap& map);                                                 // @ 0x8229D5D0
    ~phBoundOTGrid() override;                                                                      // [0]  @ 0x8229B550

    bool IsOTGrid() const override { return true; }                                                  // [5]  shared
    // Without a component these take the first cell.
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x8229D448
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x8229D488
    const phMaterial* GetMaterialFromPartIndex(int partIndex, int component = 0) const override;    // [14] @ 0x8229D4B8
    const phMaterial* GetComponentMaterial(int component) const override;                           // [15] @ 0x8229D548
    int GetMaterialIndexFromPartIndex(int partIndex, int component = 0) const override;             // [16] @ 0x8229D508
    bool IsPolygonal(int component) const override;                                                 // [17] @ 0x8229D598
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x8229C888
    int TestSegmentBothWays(const phSegment* /*segment*/, phSegmentHit* /*first*/, phSegmentHit* /*last*/,
                            float /*maxT*/, float /*minT*/) override { return 0; }                  // [20] shared
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x8229CE38
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x8229D120
    bool TestSegments(phBoundSegmentQuery* query) override;                                         // [25] @ 0x8229CA78
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x8229BCB0
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x8229BF98
    bool FindImpactsToBox(phImpactListLayout* impacts) override { return FindImpactsToPoly(impacts); }  // [30] shared
    bool FindImpactsToPoly(phImpactListLayout* impacts) override;                                   // [31] @ 0x8229C280
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x8229B8D0
    /** Only in y: the cells give the box in x and z. */
    void CalculateExtents() override;                                                               // [37] @ 0x8229B860

    /** Sets the range of cells, whose numbers are their place in the world divided by `cellSize`, and makes them. */
    virtual void AllocateCells(float cellSize, int minCellX, int maxCellX, int minCellZ, int maxCellZ);  // [38] @ 0x8229B5B8
    virtual void FreeCells();                                                                       // [39] @ 0x8229B7A0

    /** Cell number `index`, or null while the grid has no cells. */
    phBoundOctree* GetCell(int index) const {
        return m_pCells != 0 ? phGuestPtr<phBoundOctree>(m_pCells) + index : nullptr;
    }
    /** Index of the cell with a position, or -1 outside the grid. @ 0x8229B418 */
    int GetCellIndexAt(const phVec4* position) const;
    /** The cell where a segment starts or enters the grid, or -1. @ 0x8229C568 */
    int FindFirstCell(const phVec4* start, const phVec4* travel) const;
    /** The cell that a segment enters when it leaves cell `index`, or -1. @ 0x8229C6B8 */
    int FindNextCell(int index, const phVec4* start, const phVec4* travel) const;
    /** Reads the cell size and the range of cells. @ 0x8229BB48 */
    bool LoadHeader(void* tokenizer);

    float    m_cellSize;      // +0x70
    float    m_cellsPerUnit;  // +0x74  1 / m_cellSize
    int32_t  m_minCellX;      // +0x78
    int32_t  m_maxCellX;      // +0x7C
    int32_t  m_cellCountX;    // +0x80
    int32_t  m_minCellZ;      // +0x84
    int32_t  m_maxCellZ;      // +0x88
    int32_t  m_cellCountZ;    // +0x8C
    uint32_t m_pCells;        // +0x90  phBoundOctree[], index = z * m_cellCountX + x
    int32_t  m_reservedIndex;  // +0x94  -1 at first, purpose unknown
    uint32_t m_reservedAtEnd[2];  // +0x98  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundOTGrid, m_pCells, 0x90);
TT_ASSERT_SIZE(phBoundOTGrid, 0xA0);

/**
 * rage::phBoundRibbon [vtable @ 0x820589BC]: a strip between two curves, cut into segments by planes ("sections")
 * across the curves. Everything from +0x80 on is computed from the curves.
 */
struct phBoundRibbon : phBound {
    phBoundRibbon();                                                                                // @ 0x8229D8D0
    explicit phBoundRibbon(const ResourceMap& map);                                                 // @ 0x822A2668
    /** [0] @ 0x8229D970; the destructor itself is @ 0x8229D9C0. Deletes the curves only if no manager owns them. */
    ~phBoundRibbon() override;

    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x8229D6A0
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x8229D6C0
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x8229D6C8
    const phMaterial* GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/ = 0) const override {
        return GetMaterial(0);
    }                                                                                               // [14] shared
    const phMaterial* GetComponentMaterial(int /*component*/) const override { return GetMaterial(0); }  // [15] shared
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x822A2300
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x822A1E48
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822A2420
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x822A25B0
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x822A09E0
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override;                                // [29] @ 0x822A0BF0
    bool FindImpactsToBox(phImpactListLayout* impacts) override { return FindImpactsToPoly(impacts); }  // [30] shared
    bool FindImpactsToPoly(phImpactListLayout* impacts) override;                                   // [31] @ 0x822A1198
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x822A06D0
    void CalculateExtents() override;                                                               // [37] @ 0x8229DDF8

    cvCurve<Vector3>* GetCurve(int index) const {
        return phGuestPtr<cvCurve<Vector3>>(phGuestPtr<const uint32_t>(m_pCurves)[index]);
    }
    void EvaluateCurve(int curve, phVec4* outPoint, int unused, float t, phVec4* outTangent = nullptr) const;
    /** Points of both borders, and the tangent of the first one. */
    void EvaluateCurves(phVec4* outEdges, float t, phVec4* outTangent) const;

    // The functions below are described where they are written.
    void AllocateCurves(int count);
    void CalculateSphere(phVec4* outCenter, float* outRadius, float startT, float endT, phVec4* outMin,
                         phVec4* outMax) const;
    void CalculateSlab(const phVec4* center, phVec4* outNormal, float* outHalfHeight, float* outOffset,
                       float startT, float endT) const;
    void BalanceSections(float* sectionT, int segmentCount, const float* weights) const;
    void MeasureSegments(const float* sectionT, int segmentCount, float* outHalfHeights, float* outOffsets,
                         phVec4* outNormals) const;
    void BuildSegments();
    int FindSegment(const phVec4* point) const;
    float FindCurveT(const phVec4* point, int segment) const;
    float DepthBelow(const phVec4* point, const phVec4* left, const phVec4* right, const phVec4* tangent,
                     phVec4* outNormal) const;
    float DepthAt(float t, const phVec4* point, phVec4* outTangent, phVec4* outNormal, float* outDepth,
                  phVec4* outEdges) const;
    bool FindVertexSegment(int vertex, const phVec4* points, uint32_t* states, int32_t* outSegment) const;
    bool MayTouchSlabs(const phVec4* start, const phVec4* end, int startSegment, int endSegment,
                       bool withInside) const;
    bool FindSphereContact(const phVec4* lastCenter, const phVec4* center, float radius, phVec4* outZero,
                           phVec4* outOnSphere, float* outDepth, phVec4* outNormal, int32_t* outSegment) const;
    bool NodeTouchesSphere(const phVec4* center, float radius, int index, int level,
                           const phVec4* boxCorners) const;
    bool CutBorder(const phVec4* start, const phVec4* end, const phVec4* borderStart,
                   const phVec4* borderEnd, float maxDepth, phMeshCut* cut, float startDepth) const;
    int CutEdge(int startVertex, int endVertex, const phVec4* points, phVec4* normals, float* depths,
                phVec4* tangents, uint32_t* states, phMeshCut* cut, bool withBorders) const;
    int CutInnerEdge(int startVertex, int endVertex, const phVec4* points, phVec4* normals, float* depths,
                     phVec4* tangents, uint32_t* states, phMeshCut* cut) const;
    bool TouchesMesh(const phBound* bound, const phMat44* matrix) const;
    bool FindMeshCuts(phBoundPolyhedron* mesh, const phMat44* matrix, const phMat44* lastMatrix,
                      float unused, phMeshCut* cuts, int32_t* outCount, bool isMoving);
    bool AddImpactsFromCuts(phMeshCut* cuts, phImpactListLayout* impacts, int count);

    uint32_t m_materialId;        // +0x70
    uint32_t m_pCurves;           // +0x74  cvCurve<Vector3>*[]; the surface lies between the first two
    int32_t  m_curveCount;        // +0x78
    int32_t  m_pointsPerCurve;    // +0x7C
    float    m_pointStep;         // +0x80  1 / (m_pointsPerCurve - 1)
    int32_t  m_segmentCount;      // +0x84  not written by the constructor
    int32_t  m_sectionCount;      // +0x88  cross-sections between the segments, m_segmentCount + 1
    int32_t  m_levelCount;        // +0x8C  of the box tree; not written by the constructor
    // Box tree: a node is a sphere with a slab. Level n = 1.. has 2^n nodes, see phRibbonNode_Index.
    uint32_t m_pNodeCenters;      // +0x90  phVec4[]
    uint32_t m_pNodeRadii;        // +0x94  float[]
    uint32_t m_pNodeNormals;      // +0x98  phVec4[]
    uint32_t m_pNodeHalfHeights;  // +0x9C  float[], along the normal
    uint32_t m_pNodeOffsets;      // +0xA0  float[], middle of the slab over the center
    uint32_t m_pSectionT;         // +0xA4  float[], position of a section on the curves, 0..1
    uint32_t m_pSectionNormals;   // +0xA8  phVec4[], along the strip
    uint32_t m_pSectionPoints;    // +0xAC  phVec4[], on the first curve
    uint32_t m_pSegmentNormals;   // +0xB0  phVec4[], up from the surface
    uint32_t m_pSegmentHalfHeights;  // +0xB4  float[], along the segment normal
    uint32_t m_pSegmentOffsets;   // +0xB8  float[]
    uint32_t m_paddingAfterSegmentOffsets;  // +0xBC  not written by the constructor
};
PH_CHECK_OFFSET32(phBoundRibbon, m_levelCount, 0x8C);
PH_CHECK_OFFSET32(phBoundRibbon, m_pSectionT, 0xA4);
TT_ASSERT_SIZE(phBoundRibbon, 0xC0);

/** rage::phBoundSurface [vtable @ 0x82058CE4]: a grid of heights. Only the function that reads them is there. */
struct phBoundSurface : phBound {
    phBoundSurface() = default;

    const phMaterial* GetMaterial(int /*index*/) const override { return nullptr; }                 // [11] shared
    uint32_t GetMaterialId(int /*index*/) const override { return 0; }                              // [12] shared
    bool TestSegment(const phSegment* /*segment*/, phSegmentHit* /*hit*/, float /*maxT*/) override { return false; }  // [19] shared
    int TestSegmentBothWays(const phSegment* /*segment*/, phSegmentHit* /*first*/, phSegmentHit* /*last*/,
                            float /*maxT*/, float /*minT*/) override { return 0; }                  // [20] shared
    /** Height at a place. The grid has 32 x 32 samples, two units apart, about the origin. */
    virtual float SampleHeight(float x, float y) const;                                             // [38] @ 0x822AFE88

    uint32_t m_pSamples;  // +0x70  phSurfaceSamples; the size of the class is not known
};
PH_CHECK_OFFSET32(phBoundSurface, m_pSamples, 0x70);

/**
 * rage::phBoundComposite [vtable @ 0x82057FD4]. A child can be a composite too. A component number counts the
 * children of this bound first, then those of each nested composite.
 */
struct phBoundComposite : phBound {
    phBoundComposite();                                                                             // @ 0x8228DE80
    explicit phBoundComposite(const ResourceMap& map);                                              // @ 0x82290E50
    /** Drops the children. [0] @ 0x8228DF00; the destructor itself is @ 0x8228E0D8 */
    ~phBoundComposite() override;

    void UpdateWorldSpace(const phMat44* matrix) override;                                          // [3]  @ 0x8228E1E0
    float GetVolume() const override;                                                               // [8]  @ 0x8228EE00
    phVec4 GetInertia(float mass) const override;                                                   // [9]  @ 0x8228EE78
    int GetMaterialCount() const override;                                                          // [10] @ 0x82290808
    const phMaterial* GetMaterial(int index) const override;                                        // [11] @ 0x822906F0
    uint32_t GetMaterialId(int index) const override;                                               // [12] @ 0x82290788
    void SetMaterial(uint32_t materialId) override;                                                 // [13] @ 0x82290830
    const phMaterial* GetMaterialFromPartIndex(int partIndex, int component = 0) const override;    // [14] @ 0x82290898
    const phMaterial* GetComponentMaterial(int component) const override;                           // [15] @ 0x82290988
    int GetMaterialIndexFromPartIndex(int partIndex, int component = 0) const override;             // [16] @ 0x82290918
    bool IsPolygonal(int component) const override;                                                 // [17] @ 0x8228F668
    bool ContainsPoint(const phVec4* point, phSegmentHit* hit) override;                            // [18] @ 0x8228F910
    bool TestSegment(const phSegment* segment, phSegmentHit* hit, float maxT) override;             // [19] @ 0x8228FB60
    int TestSegmentBothWays(const phSegment* segment, phSegmentHit* first, phSegmentHit* last, float maxT,
                            float minT) override;                                                   // [20] @ 0x8228FDE0
    bool TestSphere(const phVec4* center, float radius, phSegmentHit* hit) override;                // [21] @ 0x822901C0
    bool TestMovingSphere(const phVec4* start, const phVec4* travel, float radius, float travelLength,
                          phSegmentHit* hit, bool firstContact) override;                           // [22] @ 0x82290428
    bool CanBecomeActive() const override { return true; }                                          // [26] shared
    bool FindImpacts(phImpactListLayout* impacts) override;                                         // [27] @ 0x822909F0
    // The type of the other bound makes no difference here.
    bool FindImpactsToSphere(phImpactListLayout* impacts) override;                                 // [28] @ 0x8228DDA0
    bool FindImpactsToCapsule(phImpactListLayout* impacts) override { return FindImpacts(impacts); }  // [29] shared
    bool FindImpactsToBox(phImpactListLayout* impacts) override { return FindImpacts(impacts); }  // [30] shared
    bool FindImpactsToPoly(phImpactListLayout* impacts) override { return FindImpacts(impacts); }  // [31] shared
    /** Takes the children of `source`. The arrays of this bound have to be large enough. */
    void Copy(const phBound* source) override;                                                      // [34] @ 0x8228F6C0
    /** The copy has matrices of its own. */
    phBound* Clone() const override;                                                                // [35] @ 0x8228F870
    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x8228E2B0
    void CalculateExtents() override;                                                               // [37] @ 0x8228E820

    virtual const phMaterial* GetMaterialOfComponent(int index, int component) const;               // [38] @ 0x82290708
    virtual uint32_t GetMaterialIdOfComponent(int index, int component) const;                      // [39] @ 0x822907A0

    phBound* GetChild(int index) const { return phGuestPtr<phBound>(phGuestPtr<const uint32_t>(m_pChildren)[index]); }

    /** Makes room for `count` children. Without `matrices` the bound gets its own, all identity. @ 0x8228DF50 */
    void Allocate(uint16_t count, phMat44* matrices);
    /** The average of the children, weighted by volume. @ 0x8228F098 */
    void CalculateCenterOfGravity();
    /** The average of the children. @ 0x8228F250 */
    void CalculateCentroid();
    /**
     * Adds up the inertias of the children about the center of gravity. `masses` and `inertias` replace the values
     * of the children; without them the mass of a child is its volume times `density`. @ 0x8228EF10
     */
    phVec4 SumInertia(float density, const float* masses, const phVec4* inertias) const;
    /** Replaces a child and takes a reference to the new one. @ 0x8228E7B8 */
    void SetChild(int index, phBound* child);

    /** Computes the box and both radii. With `centered` the box is symmetric about the origin. @ 0x8228E828 */
    void UpdateExtents(bool centered);
    /** Puts the box around the boxes of the children, and the centroid in its middle. @ 0x8228E888 */
    void FitBox();
    /** Radius of a sphere about `center` that has the spheres of all children inside. @ 0x8228ECB0 */
    float CalculateRadius(const phMat44* matrices, const phVec4* center) const;
    /** Grows the box until it is symmetric about the origin. Both radii become half its diagonal. @ 0x8228F3E0 */
    void MakeSymmetric();

    /** Number of components. @ 0x8228E750 */
    int CountComponents() const;
    /** The child that is a component or contains it; 0 if there is none. @ 0x8228F5C8 */
    int GetChildOfComponent(int component) const;
    /**
     * The bound of a component, or null. `remaining` is what is left of the number in a nested composite, and null
     * at the outside. @ 0x8228F508
     */
    phBound* FindComponent(int component, int* remaining = nullptr) const;

    uint32_t m_pChildren;           // +0x70  phBound*[], counted references
    uint32_t m_pOwnMatrices;        // +0x74  phMat44[], null if somebody else has the matrices
    uint32_t m_pChildMatrices;      // +0x78  phMat44[]
    uint32_t m_pLastChildMatrices;  // +0x7C  phMat44[] at the start of the step; may be the same array
    uint16_t m_maxChildren;         // +0x80
    uint16_t m_childCount;          // +0x82
    uint32_t m_reservedAtEnd[3];            // +0x84  zeroed by the constructor, purpose unknown
};
PH_CHECK_OFFSET32(phBoundComposite, m_childCount, 0x82);
TT_ASSERT_SIZE(phBoundComposite, 0x90);

} // namespace rage

using rage::phBound;
using rage::phBoundBox;
using rage::phBoundCapsule;
using rage::phBoundComposite;
using rage::phBoundGeomCullable;
using rage::phBoundGeometry;
using rage::phBoundOctree;
using rage::phBoundOTGrid;
using rage::phBoundPolyhedron;
using rage::phBoundQuadtree;
using rage::phBoundRibbon;
using rage::phBoundSphere;
using rage::phBoundSurface;
using rage::phBoundTaperedCapsule;

/** Constructs a phBoundRef over a `phBound*`. A pointer of the host is wider than the address in a phBoundRef. */
#if TT_PLATFORM_XBOX360
#define PLACE_BOUND_POINTER(pointer) new (&(pointer)) phBoundRef
#else
#define PLACE_BOUND_POINTER(pointer) phBoundRef::PlaceHostPointer(pointer)
#endif

/** A pointer to a bound in an array or an object that can be part of a resource. */
struct phBoundRef {
    phBoundRef() { Init(); }
    /** The bound of a saved pointer. For the initialiser of that same member. */
    static rage::phBound* Place(rage::phBound*& saved) {
        PLACE_BOUND_POINTER(saved);
        return saved;
    }
#if !TT_PLATFORM_XBOX360
    /** Init for a pointer of the host, which is wider than m_address. */
    static void PlaceHostPointer(rage::phBound*& pointer);
#endif

    /** Null, or, while the resource is loading, relocated, and the bound becomes a live object. */
    void Init();         // @ 0x823D8108

    uint32_t m_address;  // +0x00  phBound
};

/** Inertia of a solid capsule along y. `length` is the distance between the cap centers. @ 0x82411B78 */
void phBound_CapsuleInertia(float mass, float radius, float length, phVec4* outInertia);

/** For a bound without a material. */
inline const rage::phMaterial* phBound_GetDefaultMaterial() {
    return &g_pMaterialMgr->GetDefaultMaterial();
}

inline const rage::phMaterial* phBound_GetMaterial(uint32_t materialId) {
    return &g_pMaterialMgr->GetMaterial(static_cast<int32_t>(materialId));
}

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1  references are only counted when this is set

extern uint32_t g_phCollisionFlags;  // @ 0x825C48E8

/** Bits of g_phCollisionFlags. */
const uint32_t kReportEmptyBounds = 1;
const uint32_t kAlwaysCheckPolygons = 2;
const uint32_t kRemoveBadPolygons = 8;
const uint32_t kTrustPolygons = 0x10;
const uint32_t kReportProblems = 0x200;  // debug texts about bounds and impacts
