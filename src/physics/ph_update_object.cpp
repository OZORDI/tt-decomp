/**
 * ph_update_object.cpp — drawing and level updates of phDemoObject and
 * phUpdateObject.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The matrix an object is drawn with is buffered: StoreFrameMatrix writes the
 * matrix of the frame being updated (index 0x826065DC) and the drawing
 * functions read the one of the frame being drawn (index 0x825C4898).
 */

#include "game/camera/pong_camera.hpp"
#include "game/pong_graphics_manager.hpp"
#include "rage/rmcore/rmc_drawable.hpp"
#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include <string.h>

extern "C" {
extern uint32_t g_phFrameCounter;  // @ 0x825C4898  frame being drawn
extern uint32_t g_phFrameIndex;    // @ 0x826065DC  frame being updated
}
extern void* g_pCameraMgr;     // @ 0x8260641C
extern void* g_pDrawBucketManager;  // @ 0x826064F4
extern void* g_phShadowState;  // @ 0x826063C8
extern void* g_animState;      // @ 0x826063C4  if byte +0x18 is set, the matrix at +0x20 is applied when drawing

extern "C" void rage_free(void* memory);  // operator delete @ 0x820C00C0

extern void Matrix_PostMultiply(void* matrix, void* transform);         // matrix = matrix * transform @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g)

struct pongDrawBucketManager;
void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);  // @ 0x822278D8

namespace {

phMat44* FrameMatrix(const phDemoObject* object, uint32_t frame) {
    return phGuestPtr<phMat44>(object->m_pFrameMatrices) + frame;
}

phMat44* InstanceMatrix(const phDemoObject* object) {
    return &phGuestPtr<rage::phInst>(object->m_pInstance)->m_matrix;
}

} // namespace

/** phDemoObject::Render @ 0x8227DA08 | size: 0x38 — draws with the matrix of the frame being drawn */
void phDemoObject::Render(int bucket) {
    if (m_pInstance == 0) {
        return;
    }
    DrawMatrix(FrameMatrix(this, g_phFrameCounter), bucket);
}

/** phDemoObject::SaveDrawData @ 0x8227D960 | size: 0xA8 — copies the scaled matrix for the frame being updated */
void phDemoObject::SaveDrawData() {
    const phMat44* source = m_pMatrixOverride != 0 ? phGuestPtr<phMat44>(m_pMatrixOverride) : InstanceMatrix(this);
    phMat44* destination = FrameMatrix(this, g_phFrameIndex);
    *destination = *source;
    for (int i = 0; i < 3; i++) {
        phVec4& row = destination->row[i];
        row = {row.x * m_scale[0], row.y * m_scale[1], row.z * m_scale[2], row.w * m_scale[3]};
    }
}

/**
 * phDemoObject::Reset @ 0x8227D5B0 | size: 0x1B4
 *
 * Moves the instance back to m_resetMatrix and updates the level through its
 * slot 11. In mode PH_UPDATE_ADD the instance is first passed to 0x822C4980 if
 * its level state is not clear, and slot 1 of what the simulator's level returns
 * for it is called. In mode PH_UPDATE_REMOVE it is passed to 0x822C4B60 if the
 * state is clear. An instance that is not in the level is left alone.
 */
void phDemoObject::Reset(rage::phLevelNew* level, rage::phSimulator* simulator) {
    const uint16_t levelIndex = phGuestPtr<rage::phInst>(m_pInstance)->m_levelIndex;
    if (levelIndex == rage::kNoLevelIndex) {
        return;
    }

    if (m_updateMode == PH_UPDATE_ADD) {
        if (level->State(levelIndex) != rage::PH_LEVEL_ACTIVE) {
            simulator->Activate(levelIndex, 0, 0, 0, 0);
        }
        *InstanceMatrix(this) = m_resetMatrix;

        // The original also calls slot 1 when the state is not clear, on a null
        // pointer.
        rage::phCollider* const collider = simulator->GetCollider(levelIndex);
        collider->Reset();
        level->UpdateLocation(levelIndex);
    } else if (m_updateMode == PH_UPDATE_REMOVE) {
        if (level->State(levelIndex) == rage::PH_LEVEL_ACTIVE) {
            simulator->Deactivate(levelIndex);
        }
        *InstanceMatrix(this) = m_resetMatrix;
        level->UpdateLocation(levelIndex);
    }
}

/**
 * phDemoObject::AddToDrawBucket @ 0x8227D768 | size: 0x12C
 *
 * Adds the object to the draw buckets chosen by the drawable's slot 10. An
 * object that fails the drawable's visibility test (slot 9) only stores its
 * frame matrix; objects with m_pCloth are not tested.
 */
void phDemoObject::AddToDrawBucket(bool skipVisibilityTest) {
    if (m_pDrawable == 0) {
        return;
    }
    const rmcDrawable* const drawable = phGuestPtr<rmcDrawable>(m_pDrawable);

    const phMat44* matrix;
    if (m_pCloth != 0) {
        const void* state = PointerAt(phGuestPtr<void>(m_pCloth), 0x0C);
        matrix = static_cast<const phMat44*>(PointerAt(PointerAt(state, 0x40), 0x14)) + FieldAt<uint32_t>(state, 0x44);
        skipVisibilityTest = true;
    } else if (m_pMatrixOverride != 0) {
        matrix = phGuestPtr<phMat44>(m_pMatrixOverride);
    } else {
        matrix = InstanceMatrix(this);
    }

    uint8_t lodLevel = 0;
    float sortKey = 0.0f;
    if (!skipVisibilityTest) {
        const cameraViewport* const viewport = static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera->m_pViewport;
        if (drawable->IsVisible(reinterpret_cast<const rage::cmMatrix34&>(*matrix), *viewport, lodLevel, &sortKey) == 0) {
            SaveDrawData();
            return;
        }
    }

    m_sortKey = sortKey;
    m_lod = lodLevel;
    const uint32_t bucketMask = drawable->GetBucketMask(lodLevel);
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), this, bucketMask);
}

/** phDemoObject::DrawShadow @ 0x8227D898 | size: 0xC8 — draws into the shadow map, enlarged by `scale` */
void phDemoObject::DrawShadow(bool useThirdLod, float scale) {
    if (m_pDrawable == 0) {
        return;
    }
    alignas(16) phMat44 matrix = *FrameMatrix(this, g_phFrameCounter);
    for (int i = 0; i < 3; i++) {
        matrix.row[i] = matrix.row[i] * scale;
    }
    pongGetGraphicsManager()->DrawWithOverrideShader(*phGuestPtr<rmcDrawable>(m_pDrawable),
                                                     reinterpret_cast<const rage::cmMatrix34&>(matrix),
                                                     useThirdLod);
}

/**
 * phDemoObject::DrawMatrix @ 0x8227DA40 | size: 0x138
 *
 * Draws through the drawable's slot 5. With m_pCloth a copy of its current
 * matrix array is passed, otherwise a copy of `matrix`.
 */
void phDemoObject::DrawMatrix(const phMat44* matrix, int bucket) {
    if (m_isVisible == 0 || m_pDrawable == 0) {
        return;
    }
    rmcDrawable* const drawable = phGuestPtr<rmcDrawable>(m_pDrawable);

    if (m_pCloth != 0) {
        const void* cloth = phGuestPtr<void>(m_pCloth);
        const uint16_t matrixCount = FieldAt<uint16_t>(PointerAt(cloth, 4), 0x0C);
        const uint32_t size = matrixCount * sizeof(phMat44);
        const void* matrices = PointerAt(PointerAt(cloth, 0x18), FieldAt<uint16_t>(cloth, 0x22) * 8u);
        void* copy = __builtin_alloca_with_align(size, 128);
        memcpy(copy, matrices, size);
        drawable->Draw(*static_cast<const rage::cmMatrix34*>(copy), bucket, m_lod, nullptr);
        return;
    }

    alignas(16) phMat44 drawMatrix = *matrix;
    if (FieldAt<uint8_t>(g_animState, 0x18) != 0) {
        Matrix_PostMultiply(&drawMatrix, SubObject(g_animState, 0x20));
    }
    drawable->Draw(reinterpret_cast<const rage::cmMatrix34&>(drawMatrix), bucket, m_lod, nullptr);
}
