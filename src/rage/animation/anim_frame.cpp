/**
 * anim_frame.cpp - lookups in and copies out of a sampled animation frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"

#include <cstring>

extern "C" void rage_free(void* ptr);  // @ 0x820C00C0

// Dof types used as an alternative root transform (see AnimFrame_GetMoverMatrix).
static const uint8_t kMoverTranslationType = 5;
static const uint8_t kMoverRotationType    = 6;

/**
 * AnimFrame_FindDof @ 0x8224BEF8 | size: 0x9C
 */
AnimDof* AnimFrame_FindDof(const AnimFrame* frame, uint8_t type, uint16_t id) {
    const uint32_t key = ((uint32_t)type << 16) | id;
    int low = 0;
    int high = (int)frame->m_dofCount - 1;

    while (low <= high) {
        const int middle = (low + high) / 2;
        AnimDof* dof = frame->m_dofs[middle];
        const uint32_t dofKey = ((uint32_t)dof->m_type << 16) | dof->m_id;

        if (dofKey == key) {
            return dof;
        }
        if (dofKey > key) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return nullptr;
}

/**
 * AnimFrame_SetPose @ 0x8224C418 | size: 0x90
 */
bool AnimFrame_SetPose(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int /*unused*/, const QuatPose* pose) {
    AnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    AnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
    if (!translation || !rotation) {
        return false;
    }
    translation->SetVector(pose->m_translation);
    rotation->SetQuaternion(pose->m_rotation);
    return true;
}

/**
 * AnimFrame_GetPose @ 0x8224C358 | size: 0xBC
 */
bool AnimFrame_GetPose(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int /*unused*/, QuatPose* pose) {
    AnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    AnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
    if (!translation || !rotation) {
        return false;
    }
    memcpy(pose->m_translation, translation->GetVector(), sizeof(pose->m_translation));
    memcpy(pose->m_rotation, rotation->GetQuaternion(), sizeof(pose->m_rotation));
    return true;
}

/**
 * AnimFrame_GetMatrix @ 0x8224C4A8 | size: 0xA4
 */
bool AnimFrame_GetMatrix(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                         int /*unused*/, float* matrix) {
    AnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    AnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
    if (!translation || !rotation) {
        return false;
    }
    memcpy(&matrix[12], translation->GetVector(), 4 * sizeof(float));
    Quat_ToMatrix(matrix, rotation->GetQuaternion());
    return true;
}

/**
 * AnimFrame_SetRootRotation @ 0x820DEEC8 | size: 0x6C
 */
bool AnimFrame_SetRootRotation(const AnimFrame* frame, int /*unused*/, const float* quat) {
    AnimDof* rotation = AnimFrame_FindDof(frame, kAnimDofRotation, 0);
    if (!rotation) {
        return false;
    }
    rotation->SetQuaternion(quat);
    return true;
}

/**
 * AnimFrame_SetRootTranslation @ 0x820D3398 | size: 0x6C
 */
bool AnimFrame_SetRootTranslation(const AnimFrame* frame, int /*unused*/, const float* translation) {
    AnimDof* root = AnimFrame_FindDof(frame, kAnimDofTranslation, 0);
    if (!root) {
        return false;
    }
    root->SetVector(translation);
    return true;
}

/**
 * AnimFrame_GetRootTranslation @ 0x820CB800 | size: 0x74
 */
bool AnimFrame_GetRootTranslation(const AnimFrame* frame, int /*unused*/, float* translation) {
    AnimDof* dof = AnimFrame_FindDof(frame, kAnimDofTranslation, 0);
    if (!dof) {
        return false;
    }
    memcpy(translation, dof->GetVector(), 4 * sizeof(float));
    return true;
}

/**
 * AnimFrame_HasMoverDofs @ 0x822E09A0 | size: 0x8C
 */
bool AnimFrame_HasMoverDofs(const AnimFrame* frame) {
    const bool hasTranslation = AnimFrame_FindDof(frame, kMoverTranslationType, 0) != nullptr;
    const bool hasRotation = AnimFrame_FindDof(frame, kMoverRotationType, 0) != nullptr;
    return hasTranslation && hasRotation;
}

/**
 * AnimFrame_GetMoverMatrix @ 0x822E0A30 | size: 0xB4
 */
float* AnimFrame_GetMoverMatrix(float* matrix, const AnimFrame* frame) {
    if (AnimFrame_HasMoverDofs(frame)) {
        AnimFrame_GetMatrix(frame, kMoverTranslationType, kMoverRotationType, 0, matrix);
    } else {
        AnimFrame_GetMatrix(frame, kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    }
    return matrix;
}

/** AnimFrame_Clear @ 0x8224AC28 | size: 0x78. Slot 2 of the frame deletes a dof. */
void AnimFrame_Clear(AnimFrame* frame) {
    const int count = frame->m_dofCount;
    for (int i = 0; i < count; i++) {
        ((void (*)(AnimFrame*, AnimDof*))frame->m_vtable[2])(frame, frame->m_dofs[i]);
        frame->m_dofs[i] = nullptr;
    }
    rage_free(frame->m_dofs);
    frame->m_dofs = nullptr;
    frame->m_dofCount = 0;
    frame->m_dofCapacity = 0;
}

/** The "if (frame) delete frame" sequence of the original. */
void AnimFrame_Delete(AnimFrame* frame) {
    if (frame) {
        ((void (*)(AnimFrame*, int))frame->m_vtable[0])(frame, 1);
    }
}
