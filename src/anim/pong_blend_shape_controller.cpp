/**
 * pong_blend_shape_controller.cpp - weights of the blend shapes of a face
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_blend_shape_controller.hpp"

#include "game/data/gd_blend_targets.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/player_slots.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/debug_log.h"
#include "rage/grblendshapes/grb_blend_shape.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

#include <cmath>
#include <cstring>

#if defined(_MSC_VER)
#include <malloc.h>
#elif !defined(alloca)
#define alloca __builtin_alloca
#endif

extern void* g_pPlayerMgr;                        // @ 0x82606430

namespace {

// Lists of the names of the field types; only the first function is supported.
const char* const kBlendFunctionNames[] = { "AVERAGE" };    // @ 0x825C76A4
const char* const kInterpFunctionNames[] = { "LINEAR" };    // @ 0x825C76AC
const char* const kAverageFunctionNames[] = { "AVERAGE" };  // @ 0x825C76B0

/** Position of an angle between two limits given in any order; `limits.m_a` counts as 0. */
float GetFraction(const gdAngleRange& limits, float angle) {
    const float low = limits.m_a < limits.m_b ? limits.m_a : limits.m_b;
    const float high = limits.m_a < limits.m_b ? limits.m_b : limits.m_a;
    float clamped = angle - low >= 0.0f ? angle : low;
    clamped = clamped - high >= 0.0f ? high : clamped;
    return (clamped - limits.m_a) / (limits.m_b - limits.m_a);
}

/** The enabled entry for a blend shape of the model, or null. */
const gdBlendTargetName* FindTarget(const xmlNode* targets, int model, int geometry, int target) {
    for (const xmlNode* node = targets->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (!node->IsType(TYPE_BLEND_TARGET_NAME)) {
            continue;
        }
        const gdBlendTargetName* const entry = static_cast<const gdBlendTargetName*>(node);
        if (entry->m_enable && entry->m_modelIndex == model && entry->m_geometryIndex == geometry &&
            entry->m_targetIndex == target) {
            return entry;
        }
    }
    return nullptr;
}

}  // namespace

/** pongBlendShapeController::UpdateBlendShape @ 0x820C9340 | size: 0x35C */
void pongBlendShapeController::UpdateBlendShape(int playerIndex, AnimSkeleton* skeleton,
                                                const rmcDrawable* drawable) const {
    if (drawable->m_blendShapes.GetCount() == 0) {
        return;
    }

    const PlayerManagerView* const players = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    int character = 0;
    if (players == nullptr) {
        rage_DebugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
    } else {
        character = GetSlotCharacter(playerIndex);
    }
    const gdCharData* const characterData = g_pCharDataMgr->m_ppCharacters[character];
    if (characterData == nullptr) {
        return;
    }
    const int variation = players->m_streams[players->m_slotPlayers[playerIndex]][0].m_variation;
    const xmlNode* const targets = characterData->m_pCreature->m_blendTargets[variation].m_pRoot;
    if (targets == nullptr || !targets->IsType(TYPE_BLEND_TARGETS)) {
        return;
    }

    for (int i = 0; i < drawable->m_blendShapes.GetCount(); ++i) {
        const grbBlendShape* const model = drawable->m_blendShapes[i];
        if (model == nullptr) {
            continue;
        }
        for (int j = 0; j < model->m_morphables.GetCount(); ++j) {
            const grbMorphable* const geometry = model->m_morphables[j];
            if (geometry == nullptr) {
                continue;
            }
            float* const weights = static_cast<float*>(alloca(geometry->m_targets.GetCount() * sizeof(float)));
            int* usedTargets = static_cast<int*>(alloca(geometry->m_targets.GetCount() * sizeof(int)));
            for (int k = 0; k < geometry->m_targets.GetCount(); ++k) {
                weights[k] = 0.0f;
                if (geometry->m_targets[k] == nullptr) {
                    continue;
                }
                const gdBlendTargetName* const target = FindTarget(targets, i, j, k);
                if (target == nullptr) {
                    continue;
                }
                *usedTargets++ = k;

                const char* const complaint =
                    "pongBlendShapeController::UpdateBlendShape() - blend function '%s' not supported";
                float sum = 0.0f;
                for (const xmlNode* node = target->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
                    if (!node->IsType(TYPE_BTGT_BONE_NAME)) {
                        continue;
                    }
                    if (target->m_blendFcn != 0) {
                        rage_DebugLog(complaint, kBlendFunctionNames[target->m_blendFcn]);
                        continue;
                    }
                    const gdBTgtBoneName* const bone = static_cast<const gdBTgtBoneName*>(node);
                    sum += static_cast<float>(bone->m_weight) * CalcBoneValue(bone, skeleton);
                }
                if (target->m_blendFcn != 0) {
                    rage_DebugLog(complaint, kBlendFunctionNames[target->m_blendFcn]);
                } else if (target->m_totalWeight > 0) {
                    weights[k] = sum / static_cast<float>(target->m_totalWeight);
                }
            }
        }
    }
    AnimSkeleton_CalcBoneMatrices(skeleton);
}

/** pongBlendShapeController::CalcBoneValue @ 0x820C96A0 | size: 0x30C */
float pongBlendShapeController::CalcBoneValue(const gdBTgtBoneName* bone, const AnimSkeleton* skeleton) const {
    // Matrix_GetEulersXYZ without its test for the zero vector.
    alignas(16) float basis[16];
    memcpy(basis, skeleton->m_localBones[bone->m_boneIndex].m_matrix, sizeof(basis));
    Matrix_Orthonormalize(basis);
    const float angleZ = atan2f(basis[1], basis[0]);
    const float angleY = asinf(-basis[2]);
    const float angleX = atan2f(basis[6], basis[10]);
    const float angles[3] = { angleX, angleY, angleZ };

    float values[3] = { 0.0f, 0.0f, 0.0f };
    int totalWeight = 0;
    if (bone->m_interpFcn != 0) {
        rage_DebugLog("pongBlendShapeController::CalcBoneValue() - interpolation function '%s' not supported",
                      kInterpFunctionNames[bone->m_interpFcn]);
    } else {
        for (int axis = 0; axis < 3; ++axis) {
            if (bone->m_radians[axis].m_a != kNoAngleLimit) {
                values[axis] = GetFraction(bone->m_radians[axis], angles[axis]) *
                               static_cast<float>(bone->m_axisWeights[axis]);
                totalWeight += bone->m_axisWeights[axis];
            }
        }
    }

    if (bone->m_avgFcn != 0) {
        rage_DebugLog("pongBlendShapeController::CalcBoneValue() - average function '%s' not supported",
                      kAverageFunctionNames[bone->m_avgFcn]);
        return 0.0f;
    }
    if (totalWeight <= 0) {
        return 0.0f;
    }
    const float value = (values[2] + values[1] + values[0]) / static_cast<float>(totalWeight);
    const float positive = value >= 0.0f ? value : 0.0f;
    return positive - 1.0f >= 0.0f ? 1.0f : positive;
}
