/**
 * locomotion.cpp - bone lookup and two entry points under older names
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The locomotion states themselves are in src/game/creature/locomotion_state.cpp,
 * the functions that apply dofs to a skeleton in
 * src/rage/animation/anim_skeleton.cpp.
 */

#include "rage/animation/anim_frame.hpp"

#include <cstring>

/**
 * mfMotionClipRAGE_B8D8_g @ 0x8214B8D8 | size: 0xB0
 *
 * Finds a bone of a skeleton by name, case sensitive; nullptr if there is
 * none. The project's name for it is misleading: it has nothing to do with
 * motion clips. The last two parameters exist only for older callers.
 */
void* mfMotionClipRAGE_B8D8_g(void* skeletonData, const char* boneName, unsigned int /*unused*/,
                              unsigned int /*unused*/) {
    const AnimSkeletonData* data = static_cast<const AnimSkeletonData*>(skeletonData);
    for (int i = 0; i < data->m_boneCount; ++i) {
        if (std::strcmp(data->m_bones[i].m_name, boneName) == 0) {
            return &data->m_bones[i];
        }
    }
    return nullptr;
}

// pong_player_state.cpp calls the dof functions 0x8224C128 and 0x8224C288 by
// these names, with the dof as a 32-bit address.

/** Applies one dof; the body is LocomotionStateAnim_C128_g. @ 0x8224C128 */
void LocomotionStateAnim_BlendLocomotionAnims(uint32_t dofAddress, void* skeleton, float weight) {
    LocomotionStateAnim_C128_g(reinterpret_cast<void*>(static_cast<uintptr_t>(dofAddress)), skeleton,
                               weight);
}

/** Applies one dof; the body is LocomotionStateAnim_C288_g. @ 0x8224C288 */
void LocomotionStateAnim_TransitionLocomotionState(uint32_t dofAddress, void* skeleton, float weight) {
    LocomotionStateAnim_C288_g(reinterpret_cast<void*>(static_cast<uintptr_t>(dofAddress)), skeleton,
                               weight);
}
