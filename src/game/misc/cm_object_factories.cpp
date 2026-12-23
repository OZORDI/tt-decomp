/**
 * cm_object_factories.cpp — Factories of game objects: allocate from the current thread's heap and construct
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_factory_support.hpp"
#include "game/drill/drill_config.hpp"
#include "graphics/fx_light_shaft_tune.hpp"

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
