/**
 * cm_camera_factories.cpp — Factories for the camera actions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * 0x8217BEF8 registers each factory under the name in quotes. H_LookAtWithUp and
 * H_LookAtWithRoll share the factory of H_LookAt. Not here: P_VelocityFollow
 * (0x8217E6D0) and H_SmoothLookAt_LimitedTilt (0x8217E778), which have classes
 * of their own.
 */

#include "cm_factory_support.hpp"

#include "game/camera/cm_cam_actions.hpp"

// ── Callbacks ────────────────────────────────────────────────────────────────

// A function with the code that calls it. The object is null for a plain function.
struct cmActionCallback {
    void (*m_pfnFunction)();  // +0x00  cast by the invoker
    uint32_t m_unk04;         // +0x04  not written by the factories
    void*    m_pObject;       // +0x08
    void (*m_pfnInvoke)();    // +0x0C
};

/** InvokeCallback1 @ 0x8217F120 | size: 0x14 — calls a function that takes one argument. */
static void InvokeCallback1(const cmActionCallback* pCallback, void* pArg) {
    reinterpret_cast<void (*)(void*)>(pCallback->m_pfnFunction)(pArg);
}

extern "C" {
void rage_DebugLog(const char* fmt, ...);                          // @ 0x8240E6D0, empty; used as the no-op callback
void atSingleton_EB38_p(void* wrapper, void* arg1, void* arg2);    // @ 0x8225EB38, the same with two arguments

// Constructor of rage::cmSimpleAction (vtable @ 0x8205226C), not decompiled. It
// copies the callbacks to +0x60 (sample), +0x70 (begin sample) and +0x80 (end).
cmAction* cmActionCtor_11D0_fw(void* pMemory, const char* pName, int32_t unk0C, const uint32_t* pSlotMask,
                               const cmActionCallback* pSample, const cmActionCallback* pBeginSample,
                               const cmActionCallback* pEnd);      // @ 0x822611D0
}

// ── Construction ─────────────────────────────────────────────────────────────

static constexpr uint32_t kDistanceEdge = CamSlotBit(CAM_SLOT_DISTANCE) | CamSlotBit(CAM_SLOT_EDGE);
static constexpr uint32_t kVertigo      = CamSlotBit(CAM_SLOT_VERTIGO);
static constexpr uint32_t kFilm         = kDistanceEdge | kVertigo;
static constexpr uint32_t kHeading      = CamSlotBit(CAM_SLOT_YAW) | CamSlotBit(CAM_SLOT_PITCH) | CamSlotBit(CAM_SLOT_ROLL);
static constexpr uint32_t kCamera       = 0xFu << CAM_SLOT_OFFSET_X;
static constexpr uint32_t kPlatform     = 0xFu << CAM_SLOT_PLATFORM_X;
static constexpr uint32_t kDepth        = CamSlotBit(CAM_SLOT_DEPTH_A) | CamSlotBit(CAM_SLOT_DEPTH_B);
static constexpr uint32_t kAll          = kFilm | kHeading | kCamera | kPlatform;  // without the depth of field

/** Shared body of the factories; each has its own copy in the original. */
static cmAction* CreateCamAction(const char* pName, int32_t unk0C, uint32_t slotMask, cmCamSampler sampler) {
    constexpr uint32_t kSimpleActionSize = sizeof(cmAction) + 3 * sizeof(cmActionCallback);  // 0x90 in the original
    void* const pMemory = cmOperatorCtor_Allocate(kSimpleActionSize);
    if (pMemory == nullptr) {
        return nullptr;
    }

    const auto invoke1 = reinterpret_cast<void (*)()>(InvokeCallback1);
    const auto invoke2 = reinterpret_cast<void (*)()>(atSingleton_EB38_p);
    const auto noOp = reinterpret_cast<void (*)()>(rage_DebugLog);
    const cmActionCallback sample = {reinterpret_cast<void (*)()>(sampler), 0, nullptr, invoke2};
    const cmActionCallback beginSample = {noOp, 0, nullptr, invoke2};
    const cmActionCallback end = {noOp, 0, nullptr, invoke1};
    return cmActionCtor_11D0_fw(pMemory, pName, unk0C, &slotMask, &sample, &beginSample, &end);
}

// Each is virtual function 0 of a factory object of its own, so the object comes first.
// ── Factories ────────────────────────────────────────────────────────────────

/** "D_DoNothing" @ 0x8217CAA0 | size: 0x124 */
cmAction* cmCreateAction_D_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kDepth, CamSample_DoNothing);
}

/** "D_Set" @ 0x8217CBC8 | size: 0x124 */
cmAction* cmCreateAction_D_Set(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kDepth, CamSample_SetDepth);
}

/** "F_DoNothing" @ 0x8217CCF0 | size: 0x120 */
cmAction* cmCreateAction_F_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kFilm, CamSample_DoNothing);
}

/** "F_DE_DoNothing" @ 0x8217CE10 | size: 0x120 */
cmAction* cmCreateAction_F_DE_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kDistanceEdge, CamSample_DoNothing);
}

/** "F_V_DoNothing" @ 0x8217CF30 | size: 0x120 */
cmAction* cmCreateAction_F_V_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kVertigo, CamSample_DoNothing);
}

/** "H_DoNothing" @ 0x8217D050 | size: 0x120 */
cmAction* cmCreateAction_H_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kHeading, CamSample_DoNothing);
}

/** "C_DoNothing" @ 0x8217D170 | size: 0x120 */
cmAction* cmCreateAction_C_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kCamera, CamSample_DoNothing);
}

/** "P_DoNothing" @ 0x8217D290 | size: 0x120 */
cmAction* cmCreateAction_P_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kPlatform, CamSample_DoNothing);
}

/** "All_DoNothing" @ 0x8217D3B0 | size: 0x120 */
cmAction* cmCreateAction_All_DoNothing(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kAll, CamSample_DoNothing);
}

/** "F_Set" @ 0x8217D4D0 | size: 0x120 */
cmAction* cmCreateAction_F_Set(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kFilm, CamSample_SetDistanceEdge);
}

/** "F_SetDistanceEdgeOnly" @ 0x8217D5F0 | size: 0x120 */
cmAction* cmCreateAction_F_SetDistanceEdgeOnly(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kDistanceEdge, CamSample_SetDistanceEdge);
}

/** "F_SetVertigo" @ 0x8217D710 | size: 0x120 */
cmAction* cmCreateAction_F_SetVertigo(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kFilm, CamSample_SetVertigo);
}

/** "F_SetVertigoOnly" @ 0x8217D830 | size: 0x120 */
cmAction* cmCreateAction_F_SetVertigoOnly(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kVertigo, CamSample_SetVertigo);
}

/** "F_SetAll" @ 0x8217D950 | size: 0x120 */
cmAction* cmCreateAction_F_SetAll(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kFilm, CamSample_SetFilm);
}

/** "H_Set" @ 0x8217DA70 | size: 0x120 */
cmAction* cmCreateAction_H_Set(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kHeading, CamSample_SetHeading);
}

/** "C_Set" @ 0x8217DB90 | size: 0x120 */
cmAction* cmCreateAction_C_Set(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kCamera, CamSample_SetCamera);
}

/** "P_Set" @ 0x8217DCB0 | size: 0x120 */
cmAction* cmCreateAction_P_Set(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kPlatform, CamSample_SetPlatform);
}

/** "H_LookAt" @ 0x8217DDD0 | size: 0x120 */
cmAction* cmCreateAction_H_LookAt(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kHeading, CamSample_LookAt);
}

/** "H_SmoothLookAt" @ 0x8217DEF0 | size: 0x120 */
cmAction* cmCreateAction_H_SmoothLookAt(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kHeading, CamSample_SmoothLookAt);
}

/** "All_SetDofs" @ 0x8217E010 | size: 0x120 */
cmAction* cmCreateAction_All_SetDofs(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kAll, CamSample_SetAll);
}

/** "All_StartBehindPlayer" @ 0x8217E130 | size: 0x120 */
cmAction* cmCreateAction_All_StartBehindPlayer(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kAll, CamSample_StartBehindPlayer);
}

/** "All_TwoPointAlignment" @ 0x8217E250 | size: 0x120 */
cmAction* cmCreateAction_All_TwoPointAlignment(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kAll, CamSample_TwoPointAlignment);
}

/** "P_FollowSimple" @ 0x8217E370 | size: 0x120 */
cmAction* cmCreateAction_P_FollowSimple(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kPlatform, CamSample_FollowSimple);
}

/** "P_Drive" @ 0x8217E490 | size: 0x120 */
cmAction* cmCreateAction_P_Drive(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kPlatform, CamSample_Drive);
}

/** "P_Pivot" @ 0x8217E5B0 | size: 0x120 */
cmAction* cmCreateAction_P_Pivot(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 2, kPlatform, CamSample_Pivot);
}

/** "All_TransToPlatAttach" @ 0x8217E820 | size: 0x120 */
cmAction* cmCreateAction_All_TransToPlatAttach(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_ToPlatform);
}

/** "All_TransToZeroBearingPlatAttach" @ 0x8217E940 | size: 0x120 */
cmAction* cmCreateAction_All_TransToZeroBearingPlatAttach(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_ToZeroBearingPlatform);
}

/** "All_TransFromPlatAttach" @ 0x8217EA60 | size: 0x120 */
cmAction* cmCreateAction_All_TransFromPlatAttach(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_FromPlatform);
}

/** "All_TransBearingToPlatform" @ 0x8217EB80 | size: 0x120 */
cmAction* cmCreateAction_All_TransBearingToPlatform(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_BearingToPlatform);
}

/** "All_TransBearingToHead" @ 0x8217ECA0 | size: 0x120 */
cmAction* cmCreateAction_All_TransBearingToHead(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_BearingToHead);
}

/** "All_TransBearingToHead_MovePlatform" @ 0x8217EDC0 | size: 0x120 */
cmAction* cmCreateAction_All_TransBearingToHead_MovePlatform(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kAll, CamSample_BearingToHeadMovePlatform);
}

/** "C_SwingCut" @ 0x8217EEE0 | size: 0x120 */
cmAction* cmCreateAction_C_SwingCut(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kCamera, CamSample_CutCamera);
}

/** "P_SwingCut" @ 0x8217F000 | size: 0x120 */
cmAction* cmCreateAction_P_SwingCut(const void* /*factory*/, const char* pName) {
    return CreateCamAction(pName, 0, kPlatform, CamSample_CutPlatform);
}
