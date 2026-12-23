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
#include "game/data/gd_game_data.hpp"
#include "frag_type.hpp"
#include "fx_cloth.hpp"
#include "fx_hair.hpp"
#include "locomotion_state_internal.hpp"
#include "look_at_driver.hpp"
#include "pong_creature_inst.hpp"
#include "pong_hair_data.hpp"
#include "pong_mover.hpp"

#include "game/player/pong_player_internal.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/pong_graphics_manager.hpp"
#include "game/pong_level_view.hpp"
#include "game/pong_motion_blur.hpp"
#include "game/pong_reflections.hpp"
#include "globals.h"
#include "physics/ph_physics.hpp"
#include "rage/animation/anim_frame.hpp"
#include "game/pong_drawable.hpp"
#include "rage/animation/ik_solver.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/time_manager.hpp"

#include <cmath>
#include <cstring>
#include <initializer_list>

extern void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C3DA0, 3x3 only

extern void* g_pMatchData;           // @ 0x825EAB2C
extern void* g_pPlayerMgr;           // @ 0x82606430  MatchPlayerTable
extern void* g_pDrawBucketManager;   // @ 0x826064F4  the pongDrawBucketManager
extern uint32_t g_pReplayMgr;        // @ 0x8271A2EC  guest address of the game data block
extern uint32_t g_gameBallStatePtr;  // @ 0x8271A2F4  guest address of a pointer to the ball
extern void* g_phSimulatorPtr;       // @ 0x825F5BD0
extern void** g_pPhLevel;            // @ 0x826065E4  physics object told about moved instances

namespace rage {
uint32_t ComputeHash(const char* text);  // @ 0x8223A818
}

extern void atSingleton_8620(void* elements);         // @ 0x820C8620  deletes an array from new[]

struct pongPlayerState;  // the pongBlender in m_animBlock

// Not decompiled.
extern void pongBlender_Reset(pongPlayerState* blender);          // @ 0x820CBBC8

extern AnimFrame* pongBlender_BlendFrame(pongPlayerState* blender, const AnimFrame* frame);  // @ 0x820CC5A8  returns the blended frame
void sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");  // @ 0x82566C40 (was pg_6C40_g)  sets an event

namespace {

constexpr uint32_t kDatBaseVtable = 0x820276C4;
constexpr uint32_t kUpdateObjectVtable = 0x82027AC0;
constexpr uint32_t kCreatureVtable = 0x82027AFC;
constexpr uint32_t kCreatureUpdateVtable = 0x82027B08;

constexpr uint32_t kShadowFlags = 0x3F;
constexpr uint32_t kPrimaryShadowFlag = 0x10000;

// Buckets of the shaders.
constexpr int kFirstBucket = 4;     // of those that a creature uses
constexpr int kSortedBucket = 5;
constexpr int kFirstHairBucket = 6;
constexpr int kLastHairBucket = 10;
constexpr int kLastBucketWithoutHairVars = 7;

constexpr int kReflectionLod = 2;

/** The byte +0x240 of g_pShell selects one, as in pongGetCurrentLevelIndex. @ 0x825C9F80 */
const FXLConstant kSilhouetteColors[2] = {{1.0f, 1.0f, 1.0f, 1.0f}, {0.1f, 0.1f, 0.1f, 1.0f}};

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

/** Makes a cloth follow the creature at once instead of trailing behind. */
void SnapCloth(fxCloth* cloth) {
    cloth->m_simulation->SetMatrix(cloth->m_simulation->m_instance->m_matrix);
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
        if (m_ikSolvers->m_elements.begin()) {
            atSingleton_8620(m_ikSolvers->m_elements.begin());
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
    ((void (*)(void*, const float*, int))vtable[6])(&m_update, g_identityMatrix, arg);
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

    const grmModel* model = (*m_type->m_drawable->m_lodGroup.m_pLods[0])[0];
    if (model->m_flags & grmModel::kMeshIsSkinned) {
        AnimSkeleton_GetSkinMatrices(m_skeleton, matrices);
    } else {
        std::memcpy(matrices, m_skeleton->m_boneMatrices, m_skeleton->m_data->m_boneCount * sizeof(matrices[0]));
    }
}

/** pongCreature::DrawShadow @ 0x820C60C8 | size: 0xB4 [slot 5] */
void pongCreature::DrawShadow(bool useThirdLod) {
    float (*matrices)[16] = m_skinMatrices[g_phFrameCounter];
    pongDrawable* drawable = m_type->m_drawable;
    rmcLod* lod = drawable->m_lodGroup.m_pLods[useThirdLod ? 2 : 0];
    if (!lod) {
        return;
    }
    drawable->SetBoneMatrices(reinterpret_cast<const rage::cmMatrix34*>(matrices), -1);
    pongGraphicsManager::DrawModels(
        *lod, *static_cast<grmShader*>(g_phShadowAtlasSlot),
        *drawable->m_pShaders, reinterpret_cast<const rage::cmMatrix34*>(matrices),
        (useThirdLod ? 0 : kPrimaryShadowFlag) | kShadowFlags);
}

/**
 * pongCreature::Draw @ 0x820C6378 | size: 0x448 [slot 6]
 *
 * Draws the parts of the model whose shaders are in a bucket. The first bucket
 * also hands the creature to the motion blur, and at its end the pose becomes
 * the one that was drawn last. The matrix is not used.
 */
void pongCreature::Draw(const float*, int bucket) {
    const pongReflections& reflections = *static_cast<const pongReflections*>(g_animState);
    const bool isFirst = bucket == kFirstBucket && !reflections.m_bIsDrawing;
    const auto* matrices = reinterpret_cast<const rage::cmMatrix34*>(m_skinMatrices[g_phFrameCounter]);
    pongDrawable* const drawable = m_type->m_drawable;
    if (!drawable) {
        return;
    }
    drawable->SetBoneMatrices(matrices, -1);

    auto* const player = reinterpret_cast<pongPlayer*>(
        static_cast<const MatchPlayerTable*>(g_pPlayerMgr)->GetPlayer(m_playerIndex));
    if (isFirst) {
        uint8_t& isPoseNew = player->m_isPoseNew[g_phFrameCounter];
        const float (*last)[16] = m_skinMatrices[isPoseNew ? g_phFrameCounter : kLastDrawnMatrices];
        g_pMotionBlur->AddCharacter(drawable, matrices, reinterpret_cast<const rage::cmMatrix34*>(last),
                                    m_skeleton->m_boneCount);
        isPoseNew = 0;
        m_unkE8 = 1;
    }

    pongLevel_SetAmbientCube(pongPlayer_IsOnFarSide(player));
    g_grmMatrixCacheEnabled = true;
    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);

    const int32_t oldVariant = g_grmForcedVariant;
    if (m_drawsSilhouette) {
        grcLightGroup lights;
        lights.m_ambient = kSilhouetteColors[static_cast<const uint8_t*>(g_pShell)[0x240] != 0];
        grcState_SetLightingGroup(lights);
        g_grmForcedVariant = g_silhouetteVariant;
    }
    // The original asks five times, always for the same level, and does not use the answers.
    for (int i = 0; i < 5; ++i) {
        drawable->GetBucketMask(0);
    }

    if (bucket >= kFirstHairBucket && bucket <= kLastHairBucket) {
        if (!m_drawsSilhouette) {
            if (bucket > kLastBucketWithoutHairVars) {
                m_hairData->SetShaderVars(*drawable->m_pShaders);
            }
            m_hairData->Draw(*drawable, *matrices, bucket, 0);
        }
    } else {
        if (bucket > kLastBucketWithoutHairVars) {
            m_hairData->SetShaderVars(*drawable->m_pShaders);
        }
        DrawBody(*drawable, *matrices, bucket);
    }

    if (m_drawsSilhouette) {
        g_grmForcedVariant = oldVariant;
    }
    if (isFirst && m_type->m_drawable) {
        for (int i = 0; i < m_skeleton->m_boneCount; ++i) {
            std::memcpy(m_skinMatrices[kLastDrawnMatrices][i], matrices + i, sizeof(m_skinMatrices[0][0]));
        }
    }
    g_grmMatrixCacheEnabled = false;
}

/** Inlined in Draw. What is not hair, sorted by effect in one of the buckets. */
void pongCreature::DrawBody(pongDrawable& drawable, const rage::cmMatrix34& matrix, int bucket) const {
    const bool isReflection = static_cast<const pongReflections*>(g_animState)->m_bIsDrawing;
    int lod = m_update.m_lodLevel;
    if (isReflection) {
        if (!drawable.m_lodGroup.m_pLods[kReflectionLod]) {
            return;
        }
        lod = kReflectionLod;
    } else if (lod < 0) {
        return;
    }

    const bool isSorted = bucket == kSortedBucket && !isReflection;
    grmShaderSorter* const oldSorter = grmShaderSorter::s_pActive;
    if (isSorted) {
        grmShaderSorter::s_pActive = static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->m_pSorter;
    }
    drawable.Draw(matrix, bucket, lod, nullptr);
    if (isSorted) {
        cameraViewport& viewport = *static_cast<cameraViewport*>(g_pHudOverlay);
        const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
        viewport.SetWorldMatrix(identity, identity);
        static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->m_pSorter->Draw();
        viewport.SetWorldMatrix(identity, identity);
        grmShaderSorter::s_pActive = oldSorter;
    }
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

    g_pGameData->m_pPlayerMatrices[m_playerIndex] =
        reinterpret_cast<const rage::cmMatrix34*>(m_instance->m_matrix);
    m_unkC4 = 0;
    m_unkC5 = 0;
    m_unkE6 = 0;
    m_unkE7 = 0;
}

// ---------------------------------------------------------------------------
// Placement
// ---------------------------------------------------------------------------

/** pongCreature_RequestTeleport @ 0x820C7CE8 (was pongCreature_7CE8_g) | size: 0xCC */
void pongCreature_RequestTeleport(pongCreature* creature, const char* caller, const float* matrix,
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
 * Cloths are moved along on request; the objects
 * registered with the player and the renderer are told that the jump was not
 * a movement.
 */
void pongCreature_Teleport(pongCreature* creature, const float* matrix, bool resetSimulated,
                           bool notify, bool skipInstance) {
    nop_8240E6D0("pongCreature::Teleport() - teleporting player[%d] to [%f,%f,%f]", creature->m_playerIndex,
                 (double)matrix[12], (double)matrix[13], (double)matrix[14]);

    fxCloth* clothA = creature->m_type->m_drawable->m_pShirt;
    fxCloth* clothB = creature->m_type->m_drawable->m_pShorts;
    const bool hasCloth = clothA || clothB;

    if (resetSimulated && hasCloth && notify) {
        creature->UpdatePose();
    }
    if (!skipInstance) {
        pongCreatureInst_SetMatrix(creature->m_instance, matrix);
    }
    if (resetSimulated && hasCloth) {
        if (clothA) {
            SnapCloth(clothA);
        }
        if (clothB) {
            SnapCloth(clothB);
        }
        if (clothA) {
            clothA->Reset(creature->m_skeleton);
        }
        if (clothB) {
            clothB->Reset(creature->m_skeleton);
        }
    }

    MatchPlayer* player = ((const MatchPlayerTable*)g_pPlayerMgr)->GetPlayer(creature->m_playerIndex);
    for (int i = 0; i < player->m_partCount; i++) {
        player->m_parts[i]->m_wasTeleported = 1;
    }
    if (player->m_unk181C) {
        player->m_unk181C->m_wasTeleported = 1;
    }

    g_pMotionBlur->m_isCut[g_phFrameIndex] = true;
}

/** pongCreatureInst_SetMatrix @ 0x820C8FA8 (was pongCreature_8FA8_g) | size: 0xE8 */
void pongCreatureInst_SetMatrix(pongCreatureInst* instance, const float* matrix) {
    std::memcpy(instance->m_matrix, matrix, sizeof(instance->m_matrix));
    AnimSkeleton_CalcBoneMatrices(instance->m_creature->m_skeleton);
    ((void (*)(void*, const float*))instance->m_vtable[3])(instance, matrix);
    pongCreature_UpdateCollisionPose(instance->m_creature);
    CallSlot(instance, 47);

    if (instance->m_levelIndex != 0xFFFF) {
        void** vtable = *(void***)g_pPhLevel;
        ((void (*)(void*, uint32_t))vtable[11])(g_pPhLevel, instance->m_levelIndex);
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
static void RotatePoints(ClothPoints& points, const phMat44& rotation) {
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
    for (int i = 0; i < points.m_count; ++i) {
        rotate(points.m_positions[i]);
        rotate(points.m_previousPositions[i]);
    }
}

/** pongCreature_SetRotation @ 0x820C7F58 | size: 0x1E0 (was game_7F58) */
void pongCreature_SetRotation(pongCreature* creature, const float* axis, float angle, float change) {
    phMat44 matrix;
    std::memcpy(&matrix, creature->m_instance->m_matrix, sizeof(matrix));
    Matrix_FromAxisAngle(&matrix, axis, angle);
    pongCreatureInst_SetMatrix(creature->m_instance, &matrix.row[0].x);

    phMat44 turn;
    Matrix_FromAxisAngle(&turn, axis, change);

    const pongDrawable* const drawable = creature->m_type->m_drawable;
    for (fxCloth* cloth : {drawable->m_pShirt, drawable->m_pShorts}) {
        if (cloth) {
            ClothSimulation* const simulation = cloth->m_simulation;
            RotatePoints(simulation->m_points, turn);
            simulation->SetMatrix(&matrix.row[0].x);
        }
    }

    const MatchPlayer* const player =
        ((const MatchPlayerTable*)g_pPlayerMgr)->GetPlayer(creature->m_playerIndex);
    if (player->m_hair) {
        RotatePoints(player->m_hair->m_hairs[0]->m_simulation->m_points, turn);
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

/** pongCreature::AddBallToCloth @ 0x820C58B8 | size: 0x108 (was pongCreature_58B8_g). The simulation is not used. */
void pongCreature::AddBallToCloth(ClothSimulation*, int) {
    constexpr uint32_t kHoldsBall = 2;
    const void* const archetype = PointerAt(phGuestPtr<void>(m_update.m_pInstance), 0x04);
    if ((FieldAt<uint32_t>(archetype, 0x14) & kHoldsBall) == 0) {
        return;
    }
    void* const ball = phGuestPtr<void*>(g_gameBallStatePtr)[0];
    m_unk160[0] = ball;
    if (ball == nullptr) {
        return;
    }
    // The original does nothing with the collider that it looks up.
    const auto* const simulator = static_cast<const rage::phSimulator*>(g_phSimulatorPtr);
    const uint16_t levelIndex = FieldAt<uint16_t>(ball, 0x08);
    if (simulator->GetCollider(levelIndex) != nullptr) {
        simulator->GetCollider(levelIndex);
    }
}

/** Hands a cloth the new pose and starts its next simulation step. */
static void StartCloth(pongCreature* creature, fxCloth* cloth) {
    cloth->m_timeStep = g_timeManager.m_realFrameTime;
    cloth->m_skeleton = creature->m_skeleton;
    sysIpcSetEvent(cloth->m_startEvent);
    cloth->m_isRunning = 1;
    creature->AddBallToCloth(cloth->m_simulation, 0);
}

/** Starts the next simulation step of both cloths. */
static void StartCloths(pongCreature* creature) {
    pongDrawable* drawable = creature->m_type->m_drawable;
    if (drawable->m_pShirt) {
        StartCloth(creature, drawable->m_pShirt);
    }
    if (drawable->m_pShorts) {
        StartCloth(creature, drawable->m_pShorts);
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
    void** vtable = *(void***)g_pPhLevel;
    ((void (*)(void*, uint32_t))vtable[11])(g_pPhLevel, instance->m_levelIndex);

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
    pongCreature_UpdateCollisionPose(creature);

    g_pCharEmotionManager->m_players[creature->m_playerIndex].m_sweat = ClampUnit(recorded->m_unk20);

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

    StartCloths(creature);
}

/** pongCreature::FinishUpdate @ 0x820C5D18 | size: 0x150 [update slot 7] */
void pongCreature::FinishUpdate() {
    if (!m_instance->m_unk120) {
        return;
    }
    UpdatePose();
    pongCreature_UpdateCollisionPose(this);
    if (m_hasPendingTeleport) {
        pongCreature_Teleport(this, m_pendingTeleport.m_matrix, m_pendingTeleport.m_resetSimulated, true, false);
        ClearPendingTeleport(this);
        return;  // the cloths have been moved along
    }
    StartCloths(this);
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
    std::memcpy(matrix, g_identityMatrix, sizeof(matrix));
    if (recorded->m_position[2] < 0.0f) {
        Matrix_RotateYHalfTurn(matrix);
    }
    std::memcpy(&matrix[12], recorded->m_position, sizeof(recorded->m_position));

    gdCharEmotionManager::Player& player = g_pCharEmotionManager->m_players[m_playerIndex];
    player.m_sweatBeforeReplay = player.m_sweat;
    player.m_sweat = ClampUnit(recorded->m_unk20);

    pongCreature_RequestTeleport(this, "pongCreature::ReplayStarting", matrix, true, false, skipInstance);
}

/**
 * pongCreature_UpdateCollisionPose @ 0x820C6B68 (was pongCreature_6B68_g) | size: 0x18C
 *
 * Copies the pose into the skeleton that drives the collision shape and
 * refreshes the bound from it.
 */
void pongCreature_UpdateCollisionPose(pongCreature* creature) {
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
    const pongAnimationInfo* entry = pongCreatureType_FindAnimation(m_type, clip->m_name);
    *outIndex = entry ? (int32_t)(entry - m_type->m_clips) : -1;
}

/** pongCreatureType_FindAnimation @ 0x820C2F80 (was game_2F80) | size: 0xBC */
pongAnimationInfo* pongCreatureType_FindAnimation(const pongCreatureType* type, const char* name) {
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
