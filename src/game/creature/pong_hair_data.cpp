/**
 * pong_hair_data.cpp - look of a creature's hair
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_hair_data.hpp"

#include "game/pong_graphics_manager.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "pong_creature.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"

#include <cmath>

// Registers a field for the XML reader; type 6 is a float, 9 a vector. @ 0x82177B60
extern "C" void RegisterTuningField(void* parser, int type, const char* name, void* field, int unk1, int unk0);

namespace {

constexpr int kFloatField = 6;
constexpr int kVectorField = 9;

// Buckets of the shaders.
constexpr int kShellBucket = 7;
constexpr int kFirstStrandBucket = 8;    // up to 10

// Render states. The numbers are the original's, the names those of the console's library with these numbers.
constexpr uint32_t kAlphaToMaskEnable = 0x154;
constexpr uint32_t kAlphaToMaskOffsets = 0x158;
constexpr uint32_t kAlphaToMaskSolid = 0x87;

constexpr float kFullDetailDistance = 4.0f;    // @ 0x825C90BC  from here on there are fewer shells
constexpr float kDetailLossPerUnit = 0.5f;     // @ 0x8202D10C
constexpr double kShellOpacityPower = 3.0;     // @ 0x82079D20
constexpr float kShellScaleUnit = 0.001f;      // @ 0x8202D168

/** pongDrawable::Draw, virtual function 5: draws what is in a bucket. The last parameters are not used here. */
void DrawBucket(CreatureDrawable& drawable, const rage::cmMatrix34& matrix, int bucket) {
    using DrawFunction = void (*)(CreatureDrawable*, const rage::cmMatrix34*, uint32_t bucket, int lod,
                                  const void* visibleBones);
    const uint32_t* const vtable = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(drawable.m_vtable));
    reinterpret_cast<DrawFunction>(static_cast<uintptr_t>(vtable[5]))(&drawable, &matrix, bucket, 0, nullptr);
}

/** Fewer shells the farther away the creature is, down to half of them. */
int GetShellCount(int count, const rage::cmMatrix34& matrix) {
    const rage::cmVec4& position = matrix.m_aRows[3];
    const rage::cmVec4& camera = static_cast<const cameraViewport*>(g_pHudOverlay)->m_camera.m_aRows[3];
    const float x = camera.x - position.x;
    const float y = camera.y - position.y;
    const float z = camera.z - position.z;
    const float distance = sqrtf(x * x + y * y + z * z);
    if (!(distance > kFullDetailDistance)) {
        return count;
    }
    const float loss = (distance - kFullDetailDistance) * kDetailLossPerUnit;
    const float limited = loss >= 1.0f ? 1.0f : loss;
    return static_cast<int>(static_cast<float>(count) / (limited + 1.0f));
}

}  // namespace

bool g_hairSharesRegisters = false;    // @ 0x82606335  nothing in the game sets it
int32_t g_longHairDepthVariant = -1;  // @ 0x825C9D38  technique variant "longHairDepth", registered at 0x8213E64C
int32_t g_longHairColorVariant = -1;  // @ 0x825C9D3C  "longHairColor"

/** pongHairData::pongHairData @ 0x820D03E8 | size: 0x108 */
pongHairData::pongHairData(const rage::ResourceMap& map) : parFileIO(map) {
    m_unk08 = 0;
    rage::RelocateObject(m_vertices, map);
    rage::Relocate(m_unkE0, map);
}

/** pongHairData::RegisterFields @ 0x820CFC68 | size: 0x1B4 */
void pongHairData::RegisterFields(void* parser) {
    RegisterTuningField(parser, kFloatField, "m_primaryShift", &m_primaryShift, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_secondaryShift", &m_secondaryShift, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_midTanShiftScale", &m_midTanShiftScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_tanShiftScale", &m_tanShiftScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_noiseScale", &m_noiseScale, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_diffuseColor", &m_diffuseColor, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_specularColor1", &m_specularColor1, 1, 0);
    RegisterTuningField(parser, kVectorField, "m_specularColor2", &m_specularColor2, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_specExp1", &m_specExp1, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_specExp2", &m_specExp2, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_hairShellScale", &m_hairShellScale, 1, 0);
    RegisterTuningField(parser, kFloatField, "m_normalShift", &m_normalShift, 1, 0);
}

/** pongHairData::SetShaderVars @ 0x820CFE20 | size: 0x13C (was hudFlashBase_FE20_h) */
void pongHairData::SetShaderVars(grmShaderGroup& shaders) const {
    const auto set = [&shaders](grmShaderGroupVar var, const auto& value) {
        if (var != 0) {
            shaders.SetVar(var, value);
        }
    };
    set(m_primaryShiftVar, m_primaryShift);
    set(m_secondaryShiftVar, m_secondaryShift);
    set(m_midTanShiftScaleVar, m_midTanShiftScale);
    set(m_tanShiftScaleVar, m_tanShiftScale);
    set(m_noiseScaleVar, m_noiseScale);
    set(m_diffuseColorVar, m_diffuseColor);
    set(m_specularColor1Var, m_specularColor1);
    set(m_specularColor2Var, m_specularColor2);
    set(m_specExp1Var, m_specExp1);
    set(m_specExp2Var, m_specExp2);
    set(m_normalShiftVar, m_normalShift);
}

/** pongHairData::Draw @ 0x820CFF60 | size: 0x484 (was atSingleton_FF60_g) */
void pongHairData::Draw(CreatureDrawable& drawable, const rage::cmMatrix34& matrix, int bucket, int) const {
    if (bucket >= kFirstStrandBucket && bucket <= kFirstStrandBucket + 2) {
        if (!m_drawsTwice) {
            g_grmForcedVariant = -1;
            DrawBucket(drawable, matrix, bucket);
            return;
        }
        g_pD3DDevice->SetRenderState(kAlphaToMaskEnable, 1);
        g_pD3DDevice->SetRenderState(kAlphaToMaskOffsets, kAlphaToMaskSolid);
        g_grmForcedVariant = g_longHairDepthVariant;
        DrawBucket(drawable, matrix, bucket);
        g_grmForcedVariant = -1;
        g_pD3DDevice->SetRenderState(kAlphaToMaskEnable, 0);
        g_grmForcedVariant = g_longHairColorVariant;
        DrawBucket(drawable, matrix, bucket);
        g_grmForcedVariant = -1;
        return;
    }
    if (bucket != kShellBucket) {
        if (m_drawsOtherBuckets) {
            DrawBucket(drawable, matrix, bucket);
        }
        return;
    }

    grmShaderGroup& shaders = *drawable.m_shaders;
    if (drawable.m_hairVertexCount > 0) {
        grmGeometry& geometry = (*drawable.m_lods[0])[drawable.m_hairModel]->m_pGeometries[0];
        geometry.m_pSecondStream = m_vertices;
        grmReleaseDeclaration(geometry.m_pDeclaration);
        geometry.m_pDeclaration = grmGetDeclaration(&geometry.m_format, m_vertices->m_pFormat);
        if (m_hasVerticesVar != 0) {
            shaders.SetVar(m_hasVerticesVar, 1.0f);
        }
    } else if (m_hasVerticesVar != 0) {
        shaders.SetVar(m_hasVerticesVar, 0.0f);
    }

    if (g_hairSharesRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(m_shellPixelRegisters);
    }
    const float thickness = m_hairShellScale * kShellScaleUnit;
    const int count = GetShellCount(m_shellCount, matrix);
    const float last = static_cast<float>(count - 1);
    for (int i = 0; i < count; ++i) {
        const float fraction = static_cast<float>(i) / last;
        if (m_shellOffsetVar > 0) {
            shaders.SetVar(m_shellOffsetVar, fraction * thickness);
        }
        if (m_shellFractionVar > 0) {
            shaders.SetVar(m_shellFractionVar, fraction);
        }
        if (m_shellOpacityVar != 0) {
            shaders.SetVar(m_shellOpacityVar, 1.0f - static_cast<float>(pow(fraction, kShellOpacityPower)));
        }
        if (m_shellFraction2Var != 0) {
            shaders.SetVar(m_shellFraction2Var, fraction);
        }
        if (m_drawsShells) {
            DrawBucket(drawable, matrix, kShellBucket);
        }
    }
    if (g_hairSharesRegisters) {
        pongGetGraphicsManager()->SetPixelRegisters(-1);
    }
}
