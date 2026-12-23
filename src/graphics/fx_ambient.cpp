/**
 * fx_ambient.cpp — the bystanders of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_ambient.hpp"

#include <cstring>

#include "game/camera/camera_viewport.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_level_view.hpp"
#include "graphics/grc_state.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/grmodel/grm_model.hpp"

extern void* g_pHudOverlay;                             // @ 0x825EBAA0  the current cameraViewport
extern void* g_pDrawBucketManager;                      // @ 0x826064F4
extern void* g_pCameraMgr;                              // @ 0x8260641C  pongCameraMgr
extern void* g_pAmbientMgr;                             // @ 0x8260668C  fxAmbientMgr
extern uint32_t g_phFrameIndex;                         // @ 0x826065DC  the frame that is being filled
extern uint32_t g_phFrameCounter;                       // @ 0x825C4898  the frame that is being drawn
extern rage::cmMatrix34 g_identityMatrixRef;            // @ 0x825CB800

namespace {

constexpr int kLighting   = 2;
constexpr int kLightGroup = 2;

/** 0x82387530 (was crAnimDofFloat_7530) */
void RestoreClipName(const rage::ResourceMap& map, const char*& pName) {
    rage::Relocate(pName, map);
}

/** 0x82387570 (was crAnimDofFloat_7570_g) */
void RestoreClip(const rage::ResourceMap& map, AnimClip*& pClip) {
    rage::RelocateObject(pClip, map);
}

/** The fourth components of the axes are not set. */
void SetIdentity(rage::cmMatrix34& matrix) {
    for (int row = 0; row < 3; ++row) {
        rage::cmVec4& axis = matrix.m_aRows[row];
        axis.x = row == 0 ? 1.0f : 0.0f;
        axis.y = row == 1 ? 1.0f : 0.0f;
        axis.z = row == 2 ? 1.0f : 0.0f;
    }
    matrix.m_aRows[3] = {};
}

/** A bit for each piece of the level, from piece 1 on. */
uint32_t GetVisibleLevelPieces() {
    constexpr uint32_t kVisiblePieces = 0x5C;    // of fxAmbientMgr
    return *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(g_pAmbientMgr) + kVisiblePieces);
}

}  // namespace

/** fxAmbient::fxAmbient @ 0x823875C0 | size: 0x1FC (was crAnimDofFloat_75C0_g). The map's constructor is 0x82387F70. */
fxAmbient::fxAmbient(const rage::ResourceMap& map) :
    pongRenderable(map), m_pName(m_pName), m_pDrawable(m_pDrawable), m_pSkeleton(m_pSkeleton), m_matrix(m_matrix),
    m_pFrameMatrices{m_pFrameMatrices[0], m_pFrameMatrices[1]}, m_clips(map, &RestoreClipName, &RestoreClip),
    m_isShown(m_isShown), m_animations(map), m_pNext(m_pNext) {
    rage::Relocate(m_pName, map);
    rage::RelocateObject(m_pDrawable, map);
    m_pDrawable->CreateBoneBuffers();
    rage::RelocateObject(m_pSkeleton, map);
    rage::RelocateObject(m_pNext, map);
    rage::Relocate(m_pFrameMatrices[0], map);
    rage::Relocate(m_pFrameMatrices[1], map);
}

/** fxAmbient::~fxAmbient @ 0x823877C0 | size: 0x1A8 (was rage_77C0) */
fxAmbient::~fxAmbient() {
    rage_free(m_pName);
    delete m_pDrawable;
    m_pDrawable = nullptr;
    if (m_pSkeleton != nullptr) {
        AnimSkeleton_Delete(m_pSkeleton);
    }
    m_pSkeleton = nullptr;
    for (fxAmbAnimSet::ClipMap::Iterator clip(m_clips); !clip.IsAtEnd(); clip.Next()) {
        delete clip->m_value;
    }
    delete[] m_pFrameMatrices[0];
    delete[] m_pFrameMatrices[1];
    delete m_pNext;
    m_pNext = nullptr;
}

/** fxAmbient::Load @ 0x82387968 | size: 0x40 */
void fxAmbient::Load(rage::fiAsciiTokenizer& tokenizer) {
    m_clips.AllocateBuckets();
    m_animations.Load(tokenizer, &m_clips);
}

/** fxAmbient::ConnectToSkeleton @ 0x823879A8 | size: 0x38 */
void fxAmbient::ConnectToSkeleton() {
    if (m_pSkeleton != nullptr) {
        m_pSkeleton->m_rootTransform = &m_matrix.m_aRows[0].x;
    }
    if (m_pNext != nullptr) {
        m_pNext->ConnectToSkeleton();
    }
}

/** fxAmbient::Reset @ 0x823879E0 | size: 0x100 */
void fxAmbient::Reset() {
    if (m_pSkeleton != nullptr) {
        AnimSkeleton_ResetLocalMatrices(m_pSkeleton);
    }
    SetIdentity(m_matrix);
    m_isShown = true;
    m_animations.Reset(m_matrix);
    if (m_pNext != nullptr) {
        m_pNext->Reset();
    }
}

/** fxAmbient::Play @ 0x82387AE0 | size: 0x28 */
bool fxAmbient::Play(const char* pName, bool isImmediate) {
    return m_isShown && m_animations.Play(pName, m_matrix, isImmediate);
}

/** fxAmbient::Update @ 0x82387B08 | size: 0x28 */
void fxAmbient::Update() {
    if (m_isShown) {
        m_animations.Update(m_pSkeleton, m_matrix, false);
    }
}

/** fxAmbient::ShowPose @ 0x82387B30 | size: 0xD8 */
void fxAmbient::ShowPose(const AnimClip* pClip, float time) {
    if (!m_isShown) {
        return;
    }
    AnimSkeleton* const pSkeleton = m_pSkeleton;
    AnimClip_Sample(pClip, time, m_animations.m_pCurrent->m_pFrame, false, true);
    AnimSkeleton_ApplyFrame(pSkeleton, m_animations.m_pCurrent->m_pFrame);
    AnimSkeleton_CalcBoneMatrices(pSkeleton);
}

/** fxAmbient::AddToBuckets @ 0x82387C08 | size: 0x238 */
void fxAmbient::AddToBuckets() {
    if (!m_isShown) {
        return;
    }
    uint8_t lod = 0;
    float distance = 0.0f;
    const fxAmbAnim* const pAnimation = m_animations.m_pCurrent;
    const bool isPieceVisible = pAnimation == nullptr || pAnimation->m_data.m_levelPiece <= 0 ||
                                (1u << (pAnimation->m_data.m_levelPiece - 1) & GetVisibleLevelPieces()) != 0;

    rage::cmMatrix34 matrix;
    if (m_pSkeleton != nullptr) {
        // Of the first bone. People are moved down, so that the sphere of the drawable is around them.
        constexpr uint16_t kMaxBonesOfAnimal = 12;
        constexpr float    kDrop             = 0.89f;
        std::memcpy(&matrix, m_pSkeleton->m_boneMatrices, sizeof(matrix));
        if (m_pSkeleton->m_data->m_boneCount > kMaxBonesOfAnimal) {
            const rage::cmVec4* const pRows = matrix.m_aRows;
            const rage::cmVec4 offset = {(pRows[2].x + pRows[0].x) * 0.0f - pRows[1].x * kDrop,
                                         (pRows[2].y + pRows[0].y) * 0.0f - pRows[1].y * kDrop,
                                         (pRows[2].z + pRows[0].z) * 0.0f - pRows[1].z * kDrop, 0.0f};
            matrix.m_aRows[3] = matrix.m_aRows[3] + offset;
        }
    } else {
        SetIdentity(matrix);
    }

    if (isPieceVisible) {
        const camBaseCS* const camera = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera;
        if (m_pDrawable->IsVisible(matrix, *camera->m_pViewport, lod, &distance) != 0) {
            m_sortKey = distance;
            m_unk08   = lod;
            pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager),
                                    static_cast<pongRenderable*>(this), m_pDrawable->GetBucketMask(lod));
        }
    }
    if (m_pNext != nullptr) {
        m_pNext->AddToBuckets();
    }
}

/** fxAmbient::OnAdded @ 0x82387E40 | size: 0x7C (was fxAmbient_rtti_B0BC_1) */
void fxAmbient::OnAdded() {
    rage::cmMatrix34* const pMatrices = m_pFrameMatrices[g_phFrameIndex];
    if (pMatrices == nullptr) {
        return;
    }
    if ((*m_pDrawable->m_lodGroup.m_pLods[0])[0]->m_flags & grmModel::kMeshIsSkinned) {
        AnimSkeleton_GetSkinMatrices(m_pSkeleton, reinterpret_cast<float (*)[16]>(pMatrices));
    } else {
        std::memcpy(pMatrices, m_pSkeleton->m_boneMatrices, m_pSkeleton->m_data->m_boneCount * sizeof(*pMatrices));
    }
}

/** fxAmbient::Draw @ 0x82387EC0 | size: 0xB0 (was fxAmbient_rtti_B0BC_0) */
void fxAmbient::Draw(int bucket) {
    if (!m_isShown) {
        return;
    }
    grcSetLighting(kLighting);    // a function of its own, 0x82112B00 (was fxAmbient_2B00_h), in the original
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(g_identityMatrixRef, g_identityMatrixRef);
    pongLevel_SetAmbientCube(kLightGroup);
    m_pDrawable->Draw(m_pSkeleton != nullptr ? *m_pFrameMatrices[g_phFrameCounter] : g_identityMatrixRef, bucket,
                      m_unk08, nullptr);
}
