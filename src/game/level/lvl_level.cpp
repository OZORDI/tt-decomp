/**
 * lvl_level.cpp — a level, its parts, and the physics of the top of the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "lvl_level.hpp"

#include <algorithm>

#include "game/camera/pong_camera.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/pong_drawable.hpp"
#include "game/table_dims.hpp"
#include "graphics/fx_lvl_anim.hpp"
#include "graphics/grc_texture.hpp"
#include "lvl_level_mgr.hpp"
#include "physics/ph_archetype.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_material_mgr.hpp"
#include "physics/ph_update_object.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_player.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/sys_param.hpp"

extern void* g_pCamShotMgr;                     // @ 0x8271A318  camShotMgr
extern void* lbl_82606688;                      // @ 0x82606688  an effect; the visible pieces are at +0x10
extern void* g_pAmbientMgr;                     // @ 0x8260668C  the bystanders; the same is at +0x5C
extern void* g_pGlobalClock;                    // @ 0x8271A304  pongTableDims
extern float g_extraNetHeight;                  // @ 0x826064B8
extern void* g_physicsSystem;                   // @ 0x82606568  the current phDemoWorld

extern "C" void rage_free(void* memory);        // @ 0x820C00C0
extern "C" void* CreateSimplePhysicsInstance(void* physics, void* instance);   // @ 0x8227F810
extern void* sgNode_PlaceConstructor(void* node, void* resource);              // @ 0x8212B3B0

sysParam g_forceFloorDrawOption("forcefloordraw");       // @ 0x825CB96C

namespace {

constexpr uint32_t kPieceVtable              = 0x8204F43C;
constexpr uint32_t kPieceRenderableVtable    = 0x8204F4E8;
constexpr uint32_t kLevelVtable              = 0x8204F4FC;
constexpr uint32_t kTableTopVtable           = 0x8204F204;
constexpr uint32_t kTableTopRenderableVtable = 0x8204F2B0;

constexpr float kSecondsPerFrame = 1.0f / 30.0f;        // @ 0x82079BB8  of an animation

/** Releases a reference that an object owns. */
void ReleaseTexture(grcTexture*& texture) {
    if (texture != nullptr) {
        texture->Release();
        texture = nullptr;
    }
}

}  // namespace

// ── lvlLevelPiece ───────────────────────────────────────────────────────────

/** lvlLevelPiece::lvlLevelPiece @ 0x82241B30 | size: 0xCC (was game_1B30) */
lvlLevelPiece::lvlLevelPiece(const rage::ResourceMap& map) :
    sgPhysicalObjectLayout(*this), m_pSkeleton(m_pSkeleton), m_unk84(m_unk84) {
    sgPhysicalObject_PlaceResource(this, map);
    m_base.m_node.m_pVtable = kPieceVtable;
    m_pRenderableVtable     = kPieceRenderableVtable;
    rage::RelocateObject(m_pSkeleton, map);
    rage::Relocate(m_unk84, map);
}

/** lvlLevelPiece::DeletingDestructor @ 0x82241288 | size: 0x80 */
lvlLevelPiece* lvlLevelPiece::DeletingDestructor(uint32_t flags) {
    m_base.m_node.m_pVtable = kPieceVtable;
    m_pRenderableVtable     = kPieceRenderableVtable;
    if (m_pSkeleton != nullptr) {
        AnimSkeleton_Delete(m_pSkeleton);
    }
    sgPhysicalObject_Destruct(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** lvlLevelPiece::Update @ 0x82241308 | size: 0x170 */
void lvlLevelPiece::Update() {
    if (m_pSkeleton == nullptr) {
        return;
    }
    const phDemoObject* const object = phGuestPtr<phDemoObject>(m_pObject);
    const pongDrawable* const drawable = phGuestPtr<pongDrawable>(object->m_pDrawable);
    for (int i = 0; i < drawable->m_animations.GetCount(); ++i) {
        const pongDrawable::Animation& animation = *drawable->m_animations[i];
        const AnimClip* const clip = animation.m_pClip;
        if (clip == nullptr) {
            continue;
        }
        AnimFrame frame;
        AnimFrame_InitFromClip(&frame, clip);
        const float time = clip->m_duration * (animation.m_time / clip->m_duration);
        if (clip->m_flags & AnimClip::kHasMover) {
            AnimClip_SampleWithMotion(clip, time, kSecondsPerFrame, &frame);
        } else {
            AnimClip_Sample(clip, time, &frame, false, true);
        }
        AnimSkeleton_ApplyFrameToBones(&frame, m_pSkeleton, animation.m_boneCount, animation.m_pBones,
                                       animation.m_bIsForRootsOnly);
    }
    AnimSkeleton_CalcBoneMatrices(m_pSkeleton);
    m_lightGroup = gdLevelData::LIGHTS_LEVEL;
}

// ── lvlLevel ────────────────────────────────────────────────────────────────

/** lvlLevel::lvlLevel @ 0x82241C00 | size: 0x288 (was game_1C00) */
lvlLevel::lvlLevel(const rage::ResourceMap& map) :
    sgNodeLayout(*this), m_pieceCount(m_pieceCount), m_pPieces(m_pPieces), m_pEnvironmentMap(m_pEnvironmentMap),
    m_pEnvironmentMap2(m_pEnvironmentMap2), m_pGroundMap(m_pGroundMap), m_pFloorShadows(m_pFloorShadows),
    m_pAnimations(m_pAnimations), m_isActive(m_isActive), m_edgeModels(map) {
    sgNode_PlaceConstructor(this, const_cast<rage::ResourceMap*>(&map));
    m_pVtable = kLevelVtable;
    g_pGrcTextureFactory->PlaceTexture(map, &m_pEnvironmentMap, 1);
    g_pGrcTextureFactory->PlaceTexture(map, &m_pEnvironmentMap2, 1);
    g_pGrcTextureFactory->PlaceTexture(map, &m_pGroundMap, 1);
    g_pGrcTextureFactory->PlaceTexture(map, &m_pFloorShadows, 1);
    static_cast<lvlLevelMgr*>(g_pLevelMgr)->SetTextures(*this);

    rage::Relocate(m_pPieces, map);
    for (int i = 0; i < m_pieceCount; ++i) {
        rage::RelocateObject(m_pPieces[i], map);
    }
    rage::RelocateObject(m_pAnimations, map);
    for (int i = m_edgeModels.GetCount() - 1; i >= 0; --i) {
        rage::Relocate(m_edgeModels[i], map);
    }
}

/** lvlLevel::DeletingDestructor @ 0x82241478 | size: 0x50 */
lvlLevel* lvlLevel::DeletingDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** lvlLevel::Destruct @ 0x822414C8 | size: 0x148 (was rage_14C8) */
void lvlLevel::Destruct() {
    m_pVtable = kLevelVtable;
    if (m_pPieces != nullptr) {
        for (int i = 0; i < m_pieceCount; ++i) {
            // The piece deletes the object again.
            if (void* const object = phGuestPtr(m_pPieces[i]->m_pObject)) {
                phGuestVCall<2, void, uint32_t>(object, 1);
            }
            if (m_pPieces[i] != nullptr) {
                phGuestVCall<0, void, uint32_t>(m_pPieces[i], 1);
            }
        }
    }
    ReleaseTexture(m_pEnvironmentMap);
    ReleaseTexture(m_pEnvironmentMap2);
    ReleaseTexture(m_pGroundMap);
    ReleaseTexture(m_pFloorShadows);
    delete m_pAnimations;
    m_pAnimations = nullptr;
    m_edgeModels.~atArray();
    sgNode_ScalarDtor(this, 0);
}

template <int Slot>
void lvlLevel::CallPieces() {
    for (int i = 0; i < m_pieceCount; ++i) {
        if (m_pPieces[i] != nullptr) {
            phGuestVCall<Slot>(m_pPieces[i]);
        }
    }
}

/** lvlLevel::Initialize @ 0x82241610 | size: 0x68 */
void lvlLevel::Initialize() {
    CallPieces<23>();
}

/** lvlLevel::Terminate @ 0x82241678 | size: 0x68 */
void lvlLevel::Terminate() {
    CallPieces<24>();
}

/** lvlLevel::Reset @ 0x822416E0 | size: 0x90 */
void lvlLevel::Reset() {
    if (!g_noLevelDrawOption.IsSet()) {
        CallPieces<25>();
    }
}

/** lvlLevel::Restart @ 0x82241770 | size: 0x68 */
void lvlLevel::Restart() {
    CallPieces<26>();
}

/** lvlLevel::Update @ 0x822417D8 | size: 0x78 */
void lvlLevel::Update() {
    if (m_isActive) {
        CallPieces<27>();
    }
}

/** lvlLevel::Draw @ 0x82241850 | size: 0x170 */
void lvlLevel::Draw() {
    const auto draw = [this](int piece) {
        if (m_pPieces[piece] != nullptr) {
            phGuestVCall<29>(m_pPieces[piece]);
        }
    };
    if (!m_isActive) {
        if (g_forceFloorDrawOption.IsSet()) {
            draw(PIECE_0);
            if (m_pieceCount >= 8) {    // the original does not ask for 10
                draw(PIECE_8);
                draw(PIECE_9);
            }
        }
        return;
    }
    for (int i = std::min<int>(m_pieceCount - 1, LAST_DRAWN_PIECE); i >= 0; --i) {
        draw(i);
    }
    if (m_pieceCount > PIECE_11 && m_pPieces[PIECE_11] != nullptr) {
        phGuestVCall<1>(&m_pPieces[PIECE_11]->m_pRenderableVtable);
    }
}

void lvlLevel::AddPiecesToLevel() {
    for (int i = 0; i < m_pieceCount; ++i) {
        if (m_pPieces[i] != nullptr) {
            sgPhysicalObject_AddToLevel(m_pPieces[i]);
        }
    }
}

/** lvlLevel::RemoveFromLevel @ 0x822419C0 | size: 0x68 (was game_19C0) */
void lvlLevel::RemoveFromLevel() {
    if (!m_isActive) {
        return;
    }
    for (int i = 0; i < m_pieceCount; ++i) {
        if (m_pPieces[i] != nullptr) {
            sgPhysicalObject_RemoveFromLevel(m_pPieces[i]);
        }
    }
}

void lvlLevel::SetActive(bool isActive) {
    if (m_isActive == isActive) {
        return;
    }
    m_isActive = isActive;
    for (int i = 0; i < m_pieceCount; ++i) {
        if (m_pPieces[i] == nullptr) {
            continue;
        }
        if (m_isActive) {
            sgPhysicalObject_AddToLevel(m_pPieces[i]);
        } else {
            sgPhysicalObject_RemoveFromLevel(m_pPieces[i]);
        }
    }
}

/** lvlLevel::UpdateVisiblePieces @ 0x82241A28 | size: 0x108 (was lvlLevelMgr_1A28_fw) */
void lvlLevel::UpdateVisiblePieces(const gdLevelData& data, bool checksCinematic) {
    uint32_t visiblePieces = 0;
    for (int i = 0; i < m_pieceCount; ++i) {
        const auto* const shots = static_cast<const camShotMgr*>(g_pCamShotMgr);
        const auto* const shot = static_cast<const camShot*>(shots->m_pStates[shots->m_shotIndex + 1]);
        const int view = shot->m_pDefinition->m_viewIndex;
        const gdLevelPieceData* const piece = data.m_ppPieces[i];
        if (piece->IsVisible(view, i, true, checksCinematic)) {
            visiblePieces |= 1u << i;
        }
        if (m_pPieces[i] != nullptr) {
            phGuestVCall<35, void, bool>(m_pPieces[i], piece->IsVisible(view, i, true, checksCinematic));
        }
    }
    FieldAt<uint32_t>(lbl_82606688, 0x10)  = visiblePieces;
    FieldAt<uint32_t>(g_pAmbientMgr, 0x5C) = visiblePieces;
}

// ── lvlTableTop ─────────────────────────────────────────────────────────────

lvlTableTop* lvlTableTop::Create() {
    auto* const top = static_cast<lvlTableTop*>(::operator new(sizeof(lvlTableTop)));
    if (top != nullptr) {
        sgPhysicalObject_Construct(top);
        top->m_base.m_node.m_pVtable = kTableTopVtable;
        top->m_pRenderableVtable     = kTableTopRenderableVtable;
    }
    return top;
}

/** lvlTableTop::DeletingDestructor @ 0x8223FB20 | size: 0x50 */
lvlTableTop* lvlTableTop::DeletingDestructor(uint32_t flags) {
    sgPhysicalObject_Destruct(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** lvlTableTop::IsVisible @ 0x8223FB18 | size: 0x8 */
bool lvlTableTop::IsVisible() const {
    return m_isVisible;
}

/** lvlTableTop::CreateFixedObject @ 0x82241E88 | size: 0x40 */
void lvlTableTop::CreateFixedObject() {
    m_pObject = AddressOf(CreateSimplePhysicsInstance(g_physicsSystem, phGuestPtr(m_pInstance)));
}

/**
 * lvlTableTop::PublishTableSize @ 0x82241EC8 | size: 0x138 (was lvlLevelMgr_1EC8_wrh)
 *
 * The first part of a composite bound is the board, and the rest of it is the
 * net. Without a composite the net gets the height of a real one.
 */
void lvlTableTop::PublishTableSize() const {
    constexpr float kNetHeight = 0.15f;                 // @ 0x825C89EC

    auto* const archetype = phGuestPtr<rage::phArchetype>(FieldAt<uint32_t>(phGuestPtr(m_pInstance), 0x04));
    auto* const bound = phGuestPtr<phBoundLayout>(archetype->m_pBound);
    archetype->m_typeFlags    = 4;
    archetype->m_includeFlags = 2;

    auto* board = bound;
    if (bound->m_type == PH_BOUND_COMPOSITE) {
        const auto* const composite = static_cast<const phBoundCompositeLayout*>(bound);
        board = phGuestPtr<phBoundLayout>(*phGuestPtr<uint32_t>(composite->m_pChildren));
    }
    const auto* const material = phGuestVCall<11, const phMaterialLayout*>(board);
    const phVec4 size = board->m_boxMax - board->m_boxMin;
    const float netHeight = board != bound ? bound->m_boxMax.y - bound->m_boxMin.y - size.y : kNetHeight;

    auto& table = *static_cast<pongTableDims*>(g_pGlobalClock);
    table.m_friction = material->m_friction;
    g_extraNetHeight = netHeight;
    table.m_extentX  = size.x;
    table.m_surfaceY = bound->m_boxMax.y - netHeight;
    table.m_extentZ  = size.z;
}
