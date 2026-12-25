/**
 * rmc_drawable.hpp — An object that can be drawn: shaders, skeleton and models in levels of detail
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/camera/camera_viewport.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "graphics/grc_vertex_format.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/resource_pointer.hpp"
#include "rage/rmcore/rmc_type_file_parser.hpp"

struct AnimSkeleton;
struct crSkeletonData;
struct D3DBuffer;
struct grbBlendShape;
namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;
namespace rage {
class grmEdgeModel;
class grmModel;
class grmShaderGroup;
}
using rage::grmEdgeModel;
using rage::grmModel;
using rage::grmShaderGroup;

/** One bit for each bone; a model of a bone without its bit is not drawn. */
struct rmcBoneBits {
    const uint32_t* m_pWords;    // +0x00

    bool Has(int bone) const { return (m_pWords[bone >> 5] & (1u << (bone & 31))) != 0; }
};

/** In a resource file every model is a grmModelGeom. */
namespace rage { void ConstructInResource(grmModel* pModel, const grcResourceMap& map); }
/** For the models of a level that was loaded. */
namespace rage { void PlaceElement(grmModel*& pModel); }

typedef atArray<grmModel*> rmcLod;
void ConstructInResource(rmcLod* pLod, const grcResourceMap& map);

/** The models for each level of detail, and what encloses them. */
class rmcLodGroup {
public:
    static constexpr int kLodCount = 4;    // high, med, low, vlow

    rmcLodGroup();
    /** For an object in a resource file. */
    explicit rmcLodGroup(const grcResourceMap&) {}
    ~rmcLodGroup();    // @ 0x8225D240

    /** @ 0x8225D570 */
    void Load(rage::fiBaseTokenizer& tokenizer, bool isMemExport, const grcFvf* pExportFormat);
    /** Finds out for each level which buckets its shaders are in. @ 0x8225D6C8 */
    void ComputeBucketMasks(const grmShaderGroup& shaders);
    /** pass is for models that are transformed into a buffer first. pVisibleBones may be null. @ 0x8225D8A0 */
    void Draw(const grmShaderGroup& shaders, const rage::cmMatrix34* pMatrices, uint32_t bucket, int lod,
              const rmcBoneBits* pVisibleBones, bool isMemExport, int pass) const;

    /** The level for a distance; kLodCount - 1 if it is beyond all of them. */
    int GetLod(float distance) const {
        int lod = 0;
        while (lod < kLodCount - 1 && distance > m_distances[lod]) {
            ++lod;
        }
        return lod;
    }

    grcVector4                  m_center;                    // +0x00
    grcVector4                  m_boxMin;                    // +0x10
    grcVector4                  m_boxMax;                    // +0x20
    rage::ResourceOwner<rmcLod> m_pLods[kLodCount];          // +0x30
    float                       m_distances[kLodCount];      // +0x40  up to where a level is used
    uint32_t                    m_bucketMasks[kLodCount];    // +0x50  bit n = has a shader in bucket n; all = unknown
    float                       m_radius;                    // +0x60
    float                       m_reserved[3];               // +0x64  0; purpose unknown

private:
    /** @ 0x8225D318 */
    void LoadLod(rage::fiBaseTokenizer& tokenizer, const char* pName, int lod, bool isMemExport,
                 const grcFvf* pExportFormat);
};

namespace rage {

/** [vtable @ 0x8204FF80] */
class rmcDrawableBase : public rage::datBase {
public:
    rmcDrawableBase() : m_pShaders(nullptr) {}
    explicit rmcDrawableBase(grmShaderGroup* pShaders) : m_pShaders(pShaders) {}
    explicit rmcDrawableBase(const grcResourceMap& map);
    ~rmcDrawableBase() override;                                                                // [0]
    virtual void Delete() { delete this; }                                                      // [1] @ 0x8225B880

    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual bool Load(const char* pName, rmcTypeFileParser* pParser, bool registersLoaders) = 0;  // [3]
    /** Loads a *.type file. A given parser is used with the loaders it has, unless registersLoaders. */
    virtual bool Load(rage::fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) = 0;  // [2]
    virtual bool LoadSections(rage::fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser,
                              bool registersLoaders) = 0;                                       // [4]
    virtual void Draw(const rage::cmMatrix34& matrix, uint32_t bucket, int lod,
                      const rmcBoneBits* pVisibleBones) = 0;                                    // [5]
    virtual void DrawSkinned(const AnimSkeleton& skeleton, uint32_t bucket, int lod) = 0;       // [6]
    /** pass 0 transforms the vertices, pass 1 draws them. */
    virtual void DrawMemExport(int pass, const AnimSkeleton& skeleton, uint32_t bucket, int lod) {}  // [7]
    /** Whether the sphere around the object may be visible, see cameraViewport::IsSphereVisible. lod gets the level
     *  for its distance, kLodCount - 1 if it is not visible. pDistance may be null. */
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual int IsVisible(const rage::cmMatrix34& matrix, const cameraViewport& viewport, uint8_t& lod,
                          float* pDistance) const = 0;                                          // [9]
    virtual int IsVisible(const cameraMatrix44& matrix, const cameraViewport& viewport, uint8_t& lod,
                          float* pDistance) const = 0;                                          // [8]
    /** Of a level, or of the next one that has a mask. */
    virtual uint32_t GetBucketMask(int lod) const = 0;                                          // [10]

    rage::ResourceOwner<grmShaderGroup> m_pShaders;    // +0x04
};

/** [vtable @ 0x8204FFB4] */
class rmcDrawable : public rmcDrawableBase {
public:
    rmcDrawable();                                     // @ 0x8225B8A0
    /** For an object in a resource file. @ 0x8225CAC0 */
    explicit rmcDrawable(const grcResourceMap& map);
    /** The same with the shaders of another object. Only in 0x82125490. */
    rmcDrawable(const grcResourceMap& map, grmShaderGroup* pShaders);
    ~rmcDrawable() override;                                                                    // [0] @ 0x8225B9B8

    bool Load(rage::fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) override;  // [2] @ 0x8225BD28
    bool Load(const char* pName, rmcTypeFileParser* pParser, bool registersLoaders) override;   // [3] @ 0x8225BC60
    bool LoadSections(rage::fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser,
                      bool registersLoaders) override;                                          // [4] @ 0x8225BDE8
    void Draw(const rage::cmMatrix34& matrix, uint32_t bucket, int lod,
              const rmcBoneBits* pVisibleBones) override;                                       // [5] @ 0x8225C7E0
    void DrawSkinned(const AnimSkeleton& skeleton, uint32_t bucket, int lod) override;          // [6] @ 0x8225C838
    void DrawMemExport(int pass, const AnimSkeleton& skeleton, uint32_t bucket, int lod) override;  // [7] @ 0x8225C910
    int IsVisible(const cameraMatrix44& matrix, const cameraViewport& viewport, uint8_t& lod,
                  float* pDistance) const override;                                             // [8] @ 0x8225C430
    int IsVisible(const rage::cmMatrix34& matrix, const cameraViewport& viewport, uint8_t& lod,
                  float* pDistance) const override;                                             // [9] @ 0x8225C368
    uint32_t GetBucketMask(int lod) const override;                                             // [10] @ 0x82124168

    // Each reads a section of the *.type file.
    virtual void LoadLodGroup(const rmcTypeFileParser::Arguments& arguments);                   // [11] @ 0x8225C018
    virtual void LoadSkeleton(const rmcTypeFileParser::Arguments& arguments);                   // [12] @ 0x8225C0A0
    virtual void LoadShaders(const rmcTypeFileParser::Arguments& arguments);                    // [13] @ 0x8225BF88
    virtual void LoadEdges(const rmcTypeFileParser::Arguments& arguments);                      // [14] @ 0x8225C158
    virtual void LoadBlendShapes(const rmcTypeFileParser::Arguments& arguments);                // [15] @ 0x8225C238

    /** Creates the buffers with bone matrices, if there is more than one bone. @ 0x8225C9E8 */
    void CreateBoneBuffers();
    /** Selects the buffer with bone matrices and fills it, unless it has these matrices already.
     *  count -1 = that of the skeleton. @ 0x8225C668 */
    void SetBoneMatrices(const rage::cmMatrix34* pMatrices, int count);
    /** The same for the matrices of the previous frame, for motion blur. The count is always that of the skeleton.
     *  @ 0x8225C720 */
    void SetPreviousBoneMatrices(const rage::cmMatrix34* pMatrices, int unused);

    /** A bone matrix for the vertex shaders. 28 bytes. */
    struct BoneTransform {
        float m_rotation[4];       // +0x00  quaternion
        float m_translation[3];    // +0x10
    };
    static constexpr int kMaxFrames = 4;
    /** Vertex stream with the bone matrices. */
    static constexpr int kBoneStream = 3;

    rage::ResourceOwner<crSkeletonData>       m_pSkeleton;      // +0x08
    rage::ResourceOwner<grmEdgeModel>           m_pEdges;         // +0x0C
    rmcLodGroup                                 m_lodGroup;       // +0x10
    atArray<rage::ResourceOwner<grbBlendShape>> m_blendShapes;    // +0x80

    const grcFvf*           m_pExportFormat;                   // +0x88  for the models, see grmModel::Build
    D3DBuffer*              m_pBoneBuffers[kMaxFrames];        // +0x8C  for each frame, first the current matrices
    BoneTransform*          m_pBoneMemory[kMaxFrames];         // +0x9C  their data
    int32_t                 m_boneFrame;                       // +0xAC  frame of m_pBoneMatrices; -1 = none
    const rage::cmMatrix34* m_pBoneMatrices;                   // +0xB0  what the buffer has
    int32_t                 m_previousBoneFrame;               // +0xB4  the same for the previous matrices
    const rage::cmMatrix34* m_pPreviousBoneMatrices;           // +0xB8
    bool                    m_bMemExport;                      // +0xBC
    bool                    m_reservedFlags[3];                // +0xBD  purpose unknown
};

}  // namespace rage

using rage::rmcDrawableBase;
using rage::rmcDrawable;
