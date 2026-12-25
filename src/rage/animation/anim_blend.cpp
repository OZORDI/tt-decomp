/**
 * anim_blend.cpp - blending one animation frame into another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The filters are rage::crAnimFrame blend callbacks: they limit a blend to
 * some bones and give each bone its own weight.
 */

#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"

#include <new>

static uint32_t DofKey(const crAnimDof* dof) {
    return ((uint32_t)dof->m_type << 16) | dof->m_id;
}

static bool IsBoneDof(uint8_t type) {
    return type == kAnimDofTranslation || type == kAnimDofRotation;
}

/**
 * AnimFrame_Blend @ 0x8224B800 | size: 0x228
 *
 * Both dof lists are sorted, so one pass over each finds the common dofs.
 */
void AnimFrame_Blend(crAnimFrame* frame, const crAnimFrame* other, void* filterObject,
                     AnimDofFilterFn filter, const void* filterData, float weight,
                     AnimDofBlendFn blend, int /*unused*/) {
    const int otherCount = other->m_dofs.m_count;
    int otherIndex = 0;

    for (int index = 0; index < (int)frame->m_dofs.m_count; index++) {
        crAnimDof* dof = frame->m_dofs[index];
        const uint32_t key = DofKey(dof);

        while (otherIndex < otherCount && DofKey(other->m_dofs[otherIndex]) < key) {
            otherIndex++;
        }
        if (otherIndex >= otherCount || DofKey(other->m_dofs[otherIndex]) != key) {
            continue;
        }

        crAnimDof* otherDof = other->m_dofs[otherIndex++];
        if (!filter) {
            blend(dof, otherDof, weight, 0);
            continue;
        }
        float dofWeight = 1.0f;
        if (filter(filterObject, dof->m_type, dof->m_id, filterData, &dofWeight)) {
            blend(dof, otherDof, dofWeight * weight, 0);
        }
    }
}

/**
 * AnimDof_CopyCallback @ 0x82378450 | size: 0x10
 */
void AnimDof_CopyCallback(crAnimDof* dof, crAnimDof* other, float /*weight*/, int /*unused*/) {
    dof->CopyFrom(other);
}

/**
 * AnimDof_BlendCallback @ 0x8224BB98 | size: 0x10
 */
void AnimDof_BlendCallback(crAnimDof* dof, crAnimDof* other, float weight, int /*unused*/) {
    dof->BlendTo(other, weight);
}

/** crAnimWeightSet(map), expanded inline in AnimBoneWeightFilter(map) */
crAnimWeightSet::crAnimWeightSet(const rage::ResourceMap& map) {
    rage::Relocate(m_name, map);
    rage::Relocate(m_weights, map);
    m_reservedAfterWeights = 0;
}

/** crAnimWeightSet::~crAnimWeightSet @ 0x8224D3D8 | size: 0x80 */
crAnimWeightSet::~crAnimWeightSet() {
    delete[] m_weights;
    m_weights = nullptr;
    m_reservedBeforeWeights = 0;
    delete[] m_name;
}

/** AnimBoneWeightFilter(map) @ 0x822480B0 | size: 0xF4 */
AnimBoneWeightFilter::AnimBoneWeightFilter(const rage::ResourceMap& map) {
    rage::Relocate(m_skeleton, map);
    rage::Relocate(m_weightSet, map);
    if (m_weightSet != nullptr) {
        new (m_weightSet) crAnimWeightSet(map);
    }
}

/** FilteredAnimFrame(map) @ 0x820EB690 | size: 0x88 */
FilteredAnimFrame::FilteredAnimFrame(const rage::ResourceMap& map) : m_dofs(map), m_filter(m_filter) {
    rage::Relocate(m_filter, map);
    if (m_filter != nullptr) {
        new (m_filter) AnimBoneWeightFilter(map);
    }
}

/**
 * AnimFilter_BoneWeight @ 0x822481A8 | size: 0xA4
 */
bool AnimFilter_BoneWeight(void* /*filterObject*/, uint8_t type, uint16_t id,
                           const void* filterData, float* outWeight) {
    const auto* data = (const AnimBoneWeightFilter*)filterData;
    uint16_t boneIndex;

    if (!IsBoneDof(type) || !AnimSkeletonData_FindBoneIndex(data->m_skeleton, id, &boneIndex)) {
        return false;
    }
    *outWeight = data->m_weightSet->m_weights[boneIndex];
    return *outWeight > 0.0f;
}

/**
 * AnimFilter_BoneSlotWeight @ 0x82248250 | size: 0xB4
 */
bool AnimFilter_BoneSlotWeight(void* /*filterObject*/, uint8_t type, uint16_t id,
                               const void* filterData, float* outWeight) {
    const auto* data = (const AnimBoneSlotWeightFilter*)filterData;
    uint16_t boneIndex;

    if (!IsBoneDof(type) || !AnimSkeletonData_FindBoneIndex(data->m_skeleton, id, &boneIndex)) {
        return false;
    }
    const int32_t slot = data->m_slotOfBone[boneIndex];
    if (slot < 0) {
        return false;
    }
    *outWeight = data->m_slotWeights[slot];
    return *outWeight > 0.0f;
}

static bool SortedListContains(const uint16_t* list, int32_t count, uint16_t value) {
    int32_t index = 0;
    while (index < count && list[index] < value) {
        index++;
    }
    return index < count && list[index] == value;
}

/**
 * AnimFilter_BoneRange @ 0x82248308 | size: 0x130
 *
 * Without a skeleton the dof id itself is used as the bone index.
 */
bool AnimFilter_BoneRange(void* /*filterObject*/, uint8_t type, uint16_t id,
                          const void* filterData, float* outWeight) {
    const auto* data = (const AnimBoneRangeFilter*)filterData;

    if (!IsBoneDof(type)) {
        return true;
    }

    uint16_t boneIndex = id;
    if (data->m_skeleton) {
        AnimSkeletonData_FindBoneIndex(data->m_skeleton, id, &boneIndex);
    }

    if (data->m_lastBone >= 0 && (int32_t)boneIndex > data->m_lastBone) {
        return false;
    }
    if (data->m_firstBone >= 0 && (int32_t)boneIndex < data->m_firstBone) {
        return false;
    }
    if (data->m_bones && !SortedListContains(data->m_bones, data->m_boneCount, boneIndex)) {
        return false;
    }
    if (data->m_weightSet) {
        *outWeight = data->m_weightSet->m_weights[boneIndex];
    }
    return true;
}

/**
 * AnimFrame_VisitDofs @ 0x8224B6F0 | size: 0x10C
 */
void AnimFrame_VisitDofs(const crAnimFrame* frame, AnimDofFilterFn filter, const void* filterData, float,
                         AnimDofVisitFn visit, void* visitData) {
    for (int i = 0; i < (int)frame->m_dofs.m_count; i++) {
        crAnimDof* dof = frame->m_dofs[i];
        float weight = 1.0f;
        if (!filter || filter(nullptr, dof->m_type, dof->m_id, filterData, &weight)) {
            visit(dof, weight * 0.0f, visitData);
        }
    }
}

/**
 * AnimFrame_BlendMany @ 0x8224BA28 | size: 0x170
 */
void AnimFrame_BlendMany(crAnimFrame* frame, const atArray<crAnimFrame*>& others, AnimDofFilterFn,
                         const void*, const atArray<float>& weights, int, AnimDofBlendFn, int) {
    const int count = weights.GetCount();
    float sum = 0.0f;
    for (int i = 0; i < count; i++) {
        sum += weights[i];
    }
    sum = sum - 1.0f >= 0.0f ? 1.0f : sum;

    // The weight of what the frame holds so far.
    float blended = sum > 0.999f ? 0.0f : 1.0f - sum;
    for (int i = 0; i < count; i++) {
        const float weight = weights[i];
        if (weight >= 0.001f) {
            void* filterObject = (void*)(intptr_t)i;
            AnimFrame_Blend(frame, others[i], filterObject, nullptr, nullptr,
                            weight / (weight + blended), AnimDof_BlendCallback, 0);
            blended += weight;
        }
    }
}
