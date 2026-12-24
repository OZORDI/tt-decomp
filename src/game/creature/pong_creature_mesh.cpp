/**
 * pong_creature_mesh.cpp — the models of a creature: skinning on the CPU, blend shapes and the depth pass
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_creature.hpp"

#include <vector>

#include "anim/pong_blend_shape_controller.hpp"
#include "creature_internal.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_graphics_manager.hpp"
#include "pong_creature_inst.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/sys_param.hpp"

extern sysParam PARAM_cpuskin;    // @ 0x825C9F64

/** pongCreature::UpdateMesh @ 0x820C5E68 | size: 0x14C (was game_5E68) */
void pongCreature::UpdateMesh() {
    if (!m_instance->m_isVisible) {
        return;
    }
    pongDrawable* const drawable = m_type->m_drawable;
    if (PARAM_cpuskin.IsSet()) {
        struct Matrix {
            alignas(16) float m_rows[16];
        };
        const int boneCount = m_skeleton->m_boneCount;
        std::vector<Matrix> storage(boneCount);    // was on the stack
        auto* const matrices = reinterpret_cast<float(*)[16]>(storage.data());
        AnimSkeleton_GetSkinMatrices(m_skeleton, matrices);
        for (int lod = 0; lod < rmcLodGroup::kLodCount; lod += 2) {    // not "med" and "vlow"
            const rmcLod* const models = drawable->m_lodGroup.m_pLods[lod];
            if (models == nullptr) {
                continue;
            }
            for (int i = 0; i < models->GetCount(); ++i) {
                const grmModel* const model = (*models)[i];
                const int geometryCount = model->m_geometryCount;
                for (int j = 0; j < geometryCount; ++j) {
                    model->m_pGeometries[j].SkinOnCpu(matrices, boneCount);
                }
            }
        }
    }
    if (m_blendShapeController != nullptr && m_skeleton != nullptr) {
        static_cast<const pongBlendShapeController*>(m_blendShapeController)->UpdateBlendShape(
            m_playerIndex, m_skeleton, reinterpret_cast<const BlendShapeDrawable*>(drawable));
    }
}

/**
 * pongCreature::DrawDepth @ 0x820C6180 | size: 0x1D4 (was pongShadowMap_6180)
 *
 * Only the solid parts that are not skinned.
 */
void pongCreature::DrawDepth() const {
    constexpr uint32_t kFirstTransparentBucket = 5;
    constexpr int kNoMatrix = -2;
    constexpr int kIdentity = -1;
    if (!m_isVisible) {
        return;
    }
    const pongDrawable* const drawable = m_type->m_drawable;
    const auto* const matrices = reinterpret_cast<const rage::cmMatrix34*>(m_skinMatrices[g_phFrameCounter]);
    const grmShaderGroup& shaders = *drawable->m_pShaders;
    const rmcLod* const models = drawable->m_lodGroup.m_pLods[0];
    g_grmForcedVariant = g_depthVariant;
    int current = kNoMatrix;
    for (int i = 0; models != nullptr && i < models->GetCount(); ++i) {
        const grmModel* const model = (*models)[i];
        if (model == nullptr) {
            continue;
        }
        for (int j = 0; j < model->m_geometryCount; ++j) {
            grmShader* const shader = shaders.GetShader(model->m_pShaderIndices[j]);
            if ((shader->m_flags >> grmShader::kBucketShift & grmShader::kBucketMask) >= kFirstTransparentBucket ||
                model->IsSkinned()) {
                continue;
            }
            shader->BeginDraw(0, true, 0);
            auto* const viewport = static_cast<cameraViewport*>(g_pHudOverlay);
            if (model->m_bMemExport) {
                if (current != kIdentity) {
                    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
                    viewport->SetWorldMatrix(identity, identity);
                    current = kIdentity;
                }
            } else if (current != model->m_bone) {
                current = model->m_bone;
                viewport->SetWorldMatrix(matrices[current], matrices[current]);
            }
            shader->Bind(0);
            model->Draw(j);
            shader->UnBind();
            shader->EndDraw();
        }
    }
    g_grmForcedVariant = -1;
}
