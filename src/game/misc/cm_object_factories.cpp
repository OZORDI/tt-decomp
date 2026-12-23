/**
 * cm_object_factories.cpp — Factories of game objects: allocate from the current thread's heap and construct
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/data/player_slots.hpp"
#include "cm_factory_support.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/drill/drill_config.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "graphics/fx_light_shaft_tune.hpp"

// ── plrPlayerMgr factory ─────────────────────────────────────────────────────

/**
 * cmOperatorCtor_8B80_w @ 0x82188B80 | size: 0x64
 *
 * Allocates 300 bytes and constructs a plrPlayerMgr object.
 */
void* cmOperatorCtor_plrPlayerMgr() {
    void* mem = cmOperatorCtor_Allocate(300);
    if (mem != nullptr) {
        return static_cast<plrPlayerMgr*>(mem)->Construct();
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
        return static_cast<lvlLevelMgr*>(mem)->Construct();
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
        return static_cast<gmBallNode*>(mem)->Construct();
    }
    return nullptr;
}

// ── fxLightShaftTune factory ─────────────────────────────────────────────────

/** cmOperatorCtor_9978_w @ 0x82379978 | size: 0x64 */
void* cmOperatorCtor_fxLightShaftTune() {
    return cmCreateOperator<fxLightShaftTune>();
}

// ── gdDrillSoftShotData factory ──────────────────────────────────────────────

/** cmOperatorCtor_F088_w @ 0x821DF088 | size: 0xa4 */
void* cmOperatorCtor_gdDrillSoftShotData() {
    return cmCreateOperator<gdDrillSoftShotData>();
}
