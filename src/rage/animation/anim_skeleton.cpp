/**
 * anim_skeleton.cpp - turning sampled dofs into bone matrices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "globals.h"

#include <cstring>

struct phMat44;
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);           // 3x3 only @ 0x820C3BC8
void phMatrix34TransposeMultiply(float* matrix, const float* parent);  // @ 0x821181C8
extern "C" void rage_free(void* memory);                  // @ 0x820C00C0
extern void mfResource_Release(void* object);         // @ 0x8214C788  frees what a skeleton owns
extern void mfResource_Free(void* object, int mode);  // @ 0x82115B40

/**
 * AnimSkeletonData_FindBoneIndex @ 0x821D04F0 | size: 0xE4
 *
 * Without an id table the id already is the bone index.
 */
bool AnimSkeletonData_FindBoneIndex(const AnimSkeletonData* data, uint16_t id, uint16_t* outIndex) {
    if (!(data->m_flags & AnimSkeletonData::kHasBoneIds)) {
        *outIndex = id;
        return true;
    }

    int low = 0;
    int high = (int)data->m_boneIdCount - 1;
    while (low <= high) {
        const int middle = (low + high) / 2;
        const AnimBoneId& entry = data->m_boneIds[middle];
        if (entry.m_id == id) {
            *outIndex = entry.m_index;
            return true;
        }
        if (id < entry.m_id) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return false;
}

/**
 * AnimBone_Next @ 0x820DEF38 | size: 0x68
 *
 * Child first, then sibling, then the nearest ancestor's sibling. The walk
 * never leaves the subtree below root.
 */
AnimBone* AnimBone_Next(AnimBone* bone, const AnimBone* root) {
    if (bone->m_firstChild) {
        return bone->m_firstChild;
    }
    if (bone == root) {
        return nullptr;
    }
    if (bone->m_nextSibling) {
        return bone->m_nextSibling;
    }
    for (AnimBone* parent = bone->m_parent; parent; parent = parent->m_parent) {
        if (parent == root) {
            return nullptr;
        }
        if (parent->m_nextSibling) {
            return parent->m_nextSibling;
        }
    }
    return nullptr;
}

/** AnimBoneIterator::Advance @ 0x820DEFA0 | size: 0x54 */
AnimBone* AnimBoneIterator::Advance() {
    if (m_current) {
        m_current = AnimBone_Next(m_current, m_root);
    }
    return m_current;
}

/** Writes a rotation dof into the local matrix of the bone it names. */
static void ApplyRotation(AnimDof* dof, AnimSkeleton* skeleton) {
    uint16_t boneIndex;
    if (AnimSkeletonData_FindBoneIndex(skeleton->m_data, dof->m_id, &boneIndex)) {
        Quat_ToMatrix(skeleton->m_localBones[boneIndex].m_matrix, dof->GetQuaternion());
    }
}

/**
 * LocomotionStateAnim_C128_g @ 0x8224C128 | size: 0x160
 *
 * The original also tests per-bone flag words, but forces bits on in them
 * just before the test, so those tests never reject a bone.
 * The weight argument is not read.
 */
void LocomotionStateAnim_C128_g(void* dofPtr, void* skeletonPtr, float /*weight*/) {
    AnimDof* dof = (AnimDof*)dofPtr;
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;

    if (dof->m_type == kAnimDofRotation) {
        ApplyRotation(dof, skeleton);
    } else if (dof->m_type == kAnimDofTranslation) {
        uint16_t boneIndex;
        if (AnimSkeletonData_FindBoneIndex(skeleton->m_data, dof->m_id, &boneIndex)) {
            memcpy(&skeleton->m_localBones[boneIndex].m_matrix[12], dof->GetVector(), 4 * sizeof(float));
        }
    }
}

/**
 * LocomotionStateAnim_C288_g @ 0x8224C288 | size: 0xCC
 *
 * The weight argument is not read.
 */
void LocomotionStateAnim_C288_g(void* dofPtr, void* skeletonPtr, float /*weight*/) {
    AnimDof* dof = (AnimDof*)dofPtr;
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;

    if (dof->m_type == kAnimDofRotation) {
        ApplyRotation(dof, skeleton);
    } else if (dof->m_type == kAnimDofTranslation && dof->m_id == 0) {
        memcpy(&skeleton->m_localBones[0].m_matrix[12], dof->GetVector(), 4 * sizeof(float));
    }
}

/**
 * AnimSkeleton_ApplyFrame
 *
 * Not a function of its own in the original: this loop is written out inline
 * in 0x82380540, 0x82386380 and 0x820CBBC8.
 */
void AnimSkeleton_ApplyFrame(AnimSkeleton* skeleton, const AnimFrame* frame) {
    const bool rootOnly = (skeleton->m_data->m_flags & AnimSkeletonData::kRootTranslationOnly) != 0;
    for (int i = 0; i < frame->m_dofCount; i++) {
        if (rootOnly) {
            LocomotionStateAnim_C288_g(frame->m_dofs[i], skeleton, 0.0f);
        } else {
            LocomotionStateAnim_C128_g(frame->m_dofs[i], skeleton, 0.0f);
        }
    }
}

/**
 * AnimSkeleton_CalcBoneMatrices @ 0x8214C8F8 (was LocomotionStateAnim_C8F8_g) | size: 0xD0
 *
 * Bones are stored parents first, so one pass from the root is enough.
 */
void AnimSkeleton_CalcBoneMatrices(void* skeletonPtr) {
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;
    const AnimSkeletonData* data = skeleton->m_data;
    float (*bones)[16] = skeleton->m_boneMatrices;
    AnimLocalBone* locals = skeleton->m_localBones;

    if (skeleton->m_rootTransform) {
        Matrix_Multiply(bones[0], locals[0].m_matrix, (void*)skeleton->m_rootTransform);
    } else {
        memcpy(bones[0], locals[0].m_matrix, sizeof(bones[0]));
    }
    for (int i = 1; i < data->m_boneCount; i++) {
        Matrix_Multiply(bones[i], locals[i].m_matrix, bones[data->m_parentIndices[i]]);
    }
}

/**
 * AnimSkeleton_CalcLocalMatrices @ 0x8214CAA0 (was LocomotionStateAnim_CAA0_g) | size: 0x188
 */
void AnimSkeleton_CalcLocalMatrices(void* skeletonPtr) {
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;
    const AnimSkeletonData* data = skeleton->m_data;
    float (*bones)[16] = skeleton->m_boneMatrices;
    AnimLocalBone* locals = skeleton->m_localBones;

    alignas(16) float inverse[16];
    if (skeleton->m_rootTransform) {
        memcpy(inverse, skeleton->m_rootTransform, sizeof(inverse));
        Matrix_InvertInPlace(inverse);
        Matrix_Multiply(locals[0].m_matrix, bones[0], inverse);
    } else {
        memcpy(locals[0].m_matrix, bones[0], sizeof(bones[0]));
    }
    for (int i = 1; i < data->m_boneCount; i++) {
        memcpy(inverse, bones[data->m_parentIndices[i]], sizeof(inverse));
        Matrix_InvertInPlace(inverse);
        Matrix_Multiply(locals[i].m_matrix, bones[i], inverse);
    }
}

/**
 * AnimSkeleton_ResetLocalMatrices @ 0x8214C880 (was util_C880) | size: 0x74
 */
void AnimSkeleton_ResetLocalMatrices(void* skeletonPtr) {
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;
    AnimBone* bones = skeleton->m_data->m_bones;

    for (int i = 0; i < skeleton->m_data->m_boneCount; i++) {
        float* local = skeleton->m_localBones[i].m_matrix;
        Matrix_FromEulersXYZ(local, bones[i].m_restEulers);
        memcpy(&local[12], bones[i].m_restTranslation, sizeof(bones[i].m_restTranslation));
    }
}

/**
 * CalcJointMatrix @ 0x8214CE88 | size: 0x2E8
 *
 * Local matrix for skeletons whose joints carry extra rotations around the
 * animated one. J is the parent's joint frame (identity at the root), "pre"
 * and "post" are the bone's two extra rotations and L its animated matrix.
 *
 *     rotation    = post * pre * J * L * transpose(J) * inverse(pre) * pre
 *     translation = L.translation * transpose(J) + J.translation
 */
static void CalcJointMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix) {
    const float* jointFrame = g_identityMatrixRef;
    if (bone->m_parent && skeleton->m_data->m_jointFrames) {
        jointFrame = skeleton->m_data->m_jointFrames[bone->m_parent->m_index];
    }
    float* local = skeleton->m_localBones[bone->m_index].m_matrix;

    float pre[16] = {};
    Matrix_FromEulersXYZ(pre, (void*)bone->m_preEulers);
    float post[16] = {};
    Matrix_FromEulersXYZ(post, (void*)bone->m_postEulers);

    // transpose(J) * inverse(pre); both are pure rotations.
    float unjoint[16] = {};
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            unjoint[row * 4 + col] = jointFrame[row] * pre[col * 4] +
                                     jointFrame[row + 4] * pre[col * 4 + 1] +
                                     jointFrame[row + 8] * pre[col * 4 + 2];
        }
    }

    Matrix_Multiply(matrix, pre, (void*)jointFrame);
    Matrix_PostMultiply(matrix, local);
    Matrix_PostMultiply(matrix, unjoint);
    Matrix_PostMultiply(matrix, pre);
    Matrix_PreMultiply(matrix, post);

    for (int col = 0; col < 3; col++) {
        const float* axis = &jointFrame[col * 4];
        matrix[col + 12] = local[12] * axis[0] + local[13] * axis[1] + local[14] * axis[2] +
                           jointFrame[col + 12];
    }
}

/**
 * SetJointMatrix @ 0x8214D170 (was pongCreatureInst_D170_g) | size: 0x310
 *
 * Finds the animated matrix L for a given local matrix M. J, pre and post are as
 * in CalcJointMatrix.
 *
 *     rotation    = inverse(post) * transpose(J) * inverse(pre) * M * inverse(pre) * pre * J
 *     translation = M.translation * J + J.translation
 *
 * This is not the exact inverse of CalcJointMatrix: post comes off last, and
 * J's translation is added a second time. Both agree if J and post are identity.
 */
static void SetJointMatrix(AnimSkeleton* skeleton, const AnimBone* bone, const float* matrix) {
    const float* jointFrame = g_identityMatrixRef;
    if (bone->m_parent && skeleton->m_data->m_jointFrames) {
        jointFrame = skeleton->m_data->m_jointFrames[bone->m_parent->m_index];
    }

    alignas(16) float pre[16] = {};
    Matrix_FromEulersXYZ(pre, (void*)bone->m_preEulers);
    alignas(16) float preJoint[16];
    Matrix_Multiply(preJoint, pre, (void*)jointFrame);

    alignas(16) float post[16];
    Matrix_FromEulersXYZ(post, (void*)bone->m_postEulers);
    alignas(16) float unpost[16] = {};
    float* local = skeleton->m_localBones[bone->m_index].m_matrix;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            unpost[row * 4 + col] = post[col * 4 + row];
            local[row * 4 + col] = jointFrame[col * 4 + row];
        }
    }
    local[12] = local[13] = local[14] = 0.0f;

    phMatrix34TransposeMultiply(local, pre);
    Matrix_PostMultiply(local, (void*)matrix);
    phMatrix34TransposeMultiply(local, pre);
    Matrix_PreMultiply(local, unpost);
    Matrix_PostMultiply(local, preJoint);

    for (int col = 0; col < 3; col++) {
        local[col + 12] = matrix[12] * jointFrame[col] + matrix[13] * jointFrame[col + 4] +
                          matrix[14] * jointFrame[col + 8] + jointFrame[col + 12];
    }
}

/**
 * AnimSkeleton_SetLocalMatrix @ 0x82137D70 | size: 0x80
 */
void AnimSkeleton_SetLocalMatrix(AnimSkeleton* skeleton, const AnimBone* bone, const float* matrix) {
    if (skeleton->m_data->m_flags & AnimSkeletonData::kPlainLocalMatrices) {
        memcpy(skeleton->m_localBones[bone->m_index].m_matrix, matrix, 16 * sizeof(float));
    } else {
        SetJointMatrix(skeleton, bone, matrix);
    }
}

/**
 * AnimSkeleton_GetBoneMatrix @ 0x82137DF0 | size: 0x78
 */
void AnimSkeleton_GetBoneMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix) {
    if (skeleton->m_data->m_flags & AnimSkeletonData::kPlainLocalMatrices) {
        memcpy(matrix, skeleton->m_boneMatrices[bone->m_index], 16 * sizeof(float));
    } else {
        AnimSkeleton_CalcBoneMatrix(skeleton, bone, matrix);
    }
}

/**
 * AnimSkeleton_CalcMatricesBelow @ 0x8214E618 (was pongCreatureInst_E618_w) | size: 0xFC
 */
void AnimSkeleton_CalcMatricesBelow(const AnimBone* bone, const float* parentMatrix, AnimLocalBone* localBones) {
    for (; bone; bone = bone->m_nextSibling) {
        AnimLocalBone& local = localBones[bone->m_index];
        float* matrix = local.m_skeleton->m_boneMatrices[local.m_boneIndex];
        if (parentMatrix) {
            Matrix_Multiply(matrix, local.m_matrix, (void*)parentMatrix);
        } else {
            memcpy(matrix, local.m_matrix, 16 * sizeof(float));
        }
        if (bone->m_firstChild) {
            AnimSkeleton_CalcMatricesBelow(bone->m_firstChild, matrix, localBones);
        }
    }
}

/**
 * AnimBone_GetJointRotation @ 0x8214E718 (was LocomotionStateAnim_E718_fw) | size: 0x1D0
 */
void AnimBone_GetJointRotation(const AnimBone* bone, float* matrix) {
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            matrix[row * 4 + col] = row == col ? 1.0f : 0.0f;
        }
    }
    for (; bone; bone = bone->m_parent) {
        alignas(16) float turn[16];
        Matrix_FromEulersXYZ(turn, (void*)bone->m_postEulers);
        Matrix_MultiplyColumns((phMat44*)matrix, (const phMat44*)turn);
        Matrix_FromEulersXYZ(turn, (void*)bone->m_preEulers);
        Matrix_MultiplyColumns((phMat44*)matrix, (const phMat44*)turn);
    }
    matrix[12] = matrix[13] = matrix[14] = matrix[15] = 0.0f;
}

/**
 * AnimBone_GetRestOffset @ 0x8214E8E8 (was LocomotionStateAnim_E8E8_fw) | size: 0x124
 */
void AnimBone_GetRestOffset(const AnimBone* bone, float* offset) {
    memcpy(offset, bone->m_restTranslation, sizeof(bone->m_restTranslation));

    alignas(16) float joint[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0};
    if (bone->m_parent) {
        AnimBone_GetJointRotation(bone->m_parent, joint);
    }
    const float x = offset[0];
    const float y = offset[1];
    const float z = offset[2];
    for (int axis = 0; axis < 3; axis++) {
        const float* row = &joint[axis * 4];
        offset[axis] = x * row[0] + y * row[1] + z * row[2] + joint[axis + 12];
    }
}

/**
 * AnimSkeleton_GetLocalMatrix @ 0x82137E68 | size: 0x80
 */
void AnimSkeleton_GetLocalMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix) {
    if (skeleton->m_data->m_flags & AnimSkeletonData::kPlainLocalMatrices) {
        memcpy(matrix, skeleton->m_localBones[bone->m_index].m_matrix, 16 * sizeof(float));
    } else {
        CalcJointMatrix(skeleton, bone, matrix);
    }
}

/**
 * AnimSkeleton_CalcBoneMatrix @ 0x8214D480 | size: 0x6C
 */
void AnimSkeleton_CalcBoneMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix) {
    AnimSkeleton_GetLocalMatrix(skeleton, bone, matrix);
    for (const AnimBone* parent = bone->m_parent; parent; parent = parent->m_parent) {
        float parentMatrix[16];
        AnimSkeleton_GetLocalMatrix(skeleton, parent, parentMatrix);
        Matrix_PostMultiply(matrix, parentMatrix);
    }
    if (skeleton->m_rootTransform) {
        Matrix_PostMultiply(matrix, (void*)skeleton->m_rootTransform);
    }
}

/**
 * AnimSkeleton_GetSkinMatrices @ 0x8214CD70 | size: 0x118
 *
 * Copies the current pose slot and moves each translation back by the bone's
 * rest position, so that rest-pose vertices can be multiplied directly.
 */
void AnimSkeleton_GetSkinMatrices(const AnimSkeleton* skeleton, float (*matrices)[16]) {
    const float (*pose)[16] = skeleton->m_poseSlots[skeleton->m_currentPose].m_matrices;

    for (int i = (int)skeleton->m_data->m_boneCount - 1; i >= 0; i--) {
        const float* origin = skeleton->m_skinOrigins ? skeleton->m_skinOrigins->m_origins[i]
                                                      : skeleton->m_data->m_bones[i].m_restPosition;
        const float* source = pose[i];
        float* target = matrices[i];

        memcpy(target, source, 12 * sizeof(float));
        for (int col = 0; col < 3; col++) {
            target[col + 12] = source[col + 12] - (origin[0] * source[col] + origin[1] * source[col + 4] +
                                                   origin[2] * source[col + 8]);
        }
    }
}

/** AnimSkeleton_Delete @ 0x820C5658 | size: 0x58 */
void AnimSkeleton_Delete(AnimSkeleton* skeleton) {
    mfResource_Release(skeleton);
    if (skeleton->m_poseCapacity && skeleton->m_poseSlots) {
        mfResource_Free(skeleton->m_poseSlots, 3);
    }
    rage_free(skeleton);
}
