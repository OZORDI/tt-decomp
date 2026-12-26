/**
 * host_lights.hpp — the fog, the beams and the lamps of the level for the effects of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Takes them out of the objects of the game, with the same settings.
 */
#pragma once

#include "platform/apple/metal_effects.hpp"

/** What this camera can see. Stays as it is until the next call. */
const metal::effects::Air* hostLights_Collect(const metal::effects::Camera& camera);
