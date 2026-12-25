/**
 * anim_frame_dofs.cpp - which dofs an animation frame has
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A frame only holds the dofs that it was set up for; sampling and blending
 * skip the others. The list is sorted by type and id for the binary search
 * in AnimFrame_FindDof.
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/io/fiSerialize.hpp"

#include <new>
#include <utility>

namespace {

uint32_t DofKey(const crAnimDof* dof) {
    return (static_cast<uint32_t>(dof->m_type) << 16) | dof->m_id;
}

/**
 * NewDof @ 0x8224A880 | size: 0xE8
 */
crAnimDof* NewDof(uint8_t kind) {
    switch (kind) {
        case kAnimDofVector:
            return new crAnimDofVector3;
        case kAnimDofQuaternion:
            return new crAnimDofQuaternion;
        case kAnimDofFloat:
            return new crAnimDofFloat;
        default:
            return nullptr;
    }
}

/**
 * RestoreDof @ 0x8224A968 | size: 0x90
 *
 * Gives a dof that was loaded as a resource its class. The values stay.
 */
void RestoreDof(crAnimDof* dof, uint8_t kind) {
    if (dof == nullptr) {
        return;
    }
    switch (kind) {
        case kAnimDofVector:
            new (dof) crAnimDofVector3;
            break;
        case kAnimDofQuaternion:
            new (dof) crAnimDofQuaternion;
            break;
        case kAnimDofFloat:
            new (dof) crAnimDofFloat;
            break;
        default:
            break;
    }
}

/** Makes room for more dofs without adding one. */
void ReserveDofs(crAnimFrame* frame, uint16_t growBy) {
    frame->m_dofs.Append(growBy);
    --frame->m_dofs.m_count;
}

/** Empties a frame and gives it memory for a number of dofs. */
void ResetDofs(crAnimFrame* frame, int capacity) {
    if (frame->m_dofs.m_count == 0) {
        ReserveDofs(frame, static_cast<uint16_t>(capacity));
        return;
    }
    AnimFrame_Clear(frame);
    if (capacity != 0) {
        frame->m_dofs.Allocate(capacity);
    } else {
        frame->m_dofs.m_elements = nullptr;
        frame->m_dofs.m_capacity = 0;
    }
}

/** Adds a dof at the end of the list. */
void AppendDof(crAnimFrame* frame, int kind, uint8_t type, uint16_t id) {
    crAnimDof* dof = frame->CreateDof(kind);
    dof->m_type = type;
    dof->m_id = id;
    frame->m_dofs.Append(1) = dof;
}

}  // namespace

/**
 * PlaceDof @ 0x8224DFC0 | size: 0x138
 *
 * Constructor of a pointer in the list: restores the dof if the list is part
 * of a resource that is being loaded, and clears the pointer otherwise.
 */
static void PlaceDof(crAnimDof*& dof) {
    if (!rage::ResourceMap::IsLoading(dof)) {
        dof = nullptr;
        return;
    }
    rage::ResourceMap::GetCurrent()->Fixup(dof);
    dof->RestoreInPlace(*rage::ResourceMap::GetCurrent());
}

static crAnimDof** NewDofPointers(int count) {
    crAnimDof** const elements = new crAnimDof*[count];
    if (elements == nullptr) {
        return nullptr;
    }
    for (int i = 0; i < count; ++i) {
        PlaceDof(elements[i]);
    }
    return elements;
}

/** AnimDofList::Allocate @ 0x8224DDE8 | size: 0xB0 */
void AnimDofList::Allocate(int capacity) {
    m_elements = NewDofPointers(capacity);
    m_capacity = static_cast<uint16_t>(capacity);
}

/**
 * AnimDofList::Append @ 0x8224DE98 | size: 0x128
 */
crAnimDof*& AnimDofList::Append(uint16_t growBy) {
    if (m_count == m_capacity) {
        m_capacity = static_cast<uint16_t>(m_capacity + growBy);
        crAnimDof** elements = NewDofPointers(m_capacity);
        for (uint16_t i = 0; i < m_count; ++i) {
            elements[i] = m_elements[i];
        }
        delete[] m_elements;
        m_elements = elements;
    }
    return m_elements[m_count++];
}

/**
 * crAnimFrame::crAnimFrame(other) @ 0x8224AA68 | size: 0x94
 */
crAnimFrame::crAnimFrame(const crAnimFrame& other) {
    AnimFrame_InitFromFrame(this, &other);
    AnimFrame_Blend(this, &other, nullptr, nullptr, nullptr, 0.0f, AnimDof_CopyCallback, 0);
}

/**
 * crAnimFrame::crAnimFrame(map) @ 0x8224AB00 | size: 0xD4
 *
 * The other members keep the values that were loaded.
 */
crAnimFrame::crAnimFrame(const rage::ResourceMap& map)
    : m_reservedBeforeDofs(m_reservedBeforeDofs), m_dofs(m_dofs) {
    rage::Relocate(m_dofs.m_elements, map);
    for (int i = 0; i < m_dofs.m_count; ++i) {
        rage::Relocate(m_dofs[i], map);
        RestoreDof(m_dofs[i], m_dofs[i]->GetKind());
    }
}

/**
 * crAnimFrame::~crAnimFrame @ 0x8224ABD8 | size: 0x4C
 */
crAnimFrame::~crAnimFrame() {
    AnimFrame_Clear(this);
    if (m_dofs.m_capacity != 0) {
        delete[] m_dofs.m_elements;
    }
}

/** crAnimFrame::CreateDof @ 0x8224C0F8 | size: 0x8 */
crAnimDof* crAnimFrame::CreateDof(int kind) {
    return NewDof(static_cast<uint8_t>(kind));
}

/** crAnimFrame::DeleteDof @ 0x8224C100 | size: 0x24 */
void crAnimFrame::DeleteDof(crAnimDof* dof) {
    delete dof;
}

/**
 * AnimFrame_InitFromFrame @ 0x8224ACA0 | size: 0xBC
 */
void AnimFrame_InitFromFrame(crAnimFrame* frame, const crAnimFrame* other) {
    if (frame->m_dofs.m_count != 0) {
        AnimFrame_Clear(frame);
    }
    const int count = other->m_dofs.m_count;
    const int capacity = frame->m_dofs.m_count + count;
    if (capacity != 0) {
        frame->m_dofs.Allocate(capacity);
    } else {
        frame->m_dofs.m_elements = nullptr;
        frame->m_dofs.m_capacity = 0;
    }
    for (int i = 0; i < count; ++i) {
        const crAnimDof* dof = other->m_dofs[i];
        AppendDof(frame, dof->GetKind(), dof->m_type, dof->m_id);
    }
}

/**
 * AnimFrame_InitFromSkeleton @ 0x8224AD60 | size: 0x468
 */
void AnimFrame_InitFromSkeleton(crAnimFrame* frame, const crSkeletonData* skeleton) {
    const int boneCount = skeleton->m_boneCount;
    uint16_t dofCount = 0;
    const crBoneData* bone = skeleton->m_bones;
    for (int i = 0; i < boneCount; ++i, ++bone) {
        if (bone != nullptr) {
            if (bone->m_rotationAxisCount != 0) {
                ++dofCount;
            }
            if (bone->m_translationAxisCount != 0) {
                ++dofCount;
            }
        }
    }
    ResetDofs(frame, static_cast<uint16_t>(dofCount + 2));

    // Without ids of their own the bones are numbered by index, and the list is already sorted.
    bool isSorted = true;
    uint16_t id;
    if ((skeleton->m_flags & crSkeletonData::kRootTranslationOnly) != 0) {
        AppendDof(frame, kAnimDofVector, kAnimDofTranslation, 0);
        for (int i = 0; i < boneCount; ++i) {
            AnimSkeletonData_GetBoneId(skeleton, static_cast<uint16_t>(i), &id);
            isSorted = isSorted && static_cast<uint16_t>(i) == id;
            AppendDof(frame, kAnimDofQuaternion, kAnimDofRotation, id);
        }
    } else {
        for (int i = 0; i < boneCount; ++i) {
            bone = &skeleton->m_bones[i];
            if (bone != nullptr && bone->m_translationAxisCount != 0) {
                AnimSkeletonData_GetBoneId(skeleton, static_cast<uint16_t>(i), &id);
                isSorted = isSorted && static_cast<uint16_t>(i) == id;
                AppendDof(frame, kAnimDofVector, kAnimDofTranslation, id);
            }
        }
        for (int i = 0; i < boneCount; ++i) {
            bone = &skeleton->m_bones[i];
            if (bone != nullptr && bone->m_rotationAxisCount != 0) {
                AnimSkeletonData_GetBoneId(skeleton, static_cast<uint16_t>(i), &id);
                isSorted = isSorted && static_cast<uint16_t>(i) == id;
                AppendDof(frame, kAnimDofQuaternion, kAnimDofRotation, id);
            }
        }
    }
    AppendDof(frame, kAnimDofVector, kAnimDofMoverTranslation, 0);
    AppendDof(frame, kAnimDofQuaternion, kAnimDofMoverRotation, 0);

    if (!isSorted) {
        AnimFrame_SortDofs(frame, true);
    }
}

/**
 * AnimFrame_InitMover @ 0x8224B1C8 | size: 0x13C
 */
void AnimFrame_InitMover(crAnimFrame* frame) {
    ResetDofs(frame, 2);
    AppendDof(frame, kAnimDofVector, kAnimDofMoverTranslation, 0);
    AppendDof(frame, kAnimDofQuaternion, kAnimDofMoverRotation, 0);
}

/**
 * AnimFrame_InitPair @ 0x8224B308 | size: 0xEC
 */
void AnimFrame_InitPair(crAnimFrame* frame, int /*unused*/, const uint8_t* types, const uint16_t* ids,
                        const uint8_t* kinds) {
    ResetDofs(frame, 2);
    for (int i = 0; i < 2; ++i) {
        AppendDof(frame, kinds[i], types[i], ids[i]);
    }
    AnimFrame_SortDofs(frame, true);
}

/**
 * AnimFrame_InitFromClip @ 0x8224B3F8 | size: 0x100
 */
void AnimFrame_InitFromClip(crAnimFrame* frame, const crAnimation* clip) {
    const int count = clip->m_tracks.GetCount();
    ResetDofs(frame, count);
    for (int i = 0; i < count; ++i) {
        const AnimTrack* track = clip->m_tracks[i];
        AppendDof(frame, track->GetKind(), track->m_type, track->m_id);
    }
}

/**
 * AnimFrame_Read @ 0x8224B4F8 | size: 0x1F8
 */
void AnimFrame_Read(crAnimFrame* frame, fiStream* stream, int valueCount, uint32_t flags) {
    const bool hasMover = (flags & kFileFrameHasMover) != 0;
    // Three numbers each: a rotation for every bone and the mover, and one translation or two.
    const int rotationCount = valueCount / 3 - (hasMover ? 1 : 0) - 1;

    for (uint16_t i = 0; i < rotationCount; ++i) {
        const bool isMover = i == rotationCount - 1 && hasMover;
        const uint16_t id = isMover ? 0 : i;
        float values[3];

        rage::fiStream_ReadInts(stream, values, 3);
        if (i == 0 || isMover) {
            crAnimDof* translation = frame->CreateDof(kAnimDofVector);
            translation->m_type = isMover ? kAnimDofMoverTranslation : kAnimDofTranslation;
            translation->m_id = id;
            alignas(16) float position[4];
            position[0] = values[0];
            position[1] = values[1];
            position[2] = values[2];
            translation->SetVector(position);
            AnimFrame_InsertDof(frame, translation);
            rage::fiStream_ReadInts(stream, values, 3);
        }

        crAnimDof* rotation = frame->CreateDof(kAnimDofQuaternion);
        rotation->m_type = isMover ? kAnimDofMoverRotation : kAnimDofRotation;
        rotation->m_id = id;
        alignas(16) float eulers[4];
        eulers[0] = values[0];
        eulers[1] = values[1];
        eulers[2] = values[2];
        alignas(16) float matrix[16];
        Matrix_FromEulersXYZ(matrix, eulers);
        alignas(16) float quaternion[4];
        Quat_FromMatrix(quaternion, matrix);
        rotation->SetQuaternion(quaternion);
        AnimFrame_InsertDof(frame, rotation);
    }

    if ((flags & kFileFrameHasExtra) != 0) {
        float extra;
        rage::fiStream_ReadInts(stream, &extra, 1);
    }
}

/**
 * AnimFrame_AddDof @ 0x8224BD18 | size: 0x80
 */
bool AnimFrame_AddDof(crAnimFrame* frame, uint8_t type, uint16_t /*unused*/, int kind) {
    crAnimDof* dof = frame->CreateDof(kind);
    dof->m_type = type;
    dof->m_id = 0;
    if (AnimFrame_InsertDof(frame, dof)) {
        return true;
    }
    frame->DeleteDof(dof);
    return false;
}

/**
 * AnimFrame_InsertDof @ 0x8224BD98 | size: 0x15C
 */
bool AnimFrame_InsertDof(crAnimFrame* frame, crAnimDof* dof) {
    const uint32_t key = DofKey(dof);
    int low = 0;
    int high = frame->m_dofs.m_count - 1;
    while (low <= high) {
        const int middle = (low + high) >> 1;
        const uint32_t middleKey = DofKey(frame->m_dofs[middle]);
        if (middleKey == key) {
            return false;
        }
        if (middleKey > key) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }

    ReserveDofs(frame, 1);
    for (int i = frame->m_dofs.m_count; i > low; --i) {
        frame->m_dofs[i] = frame->m_dofs[i - 1];
    }
    ++frame->m_dofs.m_count;
    frame->m_dofs[low] = dof;
    return true;
}

/**
 * AnimFrame_SortDofs @ 0x8224BF98 | size: 0x15C
 */
void AnimFrame_SortDofs(crAnimFrame* frame, bool /*unused*/) {
    int count = frame->m_dofs.m_count;
    if (count <= 1) {
        return;
    }
    // Every pass brings the lowest dof of the rest to the front.
    for (int first = 0; first < count; ++first) {
        bool isSorted = true;
        for (int i = count - 2; i >= first; --i) {
            const uint32_t key = DofKey(frame->m_dofs[i]);
            const uint32_t nextKey = DofKey(frame->m_dofs[i + 1]);
            if (key == nextKey) {
                delete frame->m_dofs[i + 1];
                --count;
                --frame->m_dofs.m_count;
                frame->m_dofs[i + 1] = frame->m_dofs[frame->m_dofs.m_count];
                isSorted = false;
            } else if (key > nextKey) {
                std::swap(frame->m_dofs[i], frame->m_dofs[i + 1]);
                isSorted = false;
            }
        }
        if (isSorted) {
            break;
        }
    }
}
