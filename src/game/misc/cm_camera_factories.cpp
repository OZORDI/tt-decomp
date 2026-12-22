/**
 * cm_camera_factories.cpp — Existing cm operators implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "cm_operators.hpp"
#include <stdint.h>
#include <stddef.h>
#include "cm_factory_support.hpp"

// Dependencies used by this implementation group.

extern "C" {
void atSingleton_9728_2h(void* actionCtx, void* actionNode);

void cmSampleCamActions_OrientationPair(void* actionCtx, void* actionNode);

void cmSampleCamActions_HeadingAndFOV(void* actionCtx, void* actionNode);

void rage_DebugLog(const char* fmt, ...);

void phDemoWorld_F120(void* node);

void atSingleton_EB38_p(void* node);

void* cmActionCtor_11D0_fw(void* mem, void* callerArg, int portCount, void* typeFlags, void* initDesc, void* funcTable1,
                           void* funcTable2);
}

static void* cmOperatorCtor_CreateCamAction(void* callerArg, void* actionFn, uint32_t dirtyFlags);

extern "C" {
void cmSampleCamActions_Rotation(void* actionCtx, void* actionNode);

void cmSampleCamActions_BaseXYZ(void* actionCtx, void* actionNode);

void cmSampleCamActions_FOV(void* actionCtx, void* actionNode);

void cmSampleCamActions_Orientation(void* actionCtx, void* actionNode);

void cmSampleCamActions_LookAtTarget(void* actionCtx, void* actionNode);

void cmSampleCamActions_9BD8_g(void* actionCtx, void* actionNode);

void cmSampleCamActions_9D80_g(void* actionCtx, void* actionNode);

void cmSampleCamActions_A060_g(void* actionCtx, void* actionNode);

void cmSampleCamActions_A238_g(void* actionCtx, void* actionNode);

void cmSampleCamActions_A488_g(void* actionCtx, void* actionNode);
}

/**
 * Helper: builds the common function descriptor tables and calls
 * cmActionCtor_11D0_fw to construct a cmAction camera sampler node.
 *
 * @param callerArg   Opaque argument forwarded from the factory caller
 * @param actionFn    The camera action sampler function pointer
 * @param dirtyFlags  Bitmask of camera output slots this action writes
 * @return            Constructed cmAction object, or nullptr on allocation failure
 */
static void* cmOperatorCtor_CreateCamAction(void* callerArg, void* actionFn, uint32_t dirtyFlags) {
    void* mem = cmOperatorCtor_Allocate(144);
    if (mem == nullptr) {
        return nullptr;
    }

    // Type/flags descriptor (passed as r6)
    uint32_t typeDesc[1] = {dirtyFlags};

    // Init descriptor: {actionFn, atSingleton_EB38_p, 0, 0}
    void* initDesc[4] = {actionFn, (void*)atSingleton_EB38_p, nullptr, nullptr};

    // Function table 1: {rage_DebugLog, phDemoWorld_F120 data, ...}
    // These are copied from the stack-built structs at sp+96 and sp+112
    // Table 1 (sp+144 = copy of sp+96): {rage_DebugLog, phDemoWorld_F120, 0, atSingleton_EB38_p}
    void* funcTable1[4] = {(void*)rage_DebugLog, (void*)phDemoWorld_F120, nullptr, (void*)atSingleton_EB38_p};

    // Table 2 (sp+160 = copy of sp+112): {rage_DebugLog, ?, 0, atSingleton_EB38_p}
    void* funcTable2[4] = {(void*)rage_DebugLog, nullptr, nullptr, (void*)atSingleton_EB38_p};

    return cmActionCtor_11D0_fw(mem, callerArg, 2, typeDesc, initDesc, funcTable2, funcTable1);
}

// ── Camera position XYZ + vec4 slots 14+15 factory (flags=0xC000) ────────────

/**
 * cmOperatorCtor_CAA0_w @ 0x8217CAA0 | size: 0x124
 *
 * Creates a cmAction that samples two vec4 values from ports 0 and 1,
 * writing them to camera output vec4 slots 14 and 15.
 * Uses atSingleton_9728_2h as the action sampler.
 */
// cmOperatorCtor_CAA0_w @ 0x8217CAA0
void* cmOperatorCtor_CamActionVec4Pair_A(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 0xC000);
}

/**
 * cmOperatorCtor_CBC8_w @ 0x8217CBC8 | size: 0x124
 *
 * Creates a cmAction that samples two vec4 values from ports 0 and 1,
 * writing them to camera output vec4 slots 14 and 15.
 * Uses cmSampleCamActions_OrientationPair as the action sampler.
 */
// cmOperatorCtor_CBC8_w @ 0x8217CBC8
void* cmOperatorCtor_CamActionVec4Pair_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_OrientationPair, 0xC000);
}

// ── Camera base params factory (flags=0x7 = position XYZ) ────────────────────

/**
 * cmOperatorCtor_CCF0_w @ 0x8217CCF0 | size: 0x120
 *
 * Creates a cmAction that samples camera base position parameters (XYZ).
 * Dirty flags 0x7 = slots 0, 1, 2.
 */
// cmOperatorCtor_CCF0_w @ 0x8217CCF0
void* cmOperatorCtor_CamActionBaseXYZ(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 7);
}

// ── Camera rotation factory (flags=0x3 = pitch+yaw) ──────────────────────────

/**
 * cmOperatorCtor_CE10_w @ 0x8217CE10 | size: 0x120
 *
 * Creates a cmAction that samples camera rotation (pitch and yaw).
 * Dirty flags 0x3 = slots 0, 1.
 */
// cmOperatorCtor_CE10_w @ 0x8217CE10
void* cmOperatorCtor_CamActionRotation(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 3);
}

// ── Camera FOV factory (flags=0x4 = FOV slot) ────────────────────────────────

/**
 * cmOperatorCtor_CF30_w @ 0x8217CF30 | size: 0x120
 *
 * Creates a cmAction that samples the camera field of view.
 * Dirty flags 0x4 = slot 2.
 */
// cmOperatorCtor_CF30_w @ 0x8217CF30
void* cmOperatorCtor_CamActionFOV(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 4);
}

// ── Camera look-at target factory (flags=0x38 = target XYZ) ──────────────────

/**
 * cmOperatorCtor_D050_w @ 0x8217D050 | size: 0x120
 *
 * Creates a cmAction that samples the camera look-at target position.
 * Dirty flags 0x38 = slots 3, 4, 5.
 */
// cmOperatorCtor_D050_w @ 0x8217D050
void* cmOperatorCtor_CamActionLookAtTarget(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 56);
}

// ── Camera orientation factory (flags=0x3C0 = orientation vec4) ──────────────

/**
 * cmOperatorCtor_D170_w @ 0x8217D170 | size: 0x120
 *
 * Creates a cmAction that samples camera orientation (vec4 + angle).
 * Dirty flags 0x3C0 = slots 6, 7, 8, 9.
 */
// cmOperatorCtor_D170_w @ 0x8217D170
void* cmOperatorCtor_CamActionOrientation(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 960);
}

// ── Camera secondary orientation factory (flags=0x3C00) ──────────────────────

/**
 * cmOperatorCtor_D290_w @ 0x8217D290 | size: 0x120
 *
 * Creates a cmAction that samples secondary camera orientation.
 * Dirty flags 0x3C00 = slots 10, 11, 12, 13.
 */
// cmOperatorCtor_D290_w @ 0x8217D290
void* cmOperatorCtor_CamActionSecondaryOrientation(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 15360);
}

// ── Camera all-slots factory (flags=0x3FFF = all 14 scalar slots) ────────────

/**
 * cmOperatorCtor_D3B0_w @ 0x8217D3B0 | size: 0x120
 *
 * Creates a cmAction that samples all 14 scalar camera output slots.
 * Dirty flags 0x3FFF = all slots 0-13.
 */
// cmOperatorCtor_D3B0_w @ 0x8217D3B0
void* cmOperatorCtor_CamActionAllSlots(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)atSingleton_9728_2h, 16383);
}

// ── Camera 2-float sampler factory (flags=0x7, different sampler) ────────────

/**
 * cmOperatorCtor_D4D0_w @ 0x8217D4D0 | size: 0x120
 *
 * Creates a cmAction that samples 2 floats from ports 0 and 1, checking
 * port status and writing to camera output slots 0 and 1.
 * Uses cmSampleCamActions_HeadingAndFOV as the action sampler.
 * Dirty flags 0x7 = base position slots.
 */
// cmOperatorCtor_D4D0_w @ 0x8217D4D0
void* cmOperatorCtor_CamAction2Float(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_HeadingAndFOV, 7);
}

/**
 * cmOperatorCtor_D5F0_w @ 0x8217D5F0 | size: 0x120
 *
 * Creates a cmAction that samples camera rotation (pitch + yaw).
 * Uses cmSampleCamActions_Rotation as the action sampler.
 * Dirty flags 0x3 = slots 0, 1.
 */
// cmOperatorCtor_D5F0_w @ 0x8217D5F0
void* cmOperatorCtor_CamActionRotation_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_Rotation, 3);
}

/**
 * cmOperatorCtor_D710_w @ 0x8217D710 | size: 0x120
 *
 * Creates a cmAction that samples camera base position parameters (XYZ).
 * Uses cmSampleCamActions_BaseXYZ as the action sampler.
 * Dirty flags 0x7 = slots 0, 1, 2.
 */
// cmOperatorCtor_D710_w @ 0x8217D710
void* cmOperatorCtor_CamActionBaseXYZ_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_BaseXYZ, 7);
}

/**
 * cmOperatorCtor_D830_w @ 0x8217D830 | size: 0x120
 *
 * Creates a cmAction that samples the camera field of view.
 * Uses cmSampleCamActions_FOV as the action sampler.
 * Dirty flags 0x4 = slot 2.
 */
// cmOperatorCtor_D830_w @ 0x8217D830
void* cmOperatorCtor_CamActionFOV_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_FOV, 4);
}

/**
 * cmOperatorCtor_D950_w @ 0x8217D950 | size: 0x120
 *
 * Creates a cmAction that samples camera base position parameters (XYZ).
 * Uses cmSampleCamActions_Orientation as the action sampler.
 * Dirty flags 0x7 = slots 0, 1, 2.
 */
// cmOperatorCtor_D950_w @ 0x8217D950
void* cmOperatorCtor_CamActionBaseXYZ_C(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_Orientation, 7);
}

/**
 * cmOperatorCtor_DA70_w @ 0x8217DA70 | size: 0x120
 *
 * Creates a cmAction that samples the camera look-at target position.
 * Uses cmSampleCamActions_LookAtTarget as the action sampler.
 * Dirty flags 0x38 = slots 3, 4, 5.
 */
// cmOperatorCtor_DA70_w @ 0x8217DA70
void* cmOperatorCtor_CamActionLookAtTarget_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_LookAtTarget, 56);
}

/**
 * cmOperatorCtor_DB90_w @ 0x8217DB90 | size: 0x120
 *
 * Creates a cmAction that samples camera orientation (vec4 + angle).
 * Uses cmSampleCamActions_9BD8_g as the action sampler.
 * Dirty flags 0x3C0 = slots 6, 7, 8, 9.
 */
// cmOperatorCtor_DB90_w @ 0x8217DB90
void* cmOperatorCtor_CamActionOrientation_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_9BD8_g, 960);
}

/**
 * cmOperatorCtor_DCB0_w @ 0x8217DCB0 | size: 0x120
 *
 * Creates a cmAction that samples secondary camera orientation.
 * Uses cmSampleCamActions_9D80_g as the action sampler.
 * Dirty flags 0x3C00 = slots 10, 11, 12, 13.
 */
// cmOperatorCtor_DCB0_w @ 0x8217DCB0
void* cmOperatorCtor_CamActionSecondaryOrientation_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_9D80_g, 15360);
}

/**
 * cmOperatorCtor_DDD0_w @ 0x8217DDD0 | size: 0x120
 *
 * Creates a cmAction that samples the camera look-at target position.
 * Uses cmSampleCamActions_A060_g as the action sampler.
 * Dirty flags 0x38 = slots 3, 4, 5.
 */
// cmOperatorCtor_DDD0_w @ 0x8217DDD0
void* cmOperatorCtor_CamActionLookAtTarget_C(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_A060_g, 56);
}

/**
 * cmOperatorCtor_DEF0_w @ 0x8217DEF0 | size: 0x120
 *
 * Creates a cmAction that samples the camera look-at target position.
 * Uses cmSampleCamActions_A238_g as the action sampler.
 * Dirty flags 0x38 = slots 3, 4, 5.
 */
// cmOperatorCtor_DEF0_w @ 0x8217DEF0
void* cmOperatorCtor_CamActionLookAtTarget_D(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_A238_g, 56);
}

/**
 * cmOperatorCtor_E010_w @ 0x8217E010 | size: 0x120
 *
 * Creates a cmAction that samples all 14 scalar camera output slots.
 * Uses cmSampleCamActions_A488_g as the action sampler.
 * Dirty flags 0x3FFF = all slots 0-13.
 */
// cmOperatorCtor_E010_w @ 0x8217E010
void* cmOperatorCtor_CamActionAllSlots_B(void* callerArg) {
    return cmOperatorCtor_CreateCamAction(callerArg, (void*)cmSampleCamActions_A488_g, 16383);
}
