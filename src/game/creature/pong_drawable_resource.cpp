/**
 * pong_drawable_resource.cpp - finishes a drawable that was loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_cloth.hpp"
#include "game/pong_drawable.hpp"
#include "game/random_order.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/grmodel/grm_edge_model.hpp"

using rage::Relocate;

namespace {

using Animation = pongDrawable::Animation;
using CrowdSlot = pongDrawable::CrowdSlot;
using CrowdSlotList = pongDrawable::CrowdSlotList;

constexpr float kRandomScale = 3.57627869e-07f;    // @ 0x82079FA0  3 / 2^23

/** @ 0x82228AF0 | size: 0xE4 (was gameLoop_8AF0_p46) */
void RestoreAnimation(Animation* animation, const rage::ResourceMap& map) {
    Relocate(animation->m_pName, map);
    rage::RelocateObject(animation->m_pClip, map);
    Relocate(animation->m_pBones, map);
}

/** @ 0x82224A88 | size: 0x50 (was game_4A88_h) */
void RestoreAnimationPointer(const rage::ResourceMap& map, void*& animation) {
    Relocate(animation, map);
    if (animation != nullptr) {
        RestoreAnimation(static_cast<Animation*>(animation), map);
    }
}

/** @ 0x82177478 | size: 0x168 (was game_7478) */
void RestoreAnimationMap(atStringMap* animations, const rage::ResourceMap& map) {
    if (animations->m_ppBuckets == nullptr) {
        return;
    }
    Relocate(animations->m_ppBuckets, map);
    for (int i = 0; i < animations->m_bucketCount; ++i) {
        Relocate(animations->m_ppBuckets[i], map);
        for (atStringMap::Node* node = animations->m_ppBuckets[i]; node != nullptr; node = node->m_pNext) {
            Relocate(node->m_pNext, map);
            Relocate(node->m_pKey, map);
            RestoreAnimationPointer(map, node->m_pValue);
        }
    }
}

/** @ 0x82224E48 | size: 0xF4 (was game_4E48) */
void RestoreCrowdSlots(const rage::ResourceMap& map, CrowdSlotList*& list) {
    Relocate(list, map);
    if (list == nullptr) {
        return;
    }
    Relocate(list->m_pFirst, map);
    Relocate(list->m_pLast, map);
    for (CrowdSlot* slot = list->m_pFirst; slot != nullptr; slot = slot->m_pNext) {
        Relocate(slot->m_pNext, map);
    }
}

}  // namespace

/** pongDrawable::pongDrawable @ 0x82224AD8 | size: 0x36C (was crAnimDofFloat_4AD8) */
pongDrawable::pongDrawable(const rage::ResourceMap& map)
    : rmcDrawable(map), m_edgeModels(map), m_animations(map) {
    for (grmEdgeModel*& model : m_edgeModels) {
        rage::RelocateObject(model, map);
    }
    Relocate(m_pAnimationMap, map);
    if (m_pAnimationMap != nullptr) {
        RestoreAnimationMap(m_pAnimationMap, map);
    }
    for (Animation*& animation : m_animations) {
        Relocate(animation, map);
    }
    Relocate(m_pBound, map);
    rage::RelocateObject(m_pShirt, map);
    rage::RelocateObject(m_pShorts, map);
    Relocate(m_pHairComb, map);

    for (CrowdSlotList*& list : m_pCrowdSlots) {
        RestoreCrowdSlots(map, list);
        if (list != nullptr) {
            for (CrowdSlot* slot = list->m_pFirst; slot != nullptr; slot = slot->m_pNext) {
                slot->m_randomValue = static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
            }
        }
    }
}
