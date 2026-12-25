/**
 * anim_skeleton.cpp - turning sampled dofs into bone matrices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/rage_allocator.h"
#include "rage/misc/rage_cm_types.hpp"

#include <cstring>
#include <new>
#include <utility>

struct phMat44;
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);           // 3x3 only @ 0x820C3BC8
void phMatrix34TransposeMultiply(float* matrix, const float* parent);  // @ 0x821181C8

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
 * AnimSkeletonData_GetBoneId @ 0x8224A9F8 | size: 0x6C
 */
bool AnimSkeletonData_GetBoneId(const AnimSkeletonData* data, uint16_t index, uint16_t* outId) {
    if ((data->m_flags & AnimSkeletonData::kHasBoneIds) == 0) {
        *outId = index;
        return true;
    }
    if (index >= data->m_boneCount) {
        return false;
    }
    *outId = data->m_bones[index].m_id;
    return true;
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
 * AnimSkeleton_ApplyDof @ 0x8224C128 | size: 0x160
 *
 * The original also tests the flags of the bone, but forces bits on in them
 * just before the test, so those tests never reject a bone.
 */
void AnimSkeleton_ApplyDof(AnimDof* dof, float /*unused*/, void* skeletonPtr) {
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
 * AnimSkeleton_ApplyDofRootOnly @ 0x8224C288 | size: 0xCC
 */
void AnimSkeleton_ApplyDofRootOnly(AnimDof* dof, float /*unused*/, void* skeletonPtr) {
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;

    if (dof->m_type == kAnimDofRotation) {
        ApplyRotation(dof, skeleton);
    } else if (dof->m_type == kAnimDofTranslation && dof->m_id == 0) {
        memcpy(&skeleton->m_localBones[0].m_matrix[12], dof->GetVector(), 4 * sizeof(float));
    }
}

static bool OnlyRootMoves(const AnimSkeletonData* data) {
    return (data->m_flags & AnimSkeletonData::kRootTranslationOnly) != 0;
}

AnimDofVisitFn AnimSkeleton_GetApplyFunction(const AnimSkeleton* skeleton) {
    return OnlyRootMoves(skeleton->m_data) ? AnimSkeleton_ApplyDofRootOnly : AnimSkeleton_ApplyDof;
}

/** Not a function of its own in the original, where this loop is written out in several places. */
void AnimSkeleton_ApplyFrame(AnimSkeleton* skeleton, const AnimFrame* frame) {
    const AnimDofVisitFn apply = AnimSkeleton_GetApplyFunction(skeleton);
    for (int i = 0; i < frame->m_dofs.m_count; i++) {
        apply(frame->m_dofs[i], 0.0f, skeleton);
    }
}

/**
 * AnimSkeleton_ReadDof @ 0x8224BBA8 | size: 0x16C
 */
void AnimSkeleton_ReadDof(AnimDof* dof, float /*unused*/, void* skeletonPtr) {
    AnimSkeleton* skeleton = (AnimSkeleton*)skeletonPtr;
    if (dof->m_type != kAnimDofRotation && dof->m_type != kAnimDofTranslation) {
        return;
    }
    uint16_t boneIndex;
    if (!AnimSkeletonData_FindBoneIndex(skeleton->m_data, dof->m_id, &boneIndex)) {
        return;
    }
    const AnimLocalBone& bone = skeleton->m_localBones[boneIndex];
    const bool rootOnly = OnlyRootMoves(skeleton->m_data);

    if (dof->m_type == kAnimDofRotation) {
        if (rootOnly || (bone.m_dofFlags & kBoneRotates) != 0) {
            alignas(16) float quaternion[4];
            Quat_FromMatrix(quaternion, bone.m_matrix);
            dof->SetQuaternion(quaternion);
            return;
        }
    } else if ((rootOnly && dof->m_id == 0) || (bone.m_dofFlags & kBoneMoves) != 0) {
        dof->SetVector(&bone.m_matrix[12]);
        return;
    }
    dof->SetToIdentity();
}

/**
 * AnimSkeleton_ApplyFrameToBones @ 0x8224C550 | size: 0x278
 *
 * The first bone of a branch is looked up at the position that the list has
 * reached, not at i. The two differ after a bone with others below it, so
 * only the first entry of bones is sure to bring its own branch along.
 */
void AnimSkeleton_ApplyFrameToBones(const AnimFrame* frame, AnimSkeleton* skeleton, int boneCount,
                                    const int32_t* bones, bool onlyTheseBones) {
    if (boneCount <= 0) {
        AnimSkeleton_ApplyFrame(skeleton, frame);
        return;
    }

    uint16_t* list = new uint16_t[skeleton->m_boneCount];
    int count = 0;
    for (int i = 0; i < boneCount; ++i) {
        list[count] = static_cast<uint16_t>(bones[i]);
        if (!onlyTheseBones) {
            AnimBone* root = &skeleton->m_data->m_bones[bones[count]];
            for (AnimBone* bone = AnimBone_Next(root, root); bone; bone = AnimBone_Next(bone, root)) {
                list[++count] = bone->m_index;
            }
        }
        ++count;
    }

    bool isSorted;
    do {
        isSorted = true;
        for (int i = 1; i < count; ++i) {
            if (list[i - 1] > list[i]) {
                std::swap(list[i - 1], list[i]);
                isSorted = false;
            }
        }
    } while (!isSorted);

    const AnimBoneRangeFilter filter = {skeleton->m_data, nullptr, -1, -1, count, list};
    AnimFrame_VisitDofs(frame, AnimFilter_BoneRange, &filter, 0.0f,
                        AnimSkeleton_GetApplyFunction(skeleton), skeleton);
    delete[] list;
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

/** Index after the last bone below `bone`; the bones below one bone follow it in the list. */
static int GetBranchEnd(const AnimSkeletonData* data, const AnimBone* bone) {
    for (const AnimBone* last = &data->m_bones[bone->m_index]; last != nullptr; last = last->m_parent) {
        if (last->m_nextSibling != nullptr) {
            return last->m_nextSibling->m_index;
        }
    }
    return data->m_boneCount;
}

/** AnimSkeleton_CalcBoneMatricesFrom @ 0x8214C9C8 (was pongCreatureInst_C9C8_g) | size: 0xD8 */
void AnimSkeleton_CalcBoneMatricesFrom(AnimSkeleton* skeleton, const AnimBone* bone) {
    if (bone->m_parent == nullptr) {
        AnimSkeleton_CalcBoneMatrices(skeleton);
        return;
    }

    const AnimSkeletonData* const data = skeleton->m_data;
    const int end = GetBranchEnd(data, bone);
    for (int i = bone->m_index; i < end; i++) {
        Matrix_Multiply(skeleton->m_boneMatrices[i], skeleton->m_localBones[i].m_matrix,
                        skeleton->m_boneMatrices[data->m_parentIndices[i]]);
    }
}

/** AnimSkeleton_CalcLocalMatricesFrom @ 0x8214CC28 (was LocomotionStateAnim_CC28_g) | size: 0x140 */
void AnimSkeleton_CalcLocalMatricesFrom(AnimSkeleton* skeleton, const AnimBone* bone) {
    if (bone->m_parent == nullptr) {
        AnimSkeleton_CalcLocalMatrices(skeleton);
        return;
    }

    const AnimSkeletonData* const data = skeleton->m_data;
    const int end = GetBranchEnd(data, bone);
    for (int i = bone->m_index; i < end; i++) {
        alignas(16) float inverse[16];
        memcpy(inverse, skeleton->m_boneMatrices[data->m_parentIndices[i]], sizeof(inverse));
        Matrix_InvertInPlace(inverse);
        Matrix_Multiply(skeleton->m_localBones[i].m_matrix, skeleton->m_boneMatrices[i], inverse);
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

/** One lane of a transformed point. The sum is rounded once, like that of the vector unit. */
static inline float TransformLane(const float* point, float x, float y, float z, float offset) {
    return static_cast<float>(static_cast<double>(point[0]) * x + static_cast<double>(point[1]) * y +
                              static_cast<double>(point[2]) * z + offset);
}

/** Turns the rotation around. The fourth lanes get the translation, which the fourth row keeps. */
static void TransposeJointFrame(float* transposed, const float* jointFrame) {
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 4; col++) {
            transposed[row * 4 + col] = jointFrame[col * 4 + row];
        }
    }
    memcpy(&transposed[12], &jointFrame[12], 4 * sizeof(float));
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
    const float* jointFrame = &g_identityMatrix.m_aRows[0].x;
    if (bone->m_parent && skeleton->m_data->m_jointFrames) {
        jointFrame = skeleton->m_data->m_jointFrames[bone->m_parent->m_index];
    }
    float* local = skeleton->m_localBones[bone->m_index].m_matrix;

    alignas(16) float pre[16] = {};
    Matrix_FromEulersXYZ(pre, (void*)bone->m_preEulers);
    Matrix_Multiply(matrix, pre, (void*)jointFrame);

    // transpose(J) * inverse(pre); both are pure rotations.
    alignas(16) float unjoint[16];
    TransposeJointFrame(unjoint, jointFrame);
    phMatrix34TransposeMultiply(unjoint, pre);

    Matrix_PostMultiply(matrix, local);
    Matrix_PostMultiply(matrix, unjoint);
    Matrix_PostMultiply(matrix, pre);

    alignas(16) float post[16] = {};
    Matrix_FromEulersXYZ(post, (void*)bone->m_postEulers);
    Matrix_PreMultiply(matrix, post);

    for (int col = 0; col < 3; col++) {
        const float* axis = &jointFrame[col * 4];
        matrix[col + 12] = TransformLane(&local[12], axis[0], axis[1], axis[2], jointFrame[col + 12]);
    }
    matrix[15] = local[12];
}

/**
 * AnimSkeleton_SetJointMatrix @ 0x8214D170 (was pongCreatureInst_D170_g) | size: 0x310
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
void AnimSkeleton_SetJointMatrix(AnimSkeleton* skeleton, const AnimBone* bone, const float* matrix) {
    const float* jointFrame = &g_identityMatrix.m_aRows[0].x;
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
        }
    }
    TransposeJointFrame(local, jointFrame);

    phMatrix34TransposeMultiply(local, pre);
    Matrix_PostMultiply(local, (void*)matrix);
    phMatrix34TransposeMultiply(local, pre);
    Matrix_PreMultiply(local, unpost);
    Matrix_PostMultiply(local, preJoint);

    for (int col = 0; col < 3; col++) {
        local[col + 12] = TransformLane(&matrix[12], jointFrame[col], jointFrame[col + 4], jointFrame[col + 8],
                                        jointFrame[col + 12]);
    }
    local[15] = matrix[12];
}

/**
 * AnimSkeleton_SetLocalMatrix @ 0x82137D70 | size: 0x80
 */
void AnimSkeleton_SetLocalMatrix(AnimSkeleton* skeleton, const AnimBone* bone, const float* matrix) {
    if (skeleton->m_data->m_flags & AnimSkeletonData::kPlainLocalMatrices) {
        memcpy(skeleton->m_localBones[bone->m_index].m_matrix, matrix, 16 * sizeof(float));
    } else {
        AnimSkeleton_SetJointMatrix(skeleton, bone, matrix);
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
    memcpy(offset, bone->m_restTranslation, 3 * sizeof(float));

    alignas(16) float joint[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0};
    if (bone->m_parent) {
        AnimBone_GetJointRotation(bone->m_parent, joint);
    }
    const float rest[3] = {offset[0], offset[1], offset[2]};
    for (int axis = 0; axis < 3; axis++) {
        const float* row = &joint[axis * 4];
        offset[axis] = TransformLane(rest, row[0], row[1], row[2], joint[axis + 12]);
    }
    offset[3] = rest[0];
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
        for (int col = 0; col < 4; col++) {
            const int from = col == 3 ? 0 : col;
            target[col + 12] =
                source[col + 12] - TransformLane(origin, source[from], source[from + 4], source[from + 8], 0.0f);
        }
    }
}

// ── Life of a skeleton ──────────────────────────────────────────────────────

/**
 * FreeSkeletonData @ 0x8214BE18 | size: 0xD0
 *
 * The bones were allocated as an array of 16-byte aligned objects, with the
 * count in front.
 */
static void FreeSkeletonData(AnimSkeletonData* data) {
    if (data->m_bones) {
        uint32_t* allocation = (uint32_t*)data->m_bones - 4;
        for (int i = (int)allocation[0] - 1; i >= 0; --i) {
            rage_free((void*)data->m_bones[i].m_name);
        }
        rage_free(allocation);
    }
    if (data->m_parentIndices) {
        rage_free((void*)data->m_parentIndices);
        data->m_parentIndices = nullptr;
    }
    if (data->m_jointFrames) {
        rage_free((void*)data->m_jointFrames);
        data->m_jointFrames = nullptr;
    }
}

/**
 * AnimSkeletonData_Release @ 0x82126A90 | size: 0x80
 */
int AnimSkeletonData_Release(AnimSkeletonData* data) {
    if (--data->m_refCount != 0) {
        return data->m_refCount;
    }
    AnimSkeletonData_Delete(data);
    return 0;
}

void AnimSkeletonData_Delete(AnimSkeletonData* data) {
    FreeSkeletonData(data);
    if (data->m_boneIdCapacity) {
        rage_free((void*)data->m_boneIds);
    }
    rage_free(data);
}

/**
 * AllocatePose @ 0x8213CBD8 | size: 0x78
 *
 * Gives a pose a matrix for every bone, unless it has its memory already.
 */
static void AllocatePose(AnimSkeleton::PoseSlot* pose, int boneCount) {
    if (pose->m_capacity == 0) {
        pose->m_capacity = (uint16_t)boneCount;
        pose->m_matrices =
            boneCount ? (float(*)[16]) operator new((size_t)boneCount * sizeof(float[16])) : nullptr;
    }
    pose->m_count = (uint16_t)boneCount;
}

/**
 * AnimSkeleton_Construct @ 0x8214C320 | size: 0x68
 */
void AnimSkeleton_Construct(AnimSkeleton* skeleton, int boneCount, int /*unused*/) {
    *skeleton = {};
    AnimSkeleton_Allocate(skeleton, boneCount, 1);
}

/**
 * AnimSkeleton_Allocate @ 0x8214C530 | size: 0x1A0
 *
 * There is always one pose slot, whose matrices are the ones in use.
 */
void AnimSkeleton_Allocate(AnimSkeleton* skeleton, int boneCount, int /*unused*/) {
    skeleton->m_boneCount = boneCount;
    skeleton->m_localBones =
        (AnimLocalBone*)operator new((size_t)boneCount * sizeof(AnimLocalBone));  // 16-byte aligned
    for (int i = 0; i < boneCount; ++i) {
        AnimLocalBone& bone = skeleton->m_localBones[i];
        memcpy(bone.m_matrix, &g_identityMatrix, sizeof(bone.m_matrix));
        bone.m_skeleton = nullptr;
        bone.m_boneIndex = 0;
        bone.m_dofFlags = 0;
        bone.m_reservedAfterDofFlags = 0;
    }

    if (skeleton->m_poseCapacity == 0) {
        skeleton->m_poseCapacity = 1;
        skeleton->m_poseSlots = new AnimSkeleton::PoseSlot[1];
    }
    skeleton->m_poseCount = 1;
    AllocatePose(&skeleton->m_poseSlots[0], skeleton->m_boneCount);
    skeleton->m_reservedBeforeCurrentPose = 0;
    skeleton->m_currentPose = 0;
    skeleton->m_boneMatrices = skeleton->m_poseSlots[0].m_matrices;

    for (int i = 0; i < skeleton->m_boneCount; ++i) {
        skeleton->m_localBones[i].m_skeleton = skeleton;
        skeleton->m_localBones[i].m_boneIndex = i;
    }
}

/**
 * AnimSkeleton_Init @ 0x8214C6D0 | size: 0xB8
 */
void AnimSkeleton_Init(AnimSkeleton* skeleton, AnimSkeletonData* data, const float* rootTransform) {
    if (skeleton->m_boneCount == 0) {
        AnimSkeleton_Allocate(skeleton, data->m_boneCount, 1);
    }
    ++data->m_refCount;
    if (skeleton->m_data) {
        AnimSkeletonData_Release(skeleton->m_data);
    }
    skeleton->m_data = data;
    skeleton->m_rootTransform = rootTransform;
    skeleton->m_skinOrigins = nullptr;
    for (int i = 0; i < skeleton->m_data->m_boneCount; ++i) {
        skeleton->m_localBones[i].m_dofFlags = skeleton->m_data->m_bones[i].m_flags;
    }
    AnimSkeleton_ResetLocalMatrices(skeleton);
    AnimSkeleton_CalcBoneMatrices(skeleton);
}

/**
 * AnimSkeleton_Release @ 0x8214C788 | size: 0xF8
 */
void AnimSkeleton_Release(AnimSkeleton* skeleton) {
    if (skeleton->m_data) {
        AnimSkeletonData_Release(skeleton->m_data);
        skeleton->m_data = nullptr;
    }
    rage_free(skeleton->m_localBones);
    for (int i = 0; i < skeleton->m_poseCount; ++i) {
        AnimSkeleton::PoseSlot& pose = skeleton->m_poseSlots[i];
        rage_free(pose.m_matrices);
        pose.m_matrices = nullptr;
        pose.m_count = 0;
        pose.m_capacity = 0;
    }
    delete[] skeleton->m_poseSlots;
    *skeleton = {};
}

/** AnimSkeleton_Destroy @ 0x8214C4E0 | size: 0x50 */
void AnimSkeleton_Destroy(AnimSkeleton* skeleton) {
    AnimSkeleton_Release(skeleton);
    if (skeleton->m_poseCapacity) {
        delete[] skeleton->m_poseSlots;
    }
}

/** AnimSkeleton_Delete @ 0x820C5658 | size: 0x58 */
void AnimSkeleton_Delete(AnimSkeleton* skeleton) {
    AnimSkeleton_Destroy(skeleton);
    rage_free(skeleton);
}

/** AnimSkeleton::AnimSkeleton @ 0x8214C388 | size: 0x158 */
AnimSkeleton::AnimSkeleton(const rage::ResourceMap& map) {
    rage::RelocateOrClear(m_data);
    rage::RelocateOrClear(m_rootTransform);
    rage::RelocateOrClear(m_boneMatrices);
    rage::Relocate(m_poseSlots, map);
    for (int i = 0; i < m_poseCount; ++i) {
        rage::Relocate(m_poseSlots[i].m_matrices, map);
    }
    rage::RelocateOrClear(m_skinOrigins);
    rage::Relocate(m_localBones, map);
    for (int i = 0; i < m_boneCount; ++i) {
        rage::RelocateOrClear(m_localBones[i].m_skeleton);
    }
}
