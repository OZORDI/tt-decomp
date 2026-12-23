/**
 * locomotion.cpp - looking up a bone by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The locomotion states themselves are in src/game/creature/locomotion_state.cpp,
 * the functions that apply dofs to a skeleton in
 * src/rage/animation/anim_skeleton.cpp.
 */

#include "rage/animation/anim_frame.hpp"

#include <cstring>

/**
 * AnimSkeletonData_FindBone @ 0x8214B8D8 (was mfMotionClipRAGE_B8D8_g) | size: 0xB0
 *
 * Finds a bone of a skeleton by name, case sensitive; nullptr if there is
 * none. The last two parameters exist only for older callers.
 */
void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int /*unused*/,
                                unsigned int /*unused*/) {
    const AnimSkeletonData* data = static_cast<const AnimSkeletonData*>(skeletonData);
    for (int i = 0; i < data->m_boneCount; ++i) {
        if (std::strcmp(data->m_bones[i].m_name, boneName) == 0) {
            return &data->m_bones[i];
        }
    }
    return nullptr;
}
