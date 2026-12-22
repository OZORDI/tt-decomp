/**
 * cm_object_factories.cpp — Factories of game objects: allocate from the current thread's heap and construct
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_factory_support.hpp"

#include "game/drill/drill_config.hpp"

// Constructors that belong to other modules.
extern "C" {
void* atSingleton_9560_2hr(void* mem);
void* phJoint3Dof_8BE8_fw(void* mem);
void* ph_ctor_01D0(void* mem);
void* atSingleton_2560_2hr(void* mem);
void* phJoint3Dof_AA28_w(void* mem);
void* ph_ctor_FEC8(void* mem);
void* atSingleton_E050_2hr(void* mem);
void* ph_ctor_FB70(void* mem);
void* ph_09B8(void* mem);
void* atSingleton_B358_p46(void* mem);
void* ph_ctor_97F0(void* mem);
void* ke_6E80(void* mem, void* a1, void* a2, void* a3);
void* pongNetMessageHolder_89B8_w(void* mem, void* a1);
}

// ── pongInlineCinematics factory ─────────────────────────────────────────────

/**
 * cmOperatorCtor_94C0_w @ 0x821694C0 | size: 0x64
 *
 * Allocates 12512 bytes and constructs a pongInlineCinematics object.
 */
void* cmOperatorCtor_pongInlineCinematics() {
    void* mem = cmOperatorCtor_Allocate(12512);
    if (mem != nullptr) {
        return atSingleton_9560_2hr(mem);
    }
    return nullptr;
}

// ── plrPlayerMgr factory ─────────────────────────────────────────────────────

/**
 * cmOperatorCtor_8B80_w @ 0x82188B80 | size: 0x64
 *
 * Allocates 300 bytes and constructs a plrPlayerMgr object.
 */
void* cmOperatorCtor_plrPlayerMgr() {
    void* mem = cmOperatorCtor_Allocate(300);
    if (mem != nullptr) {
        return phJoint3Dof_8BE8_fw(mem);
    }
    return nullptr;
}

// ── gdCrData factory ─────────────────────────────────────────────────────────

/**
 * cmOperatorCtor_0AF0_w @ 0x821D0AF0 | size: 0x64
 *
 * Allocates 368 bytes and constructs a gdCrData object.
 */
void* cmOperatorCtor_gdCrData() {
    void* mem = cmOperatorCtor_Allocate(368);
    if (mem != nullptr) {
        return ph_ctor_01D0(mem);
    }
    return nullptr;
}

// ── gdCharPlayerBias factory ─────────────────────────────────────────────────

/**
 * cmOperatorCtor_2878_w @ 0x821D2878 | size: 0x64
 *
 * Allocates 160 bytes and constructs a gdCharPlayerBias object.
 */
void* cmOperatorCtor_gdCharPlayerBias() {
    void* mem = cmOperatorCtor_Allocate(160);
    if (mem != nullptr) {
        return atSingleton_2560_2hr(mem);
    }
    return nullptr;
}

// ── gdLevelData factory ──────────────────────────────────────────────────────

/**
 * cmOperatorCtor_AE88_w @ 0x821DAE88 | size: 0x64
 *
 * Allocates 5936 bytes and constructs a gdLevelData object.
 */
void* cmOperatorCtor_gdLevelData() {
    void* mem = cmOperatorCtor_Allocate(5936);
    if (mem != nullptr) {
        return phJoint3Dof_AA28_w(mem);
    }
    return nullptr;
}

// ── gdNetData factory ────────────────────────────────────────────────────────

/**
 * cmOperatorCtor_0030_w @ 0x821F0030 | size: 0x64
 *
 * Allocates 144 bytes and constructs a gdNetData object.
 */
void* cmOperatorCtor_gdNetData() {
    void* mem = cmOperatorCtor_Allocate(144);
    if (mem != nullptr) {
        return ph_ctor_FEC8(mem);
    }
    return nullptr;
}

// ── gdPlyrLimits factory ─────────────────────────────────────────────────────

/**
 * cmOperatorCtor_E338_w @ 0x8220E338 | size: 0x64
 *
 * Allocates 148 bytes and constructs a gdPlyrLimits object.
 */
void* cmOperatorCtor_gdPlyrLimits() {
    void* mem = cmOperatorCtor_Allocate(148);
    if (mem != nullptr) {
        return atSingleton_E050_2hr(mem);
    }
    return nullptr;
}

// ── lvlLevelMgr factory ──────────────────────────────────────────────────────

/**
 * cmOperatorCtor_FDC0_w @ 0x8223FDC0 | size: 0x64
 *
 * Allocates 100 bytes and constructs a lvlLevelMgr object.
 */
void* cmOperatorCtor_lvlLevelMgr() {
    void* mem = cmOperatorCtor_Allocate(100);
    if (mem != nullptr) {
        return ph_ctor_FB70(mem);
    }
    return nullptr;
}

// ── gmBallNode factory ───────────────────────────────────────────────────────

/**
 * cmOperatorCtor_0950_w @ 0x82280950 | size: 0x64
 *
 * Allocates 336 bytes and constructs a gmBallNode object.
 */
void* cmOperatorCtor_gmBallNode() {
    void* mem = cmOperatorCtor_Allocate(336);
    if (mem != nullptr) {
        return ph_09B8(mem);
    }
    return nullptr;
}

// ── pongCharViewContext factory ──────────────────────────────────────────────

/**
 * cmOperatorCtor_A598_w @ 0x8230A598 | size: 0x64
 *
 * Allocates 388 bytes and constructs a pongCharViewContext object.
 */
void* cmOperatorCtor_pongCharViewContext() {
    void* mem = cmOperatorCtor_Allocate(388);
    if (mem != nullptr) {
        return atSingleton_B358_p46(mem);
    }
    return nullptr;
}

// @ 0x8260660D — flag byte

// ── fxLightShaftTune factory ─────────────────────────────────────────────────

/**
 * cmOperatorCtor_9978_w @ 0x82379978 | size: 0x64
 *
 * Allocates 192 bytes and constructs an fxLightShaftTune object.
 */
void* cmOperatorCtor_fxLightShaftTune() {
    void* mem = cmOperatorCtor_Allocate(192);
    if (mem != nullptr) {
        return ph_ctor_97F0(mem);
    }
    return nullptr;
}

// ── fragDrawable pass-through factory ────────────────────────────────────────

/**
 * cmOperatorCtor_4B68_w @ 0x82154B68 | size: 0x74
 *
 * Allocates 228 bytes and constructs a fragDrawable object,
 * forwarding 4 arguments to the init function.
 */
void* cmOperatorCtor_fragDrawable(void* a1, void* a2, void* a3) {
    void* mem = cmOperatorCtor_Allocate(228);
    if (mem != nullptr) {
        return ke_6E80(mem, a1, a2, a3);
    }
    return nullptr;
}

// ── pongNetMessageHolder pass-through factory ────────────────────────────────

/**
 * cmOperatorCtor_8BD0_w @ 0x82158BD0 | size: 0x78
 *
 * Allocates 24 bytes and constructs a pongNetMessageHolder object,
 * forwarding 2 arguments to the init function.
 */
void* cmOperatorCtor_pongNetMessageHolder(void* a1) {
    void* mem = cmOperatorCtor_Allocate(24);
    if (mem != nullptr) {
        return pongNetMessageHolder_89B8_w(mem, a1);
    }
    return nullptr;
}

// ── gdDrillSoftShotData factory ──────────────────────────────────────────────

/** cmOperatorCtor_F088_w @ 0x821DF088 | size: 0xa4 */
void* cmOperatorCtor_gdDrillSoftShotData() {
    return cmCreateOperator<gdDrillSoftShotData>();
}
