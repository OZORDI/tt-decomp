/**
 * pong_creature.cpp - pongCreature, the animated body of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of the original file is split by class: pong_mover.cpp,
 * pong_creature_inst.cpp, locomotion_controller.cpp, locomotion_state.cpp,
 * frag_type.cpp and composite_bound.cpp here, src/anim for clip playback and
 * src/rage/animation for frames, skeletons and matrices.
 */

#include "pong_creature.hpp"

#include "anim/pcr_anim_events.hpp"
#include "creature_internal.hpp"
#include "creature_slots.hpp"
#include "frag_type.hpp"
#include "locomotion_state_internal.hpp"
#include "look_at_driver.hpp"
#include "pong_creature_inst.hpp"
#include "pong_mover.hpp"

#include "globals.h"
#include "physics/ph_physics.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/ik_body.hpp"
#include "rage/animation/anim_math.hpp"

#include <cmath>
#include <cstring>
#include <initializer_list>

extern void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C3DA0, 3x3 only

extern void* g_pMatchData;           // @ 0x825EAB2C
extern void* g_pPlayerMgr;           // @ 0x82606430  MatchPlayerTable
extern uint32_t g_grcDevicePtr;      // @ 0x8260637C  guest address
extern uint32_t g_pReplayMgr;        // @ 0x8271A2EC  guest address of the game data block
extern void* lbl_8271A2F0;           // @ 0x8271A2F0
extern void** lbl_826065E4;          // @ 0x826065E4  physics object told about moved instances

namespace rage {
uint32_t ComputeHash(const char* text);  // @ 0x8223A818
}

extern void atSingleton_8620(void* elements);         // @ 0x820C8620  deletes an array from new[]

struct pongPlayerState;  // the pongBlender in m_animBlock

// Not decompiled.
extern void rage_C668(void* drawable, void* matrices, int count);  // @ 0x8225C668  -1 takes the bone count
extern void pongShadowMap_EC70_g(void* drawable, void* shadowMap, uint32_t unk, void* matrices,
                                 uint32_t flags);                 // @ 0x8213EC70
extern void pongBlender_Reset(pongPlayerState* blender);          // @ 0x820CBBC8
extern void pg_AB78_g(CreatureAttachment* attachment, AnimSkeleton* skeleton);  // @ 0x820FAB78

extern AnimFrame* pongBlender_BlendFrame(pongPlayerState* blender, const AnimFrame* frame);  // @ 0x820CC5A8  returns the blended frame
extern void pongCreature_58B8_g(pongCreature* creature, AttachmentState* state, int arg);  // @ 0x820C58B8
void sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");  // @ 0x82566C40 (was pg_6C40_g)  sets an event

/** What a player has besides the parts of its model; not identified. */
struct MatchPlayerProp {
    struct Source {
        uint8_t m_pad00[0x140];               // +0x00
        struct Simulation {
            uint8_t             m_pad00[0x0C];    // +0x00
            AttachmentParticles m_particles;      // +0x0C
        }* m_simulation;                      // +0x140
    };
    struct State {
        Source* m_source;                     // +0x00
    };
    uint8_t m_pad00[0x24];                    // +0x00
    State*  m_state;                          // +0x24
};

namespace {

constexpr uint32_t kDatBaseVtable = 0x820276C4;
constexpr uint32_t kUpdateObjectVtable = 0x82027AC0;
constexpr uint32_t kCreatureVtable = 0x82027AFC;
constexpr uint32_t kCreatureUpdateVtable = 0x82027B08;

constexpr uint32_t kShadowFlags = 0x3F;
constexpr uint32_t kPrimaryShadowFlag = 0x10000;

struct RenderObject {
    uint8_t m_pad000[0x128];  // +0x000
    int32_t m_playerIndex;    // +0x128
};

/** Deletes an object through its virtual destructor and clears the pointer. */
template <typename T>
void DeleteAndClear(T*& object) {
    DeleteObject(object);
    object = nullptr;
}

/** Frees plain memory and clears the pointer. */
template <typename T>
void FreeAndClear(T*& memory) {
    rage_free((void*)memory);
    memory = nullptr;
}

/** Makes the attachment's root follow the creature at once instead of trailing behind. */
void SnapAttachment(CreatureAttachment* attachment) {
    AttachmentState* state = attachment->m_state;
    std::memcpy(state->m_rootMatrix, state->m_source->m_matrix, sizeof(state->m_rootMatrix));
    std::memcpy(state->m_unkF0, state->m_rootMatrix[3], sizeof(state->m_unkF0));
}

}  // namespace

// ---------------------------------------------------------------------------
// Destruction
// ---------------------------------------------------------------------------

/** pongCreature::Destruct @ 0x820C53E8 | size: 0x270 (the destructor body) */
void pongCreature::Destruct() {
    SetVtable(this, kCreatureVtable);
    SetVtable(&m_update, kCreatureUpdateVtable);

    DeleteAndClear(m_instance);
    DeleteAndClear(m_mover);
    DeleteAndClear(m_animObserver);
    DeleteAndClear(m_hairData);
    DeleteAndClear(m_animBlock);

    if (m_ikSolvers) {
        if (m_ikSolvers->m_elements.m_elements) {
            atSingleton_8620(m_ikSolvers->m_elements.m_elements);
        }
        rage_free(m_ikSolvers);
    }
    m_ikSolvers = nullptr;

    DeleteAndClear(m_ikBody);
    if (m_skeleton) {
        AnimSkeleton_Delete(m_skeleton);
    }
    m_skeleton = nullptr;

    if (m_headBone) {
        rage_free(const_cast<char*>(m_headBone->m_name));
        rage_free(m_headBone);
    }
    m_headBone = nullptr;

    for (float (*matrices)[16] : m_skinMatrices) {
        rage_free(matrices);
    }
    FreeAndClear(m_unkFC);
    delete m_lookAtController;
    m_lookAtController = nullptr;
    delete m_lookAtDriver;
    m_lookAtDriver = nullptr;
    FreeAndClear(m_unk100);
    DeleteAndClear(m_type);

    if (m_unk166) {
        rage_free(m_unk160);
    }

    SetVtable(&m_update, kUpdateObjectVtable);
    phDemoObject_Destruct(&m_update);
    SetVtable(this, kDatBaseVtable);
}

/**
 * pongCreature::ScalarDeletingDtor @ 0x820C5398 | size: 0x50 [vtable slot 0]
 *
 * The second vtable reaches it through a thunk at 0x820C8618, which only
 * steps back from m_update to the start of the creature.
 */
void pongCreature::ScalarDeletingDtor(int flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
}

// ---------------------------------------------------------------------------
// phUpdateObject methods. The original receives the address of m_update.
// ---------------------------------------------------------------------------

/** pongCreature::UpdateAtOrigin @ 0x820C6358 | size: 0x1C [slot 0]. Calls slot 6 with the identity matrix. */
void pongCreature::UpdateAtOrigin(int arg) {
    void** vtable = *(void***)&m_update;
    ((void (*)(void*, const float*, int))vtable[6])(&m_update, g_identityMatrixRef, arg);
}

/**
 * pongCreature::StoreSkinMatrices @ 0x820C67C0 | size: 0x80 [slot 1]
 *
 * Stores the pose for the renderer, as skinning matrices when the model has
 * vertex weights and as plain bone matrices otherwise.
 */
void pongCreature::StoreSkinMatrices() {
    float (*matrices)[16] = m_skinMatrices[g_phFrameIndex];
    if (!matrices) {
        return;
    }

    const CreatureModel* model = m_type->m_drawable->m_lods[0]->m_models[0];
    if (model->m_isSkinned & 1) {
        AnimSkeleton_GetSkinMatrices(m_skeleton, matrices);
    } else {
        std::memcpy(matrices, m_skeleton->m_boneMatrices, m_skeleton->m_data->m_boneCount * sizeof(matrices[0]));
    }
}

/** pongCreature::DrawShadow @ 0x820C60C8 | size: 0xB4 [slot 5] */
void pongCreature::DrawShadow(bool useThirdLod) {
    float (*matrices)[16] = m_skinMatrices[g_phFrameCounter];
    CreatureDrawable* drawable = m_type->m_drawable;
    CreatureLod* lod = useThirdLod ? drawable->m_lods[2] : drawable->m_lods[0];
    if (!lod) {
        return;
    }
    rage_C668(drawable, matrices, -1);
    pongShadowMap_EC70_g(lod, g_phShadowAtlasSlot, drawable->m_unk04, matrices,
                         (useThirdLod ? 0 : kPrimaryShadowFlag) | kShadowFlags);
}

/**
 * pongCreature::Reset @ 0x820C6840 | size: 0x160 [slot 3]
 *
 * Clears what the creature looks at, the physics state and the blenders, then
 * puts the creature back at its rest position.
 */
void pongCreature::Reset(void* world, void* scene) {
    if (m_hasLookAt) {
        m_lookAtDriver->Reset();
        m_lookAtDriver->Start(false);
        m_lookAtController->Reset();
    }

    phUpdateObject_Reset(&m_update, world, scene);

    m_skeleton->m_rootTransform = m_instance->m_matrix;
    AnimSkeleton_ResetLocalMatrices(m_skeleton);
    pongBlender_Reset(static_cast<pongPlayerState*>(m_animBlock));

    m_mover->Reset(m_playerIndex == ((const RenderObject*)g_pMatchData)->m_playerIndex);

    ((CreatureSlots*)g_pGameData)->m_creatureMatrix[m_playerIndex] = m_instance->m_matrix;
    m_unkC4 = 0;
    m_unkC5 = 0;
    m_unkE6 = 0;
    m_unkE7 = 0;
}

// ---------------------------------------------------------------------------
// Placement
// ---------------------------------------------------------------------------

/** pongCreature_7CE8_g @ 0x820C7CE8 | size: 0xCC */
void pongCreature_7CE8_g(pongCreature* creature, const char* caller, const float* matrix,
                         bool resetSimulated, bool immediate, bool skipInstance) {
    nop_8240E6D0("Function calling Teleport is %s (player %d)%s", caller, creature->m_playerIndex,
                 immediate ? " (IMMEDIATELY)" : "(deferred)");

    if (immediate) {
        pongCreature_Teleport(creature, matrix, resetSimulated, true, false);
        return;
    }
    PendingTeleport& pending = creature->m_pendingTeleport;
    creature->m_hasPendingTeleport = 1;
    std::memcpy(pending.m_matrix, matrix, sizeof(pending.m_matrix));
    pending.m_resetSimulated = resetSimulated;
    pending.m_skipInstance = skipInstance;
    pending.m_wait = skipInstance;
}

/**
 * pongCreature_Teleport @ 0x820C7A28 | size: 0x24C
 *
 * Attachments that are simulated are moved along on request; the objects
 * registered with the player and the renderer are told that the jump was not
 * a movement.
 */
void pongCreature_Teleport(pongCreature* creature, const float* matrix, bool resetSimulated,
                           bool notify, bool skipInstance) {
    nop_8240E6D0("pongCreature::Teleport() - teleporting player[%d] to [%f,%f,%f]", creature->m_playerIndex,
                 (double)matrix[12], (double)matrix[13], (double)matrix[14]);

    CreatureAttachment* attachmentA = creature->m_type->m_drawable->m_attachmentA;
    CreatureAttachment* attachmentB = creature->m_type->m_drawable->m_attachmentB;
    const bool hasAttachment = attachmentA || attachmentB;

    if (resetSimulated && hasAttachment && notify) {
        creature->UpdatePose();
    }
    if (!skipInstance) {
        pongCreature_8FA8_g(creature->m_instance, matrix);
    }
    if (resetSimulated && hasAttachment) {
        if (attachmentA) {
            SnapAttachment(attachmentA);
        }
        if (attachmentB) {
            SnapAttachment(attachmentB);
        }
        if (attachmentA) {
            pg_AB78_g(attachmentA, creature->m_skeleton);
        }
        if (attachmentB) {
            pg_AB78_g(attachmentB, creature->m_skeleton);
        }
    }

    MatchPlayer* player = ((const MatchPlayerTable*)g_pPlayerMgr)->GetPlayer(creature->m_playerIndex);
    for (int i = 0; i < player->m_partCount; i++) {
        player->m_parts[i]->m_wasTeleported = 1;
    }
    if (player->m_unk181C) {
        player->m_unk181C->m_wasTeleported = 1;
    }

    // One flag per frame in flight, in the block at 0x8260637C.
    uint8_t* frameFlags = (uint8_t*)(uintptr_t)g_grcDevicePtr + 0x91;
    frameFlags[g_phFrameIndex] = 1;
}

/** pongCreature_8FA8_g @ 0x820C8FA8 | size: 0xE8 */
void pongCreature_8FA8_g(pongCreatureInst* instance, const float* matrix) {
    std::memcpy(instance->m_matrix, matrix, sizeof(instance->m_matrix));
    AnimSkeleton_CalcBoneMatrices(instance->m_creature->m_skeleton);
    ((void (*)(void*, const float*))instance->m_vtable[3])(instance, matrix);
    pongCreature_6B68_g(instance->m_creature);
    CallSlot(instance, 47);

    if (instance->m_levelIndex != 0xFFFF) {
        void** vtable = *(void***)lbl_826065E4;
        ((void (*)(void*, uint32_t))vtable[11])(lbl_826065E4, instance->m_levelIndex);
    }
}

CreatureAnimationRequest g_creatureAnimationRequests[2] = {     // built @ 0x8257D354
    {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}, nullptr, 0.0f, {}},
    {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}, nullptr, 0.0f, {}},
};

/**
 * phBoundTaperedCapsule_9E78_p45 @ 0x82339E78 | size: 0xD8
 *
 * Rotates all points about the origin, along with where they were in the last
 * step, so that the turn does not give them any speed. The project's name for
 * it is wrong.
 */
static void RotateParticles(AttachmentParticles& particles, const phMat44& rotation) {
    const auto rotate = [&rotation](float* point) {
        const float x = point[0];
        const float y = point[1];
        const float z = point[2];
        const auto& row = rotation.row;
        point[0] = x * row[0].x + y * row[1].x + z * row[2].x;
        point[1] = x * row[0].y + y * row[1].y + z * row[2].y;
        point[2] = x * row[0].z + y * row[1].z + z * row[2].z;
        point[3] = point[0];    // left over from the vector code
    };
    for (int i = 0; i < particles.m_count; ++i) {
        rotate(particles.m_positions[i]);
        rotate(particles.m_previousPositions[i]);
    }
}

/** pongCreature_SetRotation @ 0x820C7F58 | size: 0x1E0 (was game_7F58) */
void pongCreature_SetRotation(pongCreature* creature, const float* axis, float angle, float change) {
    phMat44 matrix;
    std::memcpy(&matrix, creature->m_instance->m_matrix, sizeof(matrix));
    Matrix_FromAxisAngle(&matrix, axis, angle);
    pongCreature_8FA8_g(creature->m_instance, &matrix.row[0].x);

    phMat44 turn;
    Matrix_FromAxisAngle(&turn, axis, change);

    const CreatureDrawable* const drawable = creature->m_type->m_drawable;
    for (CreatureAttachment* attachment : {drawable->m_attachmentA, drawable->m_attachmentB}) {
        if (attachment) {
            AttachmentState* const state = attachment->m_state;
            RotateParticles(state->m_particles, turn);
            std::memcpy(state->m_rootMatrix, &matrix, sizeof(state->m_rootMatrix));
            std::memcpy(state->m_unkF0, &matrix.row[3], sizeof(state->m_unkF0));
        }
    }

    const MatchPlayer* const player =
        ((const MatchPlayerTable*)g_pPlayerMgr)->GetPlayer(creature->m_playerIndex);
    if (player->m_unk1800) {
        RotateParticles(player->m_unk1800->m_state->m_source->m_simulation->m_particles, turn);
    }
}

/** The words of an AnimFrame as they are laid out in the game data block. */
struct RecordedFrame {
    uint32_t m_unk00[2];   // +0x00
    uint32_t m_dofs;       // +0x08  address of an array of AnimDof addresses
    uint16_t m_dofCount;   // +0x0C
};

/** What a replay records of a creature besides its pose. */
struct RecordedCreature {
    float m_unk00[4];      // +0x00
    float m_position[4];   // +0x10
    float m_unk20;         // +0x20
};

static const RecordedCreature* GetRecordedCreature(int32_t playerIndex) {
    const uint32_t recordings = g_pReplayMgr + 0x1BC40;
    return reinterpret_cast<const RecordedCreature*>(
        static_cast<uintptr_t>(recordings + (playerIndex != 0 ? 0xA900 : 0)));
}

/** The teleport has been carried out. */
static void ClearPendingTeleport(pongCreature* creature) {
    creature->m_hasPendingTeleport = 0;
    PendingTeleport& pending = creature->m_pendingTeleport;
    for (int i = 0; i < 16; ++i) {
        const bool isUnused = i == 3 || i == 7 || i == 11;
        if (!isUnused) {
            pending.m_matrix[i] = (i == 0 || i == 5 || i == 10) ? 1.0f : 0.0f;
        }
    }
    pending.m_resetSimulated = 0;
    pending.m_skipInstance = 0;
    pending.m_wait = 0;
}

/** Applies the dofs of a recorded frame to the local pose. */
static void ApplyRecordedFrame(AnimSkeleton* skeleton, const RecordedFrame* frame) {
    const bool rootOnly = (skeleton->m_data->m_flags & AnimSkeletonData::kRootTranslationOnly) != 0;
    const uint32_t* dofs = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(frame->m_dofs));
    for (int i = 0; i < frame->m_dofCount; ++i) {
        AnimDof* dof = reinterpret_cast<AnimDof*>(static_cast<uintptr_t>(dofs[i]));
        if (rootOnly) {
            AnimSkeleton_ApplyDofRootOnly(dof, 0.0f, skeleton);
        } else {
            AnimSkeleton_ApplyDof(dof, 0.0f, skeleton);
        }
    }
}

/** Hands an attachment the new pose and starts its next simulation step. */
static void StartAttachment(pongCreature* creature, CreatureAttachment* attachment) {
    constexpr float kFrameTime = 1.0f / 60.0f;  // @ 0x825CAF0C, writable in the original
    attachment->m_timeStep = kFrameTime;
    attachment->m_skeleton = creature->m_skeleton;
    sysIpcSetEvent(attachment->m_startEvent);
    attachment->m_isRunning = 1;
    pongCreature_58B8_g(creature, attachment->m_state, 0);
}

/** Starts the next simulation step of both attachments. */
static void StartAttachments(pongCreature* creature) {
    CreatureDrawable* drawable = creature->m_type->m_drawable;
    if (drawable->m_attachmentA) {
        StartAttachment(creature, drawable->m_attachmentA);
    }
    if (drawable->m_attachmentB) {
        StartAttachment(creature, drawable->m_attachmentB);
    }
}

/**
 * pongCreature_59C0_g @ 0x820C59C0 | size: 0x358
 *
 * While the blend timer of the player state is between 0 and 1 the recorded
 * pose is blended with the previous one. A waiting teleport is carried out
 * after the pose is set.
 */
void pongCreature_59C0_g(void* creaturePtr) {
    pongCreature* creature = static_cast<pongCreature*>(creaturePtr);
    const uint8_t* gameData = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(g_pReplayMgr));
    const RecordedCreature* recorded = GetRecordedCreature(creature->m_playerIndex);

    pongCreatureInst* instance = creature->m_instance;
    instance->SetSubObjectTransform(instance->m_matrix);
    std::memcpy(&instance->m_matrix[12], recorded->m_position, sizeof(recorded->m_position));
    void** vtable = *(void***)lbl_826065E4;
    ((void (*)(void*, uint32_t))vtable[11])(lbl_826065E4, instance->m_levelIndex);

    const RecordedFrame* frame =
        reinterpret_cast<const RecordedFrame*>(gameData + 0x68C6C + creature->m_playerIndex * 48);
    float blendTimer;
    std::memcpy(&blendTimer, static_cast<const uint8_t*>(creature->m_animBlock) + 0xB0, sizeof(blendTimer));
    if (blendTimer >= 0.0f && blendTimer <= 1.0f) {
        frame = reinterpret_cast<const RecordedFrame*>(pongBlender_BlendFrame(
            static_cast<pongPlayerState*>(creature->m_animBlock), reinterpret_cast<const AnimFrame*>(frame)));
    }
    ApplyRecordedFrame(creature->m_skeleton, frame);
    AnimSkeleton_CalcBoneMatrices(creature->m_skeleton);
    pongCreature_6B68_g(creature);

    static_cast<float*>(lbl_8271A2F0)[creature->m_playerIndex * 4 + 3] = ClampUnit(recorded->m_unk20);

    if (creature->m_hasPendingTeleport) {
        PendingTeleport& pending = creature->m_pendingTeleport;
        if (pending.m_wait) {
            pending.m_wait = 0;
        } else {
            pongCreature_Teleport(creature, pending.m_matrix, pending.m_resetSimulated, false,
                                  pending.m_skipInstance);
            ClearPendingTeleport(creature);
        }
    }

    StartAttachments(creature);
}

/** pongCreature::FinishUpdate @ 0x820C5D18 | size: 0x150 [update slot 7] */
void pongCreature::FinishUpdate() {
    if (!m_instance->m_unk120) {
        return;
    }
    UpdatePose();
    pongCreature_6B68_g(this);
    if (m_hasPendingTeleport) {
        pongCreature_Teleport(this, m_pendingTeleport.m_matrix, m_pendingTeleport.m_resetSimulated, true, false);
        ClearPendingTeleport(this);
        return;  // the attachments have been moved along
    }
    StartAttachments(this);
}

/**
 * pongCreature::ReplayStarting @ 0x820C5780 | size: 0x138
 *
 * The creature faces the middle of the table. The name comes from the string
 * passed to 0x820C7CE8.
 */
void pongCreature::ReplayStarting(bool skipInstance) {
    const RecordedCreature* const recorded = GetRecordedCreature(m_playerIndex);

    alignas(16) float matrix[16];
    std::memcpy(matrix, g_identityMatrixRef, sizeof(matrix));
    if (recorded->m_position[2] < 0.0f) {
        Matrix_RotateYHalfTurn(matrix);
    }
    std::memcpy(&matrix[12], recorded->m_position, sizeof(recorded->m_position));

    float* const view = static_cast<float*>(lbl_8271A2F0) + m_playerIndex * 4;
    view[4] = view[3];
    view[3] = ClampUnit(recorded->m_unk20);

    pongCreature_7CE8_g(this, "pongCreature::ReplayStarting", matrix, true, false, skipInstance);
}

/**
 * pongCreature_6B68_g @ 0x820C6B68 | size: 0x18C
 *
 * Copies the pose into the skeleton that drives the collision shape and
 * refreshes the bound from it.
 */
void pongCreature_6B68_g(pongCreature* creature) {
    if (!creature->m_type || !creature->m_type->m_unk18) {
        return;
    }

    pongCreatureInst* instance = creature->m_instance;
    const AnimSkeleton* source = creature->m_skeleton;
    AnimSkeleton* target = instance->m_cacheEntry->m_skeleton;
    const int boneCount = source->m_data->m_boneCount;

    const fragType* type = instance->GetFragType();
    if (type && type->HasFlagBit2()) {
        for (int i = 0; i < boneCount; i++) {
            std::memcpy(target->m_localBones[i].m_matrix, source->m_localBones[i].m_matrix,
                        sizeof(target->m_localBones[i].m_matrix));
        }
    } else {
        std::memcpy(target->m_boneMatrices, source->m_boneMatrices, boneCount * sizeof(source->m_boneMatrices[0]));
    }

    CallSlot(instance, 47);

    void* bound = instance->m_archetype->m_bound;
    void** vtable = *(void***)bound;
    if (((bool (*)(void*))vtable[2])(bound)) {
        ((void (*)(void*, const float*))vtable[3])(bound, instance->m_matrix);
    }
}

// ---------------------------------------------------------------------------
// Clips of the creature's type
// ---------------------------------------------------------------------------

/** pongCreature::LookupHashValue @ 0x820C79F0 | size: 0x34 */
void pongCreature::LookupHashValue(AnimClip** outClip, const int32_t* index) const {
    const pongAnimationInfo* entry = m_type->m_clips + *index;
    *outClip = entry ? entry->m_clip : nullptr;
}

/** pongCreature::FindIndexByKey @ 0x820C7990 | size: 0x60. Gives -1 for a clip that is not in the table. */
void pongCreature::FindIndexByKey(int32_t* outIndex, const AnimClip* clip) const {
    const pongAnimationInfo* entry = game_2F80(m_type, clip->m_name);
    *outIndex = entry ? (int32_t)(entry - m_type->m_clips) : -1;
}

/** game_2F80 @ 0x820C2F80 | size: 0xBC */
pongAnimationInfo* game_2F80(const pongCreatureType* type, const char* name) {
    if (type->m_bucketCount == 0) {
        return nullptr;
    }
    const uint32_t bucket = rage::ComputeHash(name) % type->m_bucketCount;
    for (const CreatureClipNode* node = type->m_buckets[bucket]; node; node = node->m_next) {
        if (std::strcmp(name, node->m_name) == 0) {
            return node->m_entry;
        }
    }
    return nullptr;
}
