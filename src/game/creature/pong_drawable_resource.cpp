/**
 * pong_drawable_resource.cpp - finishes a drawable that was loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "creature_internal.hpp"
#include "game/random_order.hpp"
#include "pong_creature.hpp"
#include "rage/data/resource_map.hpp"

using rage::Relocate;

/** The resource constructor of rage::rmcDrawable. @ 0x8225CAC0 */
extern void rmcDrawable_Restore(void* drawable, const rage::ResourceMap& map);
/** Restores the packets of a rage::grmEdgeModel. @ 0x82378118 */
extern void grmEdgeModel_RestorePackets(const rage::ResourceMap& map, void*& packets, int count);
/** TODO: not decompiled. The resource constructor of a cloth. @ 0x820F9DC0 */
extern void fxCloth_Restore(CreatureAttachment* cloth, const rage::ResourceMap& map);

namespace {

constexpr uint32_t kDrawableVtable = 0x8204DD9C;
constexpr uint32_t kEdgeModelVtable = 0x8206A070;
constexpr float    kRandomScale = 3.57627869e-07f;    // @ 0x82079FA0  3 / 2^23

/** @ 0x82228AF0 | size: 0xE4 (was gameLoop_8AF0_p46) */
void RestoreClip(DrawableClip* clip, const rage::ResourceMap& map) {
    Relocate(clip->m_unk10, map);
    rage::RelocateObject(clip->m_clip, map);
    Relocate(clip->m_unk08, map);
}

/** @ 0x82224A88 | size: 0x50 (was game_4A88_h) */
void RestoreClipPointer(const rage::ResourceMap& map, DrawableClip*& clip) {
    Relocate(clip, map);
    if (clip != nullptr) {
        RestoreClip(clip, map);
    }
}

/** @ 0x82177478 | size: 0x168 (was game_7478) */
void RestoreClipMap(DrawableClipMap* clips, const rage::ResourceMap& map) {
    if (clips->m_buckets == nullptr) {
        return;
    }
    rage::RelocateHashMap(clips->m_buckets, clips->m_bucketCount, map, [&map](DrawableClipMap::Node* node) {
        Relocate(node->m_name, map);
        RestoreClipPointer(map, node->m_value);
    });
}

/** @ 0x82224E48 | size: 0xF4 (was game_4E48) */
void RestoreList(const rage::ResourceMap& map, DrawableList*& list) {
    Relocate(list, map);
    if (list == nullptr) {
        return;
    }
    Relocate(list->m_first, map);
    Relocate(list->m_last, map);
    for (DrawableList::Node* node = list->m_first; node != nullptr; node = node->m_next) {
        Relocate(node->m_next, map);
    }
}

void RestoreCloth(CreatureAttachment*& cloth, const rage::ResourceMap& map) {
    Relocate(cloth, map);
    if (cloth != nullptr) {
        fxCloth_Restore(cloth, map);
    }
}

}  // namespace

/** pongDrawable(map) @ 0x82224AD8 | size: 0x36C (was crAnimDofFloat_4AD8) */
void pongDrawable_Restore(void* object, const rage::ResourceMap& map) {
    CreatureDrawable* const drawable = static_cast<CreatureDrawable*>(object);
    rmcDrawable_Restore(drawable, map);
    drawable->m_vtable = kDrawableVtable;

    Relocate(drawable->m_edgeModels, map);
    Relocate(drawable->m_unkCC, map);
    for (int i = 0; i < drawable->m_edgeModelCount; ++i) {
        DrawableEdgeModel*& model = drawable->m_edgeModels[i];
        Relocate(model, map);
        if (model != nullptr) {
            model->m_vtable = kEdgeModelVtable;
            grmEdgeModel_RestorePackets(map, model->m_packets, model->m_packetCount);
        }
    }
    Relocate(drawable->m_clips, map);
    if (drawable->m_clips != nullptr) {
        RestoreClipMap(drawable->m_clips, map);
    }
    for (int i = 0; i < drawable->m_unkD0; ++i) {
        Relocate(drawable->m_unkCC[i], map);
    }
    Relocate(drawable->m_unkD4, map);
    RestoreCloth(drawable->m_attachmentA, map);
    RestoreCloth(drawable->m_attachmentB, map);
    Relocate(drawable->m_unkE4, map);

    for (DrawableList*& list : drawable->m_lists) {
        RestoreList(map, list);
        if (list != nullptr) {
            for (DrawableList::Node* node = list->m_first; node != nullptr; node = node->m_next) {
                node->m_unk04 = static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
            }
        }
    }
}
