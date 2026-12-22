/**
 * rage_cm_probe.cpp — operators that report the result of a physics probe.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_state.hpp"

#include <cstring>

extern "C" {
extern void** lbl_826065E4;       // @ 0x826065E4  physics level that the probes query
extern void*  g_display_obj_ptr;  // @ 0x826066E4  object that slot 5 is asked for materials here
}

namespace rage {

// ── cmProbe ──────────────────────────────────────────────────────────────────────────────────────────────────────────

// Segment as the level takes it for a kSegment probe.
struct ProbeSegment {
    cmVec4 m_start;
    cmVec4 m_end;
};

// Function of the level at a vtable slot.
template <typename Fn>
static Fn GetLevelFunction(int32_t slot) {
    return reinterpret_cast<Fn>(static_cast<void**>(*lbl_826065E4)[slot]);
}

/**
 * cmProbe::Evaluate — the "evaluated" test is inlined in each getter; the query is @ 0x822796F0 | size: 0x184.
 *
 * The level's functions have not been identified beyond their slots. They fill in the first 0x40 bytes of the probe,
 * and the constant arguments are passed as in the original (-1 and 7 look like type masks).
 */
void cmProbe::Evaluate() {
    if (m_evaluated) {
        return;
    }

    void* const pLevel = lbl_826065E4;
    switch (m_shape) {
    case kSegment: {
        using Fn = bool (*)(void*, const ProbeSegment*, cmProbe*, int32_t, void*, int32_t, int32_t);
        const ProbeSegment segment = {m_start.GetVector(), m_end.GetVector()};
        m_hit = GetLevelFunction<Fn>(22)(pLevel, &segment, this, 0, m_pUnk6C, -1, 7);
        break;
    }
    case kSweptSphere: {
        using Fn = bool (*)(void*, cmVec4, cmVec4, float, cmProbe*, int32_t, void*, int32_t, int32_t, int32_t);
        const float radius = m_radius.GetFloat();
        const cmVec4 end = m_end.GetVector();
        const cmVec4 start = m_start.GetVector();
        m_hit = GetLevelFunction<Fn>(26)(pLevel, start, end, radius, this, 0, m_pUnk6C, -1, 7, 0);
        break;
    }
    case kSphere: {
        using Fn = bool (*)(void*, const cmVec4*, float, cmProbe*, int32_t, void*, int32_t, int32_t);
        const float radius = m_radius.GetFloat();
        const cmVec4 center = m_start.GetVector();
        m_hit = GetLevelFunction<Fn>(25)(pLevel, &center, radius, this, 0, m_pUnk6C, -1, 7);
        break;
    }
    default:
        break;
    }
    m_evaluated = true;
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
        const void* m_pUnk0C;  // +0x0C
    };
    struct HitInstance {
        const void*         m_pVtable;     // +0x00
        const HitArchetype* m_pArchetype;  // +0x04
    };
    struct Material {
        uint32_t    m_unk00[2];
        const char* m_pName;  // +0x08
    };

    m_pProbe->Evaluate();
    *pOut = false;
    const HitInstance* const pInstance = static_cast<const HitInstance*>(m_pProbe->m_pHitInstance);
    if (m_pProbe->m_hit && pInstance && pInstance->m_pArchetype->m_pUnk0C) {
        using GetMaterialFn = const Material* (*)(void*, int32_t);
        void** const pVtable = *static_cast<void***>(g_display_obj_ptr);
        const Material* const pMaterial =
            reinterpret_cast<GetMaterialFn>(pVtable[5])(g_display_obj_ptr, m_pProbe->m_materialId);
        *pOut = std::strcmp(pMaterial->m_pName, m_pMaterialName) == 0;
    }
}

/** cmMaterialProbe::RegisterPorts @ 0x82262278 */
void cmMaterialProbe::RegisterPorts() {
    m_outputType = CM_DIM_BOOL;
}

}  // namespace rage
