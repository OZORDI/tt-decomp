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

extern void phSimulator_ActivateInst(void* simulator, uint16_t levelIndex, int, int, int, int);  // @ 0x822C4980 (was pongBallInstance_4980_g)
extern void phSimulator_DeactivateInst(void* simulator, uint16_t levelIndex);                   // @ 0x822C4B60 (was game_4B60)
extern void Matrix_PostMultiply(void* matrix, void* transform);         // matrix = matrix * transform @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g)

struct pongDrawBucketManager;
void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);  // @ 0x822278D8

namespace {

const uint16_t kNoLevelIndex = 0xFFFF;

phMat44* FrameMatrix(const phDemoObject* object, uint32_t frame) {
    return phGuestPtr<phMat44>(object->m_pFrameMatrices) + frame;
}

phMat44* InstanceMatrix(const phDemoObject* object) {
    return &FieldAt<phMat44>(phGuestPtr<void>(object->m_pInstance), 0x10);
}

/** Tests the low three bits of the level's state byte for an instance. */
bool IsStateClear(const void* level, uint16_t levelIndex) {
    const uint8_t* states = static_cast<const uint8_t*>(PointerAt(level, 0x1C));
    return (states[levelIndex] & 7) == 0;
}

} // namespace

/** Slot 0 @ 0x8227DA08 | size: 0x38 — draws with the matrix of the frame being drawn */
void phDemoObject::Draw(uint32_t pass) {
    if (m_pInstance == 0) {
        return;
    }
    phGuestVCall<6>(this, FrameMatrix(this, g_phFrameCounter), pass);
}

/** Slot 1 @ 0x8227D960 | size: 0xA8 — copies the scaled matrix for the frame being updated */
void phDemoObject::StoreFrameMatrix() {
    const phMat44* source = m_pMatrixOverride != 0 ? phGuestPtr<phMat44>(m_pMatrixOverride) : InstanceMatrix(this);
    phMat44* destination = FrameMatrix(this, g_phFrameIndex);
    *destination = *source;
    for (int i = 0; i < 3; i++) {
        phVec4& row = destination->row[i];
        row = {row.x * m_scale[0], row.y * m_scale[1], row.z * m_scale[2], row.w * m_scale[3]};
    }
}

/** phUpdateObject slot 2 @ 0x820C41E8 | size: 0x5C */
phUpdateObject* phUpdateObject::DeletingDestructor(uint32_t flags) {
    m_pVtable = 0x82027AC0;
    phDemoObject_Destruct(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/**
 * phUpdateObject_Reset @ 0x8227D5B0 | size: 0x1B4 (slot 3)
 *
 * Moves the instance back to m_resetMatrix and updates the level through its
 * slot 11. In mode PH_UPDATE_ADD the instance is first passed to 0x822C4980 if
 * its level state is not clear, and slot 1 of what the simulator's level returns
 * for it is called. In mode PH_UPDATE_REMOVE it is passed to 0x822C4B60 if the
 * state is clear. An instance that is not in the level is left alone.
 */
extern "C" void phUpdateObject_Reset(void* self, void* level, void* simulator) {
    phDemoObject* object = static_cast<phDemoObject*>(self);
    const uint16_t levelIndex = FieldAt<uint16_t>(phGuestPtr<void>(object->m_pInstance), 8);
    if (levelIndex == kNoLevelIndex) {
        return;
    }

    if (object->m_updateMode == PH_UPDATE_ADD) {
        if (!IsStateClear(level, levelIndex)) {
            phSimulator_ActivateInst(simulator, levelIndex, 0, 0, 0, 0);
        }
        memcpy(InstanceMatrix(object), object->m_resetMatrix, sizeof(phMat44));

        // The original also calls slot 1 when the state is not clear, on a null
        // pointer.
        void* simulatorLevel = PointerAt(simulator, 4);
        void* collider = nullptr;
        if (IsStateClear(simulatorLevel, levelIndex)) {
            collider = phGuestVCall<4, void*>(simulatorLevel, uint32_t(levelIndex));
        }
        phGuestVCall<1>(collider);
        phGuestVCall<11>(level, uint32_t(levelIndex));
    } else if (object->m_updateMode == PH_UPDATE_REMOVE) {
        if (IsStateClear(level, levelIndex)) {
            static_cast<rage::phSimulator*>(simulator)->Deactivate(levelIndex);
        }
        memcpy(InstanceMatrix(object), object->m_resetMatrix, sizeof(phMat44));
        phGuestVCall<11>(level, uint32_t(levelIndex));
    }
}

/**
 * Slot 4 @ 0x8227D768 | size: 0x12C
 *
 * Adds the object to the draw buckets chosen by the drawable's slot 10. An
 * object that fails the drawable's visibility test (slot 9) only stores its
 * frame matrix; objects with m_pCloth are not tested.
 */
void phDemoObject::AddToDrawBucket(bool skipVisibilityTest) {
    if (m_pDrawable == 0) {
        return;
    }
    void* drawable = phGuestPtr<void>(m_pDrawable);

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
    float unk04 = 0.0f;
    if (!skipVisibilityTest) {
        void* viewport = static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera->m_pViewport;
        if (phGuestVCall<9, int>(drawable, matrix, viewport, &lodLevel, &unk04) == 0) {
            phGuestVCall<1>(this);
            return;
        }
    }

    m_unk04 = unk04;
    m_lodLevel = lodLevel;
    const uint32_t bucketMask = phGuestVCall<10, uint32_t>(drawable, uint32_t(lodLevel));
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), this, bucketMask);
}

/** Slot 5 @ 0x8227D898 | size: 0xC8 — draws into the shadow map, enlarged by `scale` */
void phDemoObject::DrawShadow(void* pass, float scale) {
    if (m_pDrawable == 0) {
        return;
    }
    alignas(16) phMat44 matrix = *FrameMatrix(this, g_phFrameCounter);
    for (int i = 0; i < 3; i++) {
        matrix.row[i] = matrix.row[i] * scale;
    }
    pongGetGraphicsManager()->DrawWithOverrideShader(*phGuestPtr<rmcDrawable>(m_pDrawable),
                                                     reinterpret_cast<const rage::cmMatrix34&>(matrix),
                                                     (reinterpret_cast<uintptr_t>(pass) & 0xFF) != 0);
}

/**
 * Slot 6 @ 0x8227DA40 | size: 0x138
 *
 * Draws through the drawable's slot 5. With m_pCloth a copy of its current
 * matrix array is passed, otherwise a copy of `matrix`.
 */
void phDemoObject::DrawMatrix(const phMat44* matrix, uint32_t pass) {
    if (m_isVisible == 0 || m_pDrawable == 0) {
        return;
    }
    void* drawable = phGuestPtr<void>(m_pDrawable);

    if (m_pCloth != 0) {
        const void* cloth = phGuestPtr<void>(m_pCloth);
        const uint16_t matrixCount = FieldAt<uint16_t>(PointerAt(cloth, 4), 0x0C);
        const uint32_t size = matrixCount * sizeof(phMat44);
        const void* matrices = PointerAt(PointerAt(cloth, 0x18), FieldAt<uint16_t>(cloth, 0x22) * 8u);
        void* copy = __builtin_alloca_with_align(size, 128);
        memcpy(copy, matrices, size);
        phGuestVCall<5>(drawable, copy, pass, m_lodLevel, 0);
        return;
    }

    alignas(16) phMat44 drawMatrix = *matrix;
    if (FieldAt<uint8_t>(g_animState, 0x18) != 0) {
        Matrix_PostMultiply(&drawMatrix, SubObject(g_animState, 0x20));
    }
    phGuestVCall<5>(drawable, &drawMatrix, pass, m_lodLevel, 0);
}
