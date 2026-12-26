/**
 * grm_model.hpp — Models: geometry and which shader draws which part
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/rage_allocator.h"

namespace rage {
class grmShader;
class grmShaderGroup;
}
using rage::grmShader;
using rage::grmShaderGroup;
namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;
struct grmMatrixSet;
struct mshBounds;
struct mshMesh;

namespace rage {

/** [vtable @ 0x8202F3B4] */
class grmModel : public rage::datBase {
public:
    grmModel()
        : m_pGeometries(nullptr), m_pSpheres(nullptr), m_pShaderIndices(nullptr), m_boneCount(0), m_flags(0),
          m_reservedAfterFlags(0), m_bone(0), m_reservedAfterBone(0), m_bSkinned(false), m_geometryCount(0) {}
    /** For an object that a resource file already filled in. */
    explicit grmModel(const grcResourceMap& map);
    virtual ~grmModel() { rage_free(m_pShaderIndices); }                                          // [0] @ 0x820F0E78
    virtual void Draw(int geometry) const = 0;                                                    // [1]
    /** Sends the matrices of the bones that a part uses. */
    virtual void SetMatrices(int geometry, const grmMatrixSet* pMatrices, int matrixCount) const = 0;  // [2]
    /** Copies what encloses the mesh to pBounds, unless it is null. The other parameters are those of
     *  grmGeometry::Build. */
    virtual void Build(const mshMesh& mesh, mshBounds* pBounds, bool isMemExport, const grcFvf* pExportFormat) = 0;  // [3]

    // Draw what the current viewport may contain and the shaders of a bucket draw, or let s_pSorter do that later.
    /** With the current world matrix. @ 0x820F19C8 */
    void Draw(const grmShaderGroup& group, uint32_t bucket, int unused) const;
    /** Without a check whether it is visible. @ 0x820F1C00 */
    void DrawSkinned(const grmShaderGroup& group, const grmMatrixSet* pMatrices, int matrixCount, uint32_t bucket,
                     int unused) const;
    /** pass 0 transforms the vertices, pass 1 draws them. @ 0x820F1D80 */
    void DrawMemExport(int pass, const grmShaderGroup& group, const grmMatrixSet* pMatrices, int matrixCount,
                       uint32_t bucket, int unused) const;

    bool IsSkinned() const { return m_bSkinned; }    // @ 0x820C5358

    enum Flags : uint8_t {
        kMeshIsSkinned = 1,
        kIsInResource = 2,
    };

    grmGeometry* m_pGeometries;     // +0x04
    grcVector4*  m_pSpheres;        // +0x08  bounding spheres: of everything, then of each part; null = always visible
    uint16_t*    m_pShaderIndices;  // +0x0C  for each part, index in the shader group
    uint8_t      m_boneCount;       // +0x10
    uint8_t      m_flags;           // +0x11
    uint8_t      m_reservedAfterFlags;  // +0x12  only cleared, purpose unknown
    uint8_t      m_bone;            // +0x13  that moves the model, if it is not skinned
    uint8_t      m_reservedAfterBone;   // +0x14  only cleared, purpose unknown
    bool         m_bSkinned;        // +0x15
    uint16_t     m_geometryCount;   // +0x16
    bool         m_bMemExport;      // +0x18
    uint8_t      m_padding[3];      // +0x19  cleared by Build

    static bool s_createsSpheres;   // @ 0x82606354

private:
    grmShader* GetShader(const grmShaderGroup& group, int geometry) const;
    /** Whether a shader has to restore the states after a part: not if the next one is drawn the same way. */
    bool RestoresStates(const grmShaderGroup& group, const grmShader* pShader, int geometry, bool isNextHidden) const;
};

/** [vtable @ 0x8202F3CC] */
class grmModelGeom : public grmModel {
public:
    grmModelGeom() {}
    explicit grmModelGeom(const grcResourceMap& map);                                              // @ 0x820F1ED8
    ~grmModelGeom() override;                                                                      // [0] @ 0x820F0EE8
    using grmModel::Draw;
    void Draw(int geometry) const override { m_pGeometries[geometry].Draw(); }                     // [1] @ 0x820F19B0
    void SetMatrices(int, const grmMatrixSet*, int) const override {}                              // [2] @ 0x8240E6D0
    void Build(const mshMesh& mesh, mshBounds* pBounds, bool isMemExport, const grcFvf* pExportFormat) override;  // [3] @ 0x820F1348

    /** Loads name.mesh. Returns null if there is no such file. @ 0x820F1028 */
    static grmModel* Load(const char* pName, uint8_t bone, mshBounds* pBounds, bool isMemExport,
                          const grcFvf* pExportFormat);
};

/** Creates models. [vtable @ 0x8202F5A8] */
class grmModelFactory {
public:
    virtual ~grmModelFactory();                                                                    // [0] @ 0x820F3C50
    virtual grmModel* Create(const char* pName, uint8_t bone, mshBounds* pBounds, bool isMemExport,
                             const grcFvf* pExportFormat);                                         // [1] @ 0x820F3D10
    virtual void Place(const grcResourceMap& map, grmModel*& pModel);                              // [2] @ 0x820F4CF0

    static grmModelFactory* s_pInstance;    // @ 0x825EB1D4
};

}  // namespace rage

using rage::grmModel;
using rage::grmModelGeom;
using rage::grmModelFactory;

/** Collects what is to be drawn, so that everything with the same effect is drawn together. */
class grmShaderSorter {
public:
    /** The numbers include the first elements, which are not used. Inlined in the original. */
    grmShaderSorter(uint16_t maxShaders, uint16_t maxParts) {
        m_shaders.Create(maxShaders);
        m_parts.Create(maxParts);
        m_shaders.Resize(1);
        m_parts.Resize(1);
    }
    void Add(grmShader* pShader, const grmModel* pModel, int geometry);    // @ 0x820F0AA0
    /** Draws and forgets everything. @ 0x820F0B50 */
    void Draw();

    static grmShaderSorter* s_pActive;    // @ 0x825EB1D0

private:
    // The first element of each array is not used, so that 0 can mean the end of a list.
    struct Shader {
        grmShader* m_pShader;    // +0x00
        uint16_t   m_first;      // +0x04  in m_parts
        uint16_t   m_last;       // +0x06
    };
    struct Part {
        const grmModel* m_pModel;       // +0x00
        uint16_t        m_geometry;     // +0x04
        uint16_t        m_next;         // +0x06  with the same shader
    };

    atArray<Shader> m_shaders;    // +0x00
    atArray<Part>   m_parts;      // +0x08
};

#if TT_PLATFORM_XBOX360
static_assert(sizeof(grmModelGeom) == 28, "size of grmModelGeom");
#endif
