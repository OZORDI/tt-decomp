/**
 * cm_camera_factories.cpp — the camera actions by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/camera/cm_cam_actions.hpp"

namespace rage::cmSampleCamActions {

// ── What an action writes ────────────────────────────────────────────────────

static constexpr uint32_t kDistanceEdge = CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE);
static constexpr uint32_t kVertigo      = CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT);
static constexpr uint32_t kFilm         = kDistanceEdge | kVertigo;
static constexpr uint32_t kHeading      = CamSlotBit(CAM_SLOT_HEAD_BEARING) | CamSlotBit(CAM_SLOT_HEAD_TILT) | CamSlotBit(CAM_SLOT_HEAD_ROLL);
static constexpr uint32_t kCamera       = 0xFu << CAM_SLOT_CRANE_X;
static constexpr uint32_t kPlatform     = 0xFu << CAM_SLOT_PLATFORM_X;
static constexpr uint32_t kDebug        = CamSlotBit(CAM_SLOT_DEBUG_HEAD_POSITION) | CamSlotBit(CAM_SLOT_DEBUG_HEAD_ORIENTATION);
static constexpr uint32_t kAll          = kFilm | kHeading | kCamera | kPlatform;  // without the debug values

// ── Registration ─────────────────────────────────────────────────────────────

/** For an action that goes on until its state machine leaves it. */
template <cmSimpleAction::SampleFunctor::Function kSample, uint32_t kSlotMask>
static void RegisterAction(cmActionFactory* pFactory, const char* pName) {
    pFactory->Register(pName, new cmSimpleActionCtor<kSample, CM_BLOCK_NEVER_ENDS, kSlotMask>);
}

/** For an action of one frame, which changes what the next one starts with. */
template <cmSimpleAction::SampleFunctor::Function kSample, uint32_t kSlotMask>
static void RegisterTransition(cmActionFactory* pFactory, const char* pName) {
    pFactory->Register(pName, new cmSimpleActionCtor<kSample, CM_BLOCK_ENDS_AT_ONCE, kSlotMask>);
}

/**
 * RegisterAll @ 0x8217BEF8 | size: 0xBA8
 *
 * The addresses in the list are those of the Create functions of the ctors.
 */
void RegisterAll(cmActionFactory* pFactory) {
    RegisterAction<Safe_DoNothing, kDebug>(pFactory, "D_DoNothing");  // @ 0x8217CAA0
    RegisterAction<D_Set, kDebug>(pFactory, "D_Set");  // @ 0x8217CBC8
    RegisterAction<Safe_DoNothing, kFilm>(pFactory, "F_DoNothing");  // @ 0x8217CCF0
    RegisterAction<Safe_DoNothing, kDistanceEdge>(pFactory, "F_DE_DoNothing");  // @ 0x8217CE10
    RegisterAction<Safe_DoNothing, kVertigo>(pFactory, "F_V_DoNothing");  // @ 0x8217CF30
    RegisterAction<Safe_DoNothing, kHeading>(pFactory, "H_DoNothing");  // @ 0x8217D050
    RegisterAction<Safe_DoNothing, kCamera>(pFactory, "C_DoNothing");  // @ 0x8217D170
    RegisterAction<Safe_DoNothing, kPlatform>(pFactory, "P_DoNothing");  // @ 0x8217D290
    RegisterAction<Safe_DoNothing, kAll>(pFactory, "All_DoNothing");  // @ 0x8217D3B0
    RegisterAction<F_Set, kFilm>(pFactory, "F_Set");  // @ 0x8217D4D0
    RegisterAction<F_Set, kDistanceEdge>(pFactory, "F_SetDistanceEdgeOnly");  // @ 0x8217D5F0
    RegisterAction<F_SetVertigo, kFilm>(pFactory, "F_SetVertigo");  // @ 0x8217D710
    RegisterAction<F_SetVertigo, kVertigo>(pFactory, "F_SetVertigoOnly");  // @ 0x8217D830
    RegisterAction<F_SetAll, kFilm>(pFactory, "F_SetAll");  // @ 0x8217D950
    RegisterAction<H_Set, kHeading>(pFactory, "H_Set");  // @ 0x8217DA70
    RegisterAction<C_Set, kCamera>(pFactory, "C_Set");  // @ 0x8217DB90
    RegisterAction<P_Set, kPlatform>(pFactory, "P_Set");  // @ 0x8217DCB0
    RegisterAction<H_LookAt, kHeading>(pFactory, "H_LookAt");  // @ 0x8217DDD0
    RegisterAction<H_LookAt, kHeading>(pFactory, "H_LookAtWithUp");  // @ 0x8217DDD0
    RegisterAction<H_LookAt, kHeading>(pFactory, "H_LookAtWithRoll");  // @ 0x8217DDD0
    RegisterAction<H_SmoothLookAt, kHeading>(pFactory, "H_SmoothLookAt");  // @ 0x8217DEF0
    RegisterAction<All_SetDofs, kAll>(pFactory, "All_SetDofs");  // @ 0x8217E010
    RegisterAction<All_StartBehindPlayer, kAll>(pFactory, "All_StartBehindPlayer");  // @ 0x8217E130
    RegisterAction<All_TwoPointAlignment, kAll>(pFactory, "All_TwoPointAlignment");  // @ 0x8217E250
    RegisterAction<P_FollowSimple, kPlatform>(pFactory, "P_FollowSimple");  // @ 0x8217E370
    RegisterAction<P_Drive, kPlatform>(pFactory, "P_Drive");  // @ 0x8217E490
    RegisterAction<P_Pivot, kPlatform>(pFactory, "P_Pivot");  // @ 0x8217E5B0
    pFactory->Register("P_VelocityFollow",
                       new cmActionCtor<P_VelocityFollow, CM_BLOCK_NEVER_ENDS, kPlatform>);  // @ 0x8217E6D0
    pFactory->Register("H_SmoothLookAt_LimitedTilt",
                       new cmActionCtor<H_SmoothLookAt_LimitedTilt, CM_BLOCK_NEVER_ENDS, kHeading>);  // @ 0x8217E778
    RegisterTransition<All_TransToPlatAttach, kAll>(pFactory, "All_TransToPlatAttach");  // @ 0x8217E820
    RegisterTransition<All_TransToZeroBearingPlatAttach, kAll>(pFactory, "All_TransToZeroBearingPlatAttach");  // @ 0x8217E940
    RegisterTransition<All_TransFromPlatAttach, kAll>(pFactory, "All_TransFromPlatAttach");  // @ 0x8217EA60
    RegisterTransition<All_TransBearingToPlatform, kAll>(pFactory, "All_TransBearingToPlatform");  // @ 0x8217EB80
    RegisterTransition<All_TransBearingToHead, kAll>(pFactory, "All_TransBearingToHead");  // @ 0x8217ECA0
    RegisterTransition<All_TransBearingToHead_MovePlatform, kAll>(pFactory, "All_TransBearingToHead_MovePlatform");  // @ 0x8217EDC0
    RegisterTransition<C_SwingCut, kCamera>(pFactory, "C_SwingCut");  // @ 0x8217EEE0
    RegisterTransition<P_SwingCut, kPlatform>(pFactory, "P_SwingCut");  // @ 0x8217F000
    pFactory->FinishRegistration();
}

}  // namespace rage::cmSampleCamActions
