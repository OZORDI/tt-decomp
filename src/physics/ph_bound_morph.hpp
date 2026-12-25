/**
 * ph_bound_morph.hpp — a collision mesh whose vertices are a mix of the vertices of other meshes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "ph_bound.hpp"

namespace rage {

/** rage::phMorphGeometry [vtable @ 0x820650F4] */
struct phMorphGeometry : phBoundGeometry {
    /** Leaves the other fields of this class as they are. */
    phMorphGeometry();
    explicit phMorphGeometry(const ResourceMap& map);                                               // @ 0x823462F8
    /** Drops the targets. The weights and the differences are not freed. [0] @ 0x82345A48; the destructor @ 0x82345B80 */
    ~phMorphGeometry() override;

    bool Load_v110(void* tokenizer) override;                                                       // [36] @ 0x82345D90

    phBoundGeometry* GetTarget(int index) const {
        return phGuestPtr<phBoundGeometry>(phGuestPtr<const uint32_t>(m_pTargets)[index]);
    }

    /** Makes the arrays with one element for each target. @ 0x82345A98 */
    void AllocateTargets(int count);
    /** Lists the vertices that move and copies the mesh `shape`. @ 0x82345FD8 */
    void SetShape(const phBoundGeometry* shape);
    /** Mixes the targets by their weights and updates the polygons. @ 0x823461F0 */
    void Update();

    uint32_t m_pTargets;           // +0xB0  phBoundGeometry*[], all with the same vertices
    uint32_t m_pWeights;           // +0xB4  float[], one for each target
    uint32_t m_pDifferences;       // +0xB8  phVec4[], one for each target; only used when loading
    uint16_t m_targetCount;        // +0xBC
    uint8_t  m_paddingAfterTargetCount[2];  // +0xBE
    uint32_t m_pMovingVertices;    // +0xC0  int32_t[], those that differ between the targets
    int32_t  m_movingVertexCount;  // +0xC4
    uint8_t  m_paddingAfterMovingVertexCount[8];  // +0xC8
};
PH_CHECK_OFFSET32(phMorphGeometry, m_pTargets, 0xB0);
PH_CHECK_OFFSET32(phMorphGeometry, m_pMovingVertices, 0xC0);
static_assert(sizeof(void*) != 4 || sizeof(phMorphGeometry) == 0xD0, "phMorphGeometry");

} // namespace rage

using rage::phMorphGeometry;
