/**
 * rage_cm_probe.cpp — operators that report the result of a physics probe.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_state.hpp"

#include "physics/ph_level.hpp"
#include "physics/ph_material_mgr.hpp"

#include <cstring>

namespace rage {

// ── cmProbe ──────────────────────────────────────────────────────────────────────────────────────────────────────────

static phVec4 ToPhysics(const cmVec4& vector) {
    return reinterpret_cast<const phVec4&>(vector);
}

static phSegment MakeSegment(const cmVec4& start, const cmVec4& end) {
    return {ToPhysics(start), ToPhysics(end)};
}

/** cmProbe::Query @ 0x822796F0 | size: 0x188 — asks the current physics level about every type and state */
void cmProbe::Query() {
    constexpr uint32_t kAllFlags = 0xFFFFFFFF;
    constexpr uint8_t kAllStates = 7;
    phLevelNew* const level = phLevel_Current();
    auto* const hit = reinterpret_cast<phSegmentHit*>(this);
    switch (m_shape) {
    case kSegment: {
        const phSegment segment = MakeSegment(m_start.GetVector(), m_end.GetVector());
        m_hit = level->TestSegment(&segment, hit, nullptr, m_typeFlags, kAllFlags, kAllStates);
        break;
    }
    case kSweptSphere: {
        const float radius = m_radius.GetFloat();
        const cmVec4 end = m_end.GetVector();
        const cmVec4 start = m_start.GetVector();
        m_hit = level->TestCapsule(ToPhysics(start), ToPhysics(end), radius, hit, nullptr, m_typeFlags, kAllFlags,
                                   kAllStates, 0);
        break;
    }
    case kSphere: {
        const float radius = m_radius.GetFloat();
        const cmVec4 center = m_start.GetVector();
        m_hit = level->TestSphere(&reinterpret_cast<const phVec4&>(center), radius, hit, nullptr, m_typeFlags, kAllFlags,
                                  kAllStates);
        break;
    }
    default:
        break;
    }
}

// ── Probe operators ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmHitProbe::EvaluateBool @ 0x82279878 | size: 0x64 */
void cmHitProbe::EvaluateBool(bool* pOut) {
    m_pProbe->Evaluate();
    *pOut = m_pProbe->m_hit;
}

/** cmHitProbe::RegisterPorts @ 0x82262278 */
void cmHitProbe::RegisterPorts() {
    m_outputType = CM_DIM_BOOL;
}

/** cmPositionProbe::EvaluateVector @ 0x822798E0 | size: 0x5C */
void cmPositionProbe::EvaluateVector(cmVec4* pOut) {
    m_pProbe->Evaluate();
    *pOut = m_pProbe->m_position;
}

/** cmPositionProbe::RegisterPorts @ 0x82262288 */
void cmPositionProbe::RegisterPorts() {
    m_outputType = CM_DIM_VECTOR;
}

/** cmNormalProbe::EvaluateVector @ 0x82279940 | size: 0x5C */
void cmNormalProbe::EvaluateVector(cmVec4* pOut) {
    m_pProbe->Evaluate();
    *pOut = m_pProbe->m_normal;
}

/** cmNormalProbe::RegisterPorts @ 0x82262288 */
void cmNormalProbe::RegisterPorts() {
    m_outputType = CM_DIM_VECTOR;
}

/** cmDepthProbe::EvaluateFloat @ 0x822799A0 | size: 0x64 */
void cmDepthProbe::EvaluateFloat(float* pOut) {
    m_pProbe->Evaluate();
    *pOut = m_pProbe->m_depth;
}

/** cmDepthProbe::RegisterPorts @ 0x82262298 */
void cmDepthProbe::RegisterPorts() {
    m_outputType = CM_DIM_FLOAT;
}

/** cmMaterialProbe::EvaluateBool @ 0x82279A08 | size: 0xC8 */
void cmMaterialProbe::EvaluateBool(bool* pOut) {
    // Only the fields that are read here.
    struct HitArchetype {
        uint8_t     m_unk00[0x0C];
        const void* m_pBound;  // +0x0C
    };
    struct HitInstance {
        const void*         m_pVtable;     // +0x00
        const HitArchetype* m_pArchetype;  // +0x04
    };

    m_pProbe->Evaluate();
    *pOut = false;
    const HitInstance* const pInstance = static_cast<const HitInstance*>(m_pProbe->m_pHitInstance);
    if (m_pProbe->m_hit && pInstance && pInstance->m_pArchetype->m_pBound) {
        *pOut = std::strcmp(g_pMaterialMgr->GetMaterial(m_pProbe->m_materialId).m_pName, m_pMaterialName) == 0;
    }
}

/** cmMaterialProbe::RegisterPorts @ 0x82262278 */
void cmMaterialProbe::RegisterPorts() {
    m_outputType = CM_DIM_BOOL;
}

}  // namespace rage
