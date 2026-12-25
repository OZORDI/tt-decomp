/**
 * anim_frame.cpp - lookups in and copies out of a sampled animation frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/rage_allocator.h"

#include <cstring>

/**
 * AnimFrame_FindDof @ 0x8224BEF8 | size: 0x9C
 */
crAnimDof* AnimFrame_FindDof(const crAnimFrame* frame, uint8_t type, uint16_t id) {
    const uint32_t key = ((uint32_t)type << 16) | id;
    int low = 0;
    int high = (int)frame->m_dofs.m_count - 1;

    while (low <= high) {
        const int middle = (low + high) / 2;
        crAnimDof* dof = frame->m_dofs[middle];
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
bool AnimFrame_SetPose(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int /*unused*/, const QuatPose* pose) {
    crAnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    crAnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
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
bool AnimFrame_GetPose(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int /*unused*/, QuatPose* pose) {
    crAnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    crAnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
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
bool AnimFrame_GetMatrix(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                         int /*unused*/, float* matrix) {
    crAnimDof* translation = AnimFrame_FindDof(frame, translationType, 0);
    crAnimDof* rotation = AnimFrame_FindDof(frame, rotationType, 0);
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
bool AnimFrame_SetRootRotation(const crAnimFrame* frame, int /*unused*/, const float* quat) {
    crAnimDof* rotation = AnimFrame_FindDof(frame, kAnimDofRotation, 0);
    if (!rotation) {
        return false;
    }
    rotation->SetQuaternion(quat);
    return true;
}

/**
 * AnimFrame_SetRootTranslation @ 0x820D3398 | size: 0x6C
 */
bool AnimFrame_SetRootTranslation(const crAnimFrame* frame, int /*unused*/, const float* translation) {
    crAnimDof* root = AnimFrame_FindDof(frame, kAnimDofTranslation, 0);
    if (!root) {
        return false;
    }
    root->SetVector(translation);
    return true;
}

/**
 * AnimFrame_GetRootTranslation @ 0x820CB800 | size: 0x74
 */
bool AnimFrame_GetRootTranslation(const crAnimFrame* frame, int /*unused*/, float* translation) {
    crAnimDof* dof = AnimFrame_FindDof(frame, kAnimDofTranslation, 0);
    if (!dof) {
        return false;
    }
    memcpy(translation, dof->GetVector(), 4 * sizeof(float));
    return true;
}

/**
 * AnimFrame_HasMoverDofs @ 0x822E09A0 | size: 0x8C
 */
bool AnimFrame_HasMoverDofs(const crAnimFrame* frame) {
    const bool hasTranslation = AnimFrame_FindDof(frame, kAnimDofMoverTranslation, 0) != nullptr;
    const bool hasRotation = AnimFrame_FindDof(frame, kAnimDofMoverRotation, 0) != nullptr;
    return hasTranslation && hasRotation;
}

/**
 * AnimFrame_GetMoverMatrix @ 0x822E0A30 | size: 0xB4
 */
float* AnimFrame_GetMoverMatrix(float* matrix, const crAnimFrame* frame) {
    if (AnimFrame_HasMoverDofs(frame)) {
        AnimFrame_GetMatrix(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, matrix);
    } else {
        AnimFrame_GetMatrix(frame, kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    }
    return matrix;
}

/** AnimFrame_Clear @ 0x8224AC28 | size: 0x78 */
void AnimFrame_Clear(crAnimFrame* frame) {
    const int count = frame->m_dofs.m_count;
    for (int i = 0; i < count; i++) {
        frame->DeleteDof(frame->m_dofs[i]);
        frame->m_dofs[i] = nullptr;
    }
    rage_free(frame->m_dofs.m_elements);
    frame->m_dofs = {};
}

/** Rotation and position of a matrix. */
static void GetMatrixPose(const float* matrix, QuatPose* pose) {
    Quat_FromMatrix(pose->m_rotation, matrix);
    memcpy(pose->m_translation, &matrix[12], sizeof(pose->m_translation));
}

/**
 * AnimFrame_SetMatrix @ 0x822E0AE8 | size: 0xE8
 */
void AnimFrame_SetMatrix(crAnimFrame* frame, const float* matrix) {
    QuatPose pose;
    GetMatrixPose(matrix, &pose);
    if (!AnimFrame_HasMoverDofs(frame)) {
        AnimFrame_SetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose);
        return;
    }
    QuatPose oldPose;
    AnimFrame_GetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &oldPose);
    QuatPose change;
    QuatPose_CombineInverse(&change, &pose, &oldPose);
    AnimFrame_SetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose);

    QuatPose mover;
    AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &mover);
    QuatPose newMover;
    QuatPose_Combine(&newMover, &change, &mover);
    AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &newMover);
}

/**
 * AnimFrame_SetMoverMatrix @ 0x822E0BD0 | size: 0x120
 */
void AnimFrame_SetMoverMatrix(crAnimFrame* frame, const float* matrix, bool moveRoot) {
    QuatPose pose;
    GetMatrixPose(matrix, &pose);
    if (!AnimFrame_HasMoverDofs(frame)) {
        AnimFrame_SetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &pose);
        return;
    }
    if (!moveRoot) {
        AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);
        return;
    }
    QuatPose oldPose;
    AnimFrame_GetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &oldPose);
    QuatPose change;
    QuatPose_CombineInverse(&change, &pose, &oldPose);
    AnimFrame_SetPose(frame, kAnimDofMoverTranslation, kAnimDofMoverRotation, 0, &pose);

    QuatPose root;
    AnimFrame_GetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &root);
    QuatPose newRoot;
    QuatPose_Combine(&newRoot, &change, &root);
    AnimFrame_SetPose(frame, kAnimDofTranslation, kAnimDofRotation, 0, &newRoot);
}
