/**
 * xact2_effect_buses.hpp — submix voices for the effects listed in $/audio/effects.list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "xact2_effects.hpp"
#include "xact2_system.hpp"

namespace rage {

extern xaudEffectChain g_xact2MasteringChain;      // @ 0x825EE288
extern bool            g_xact2HasMasteringEffect;  // @ 0x82606470

void xact2InitMasteringEffect();                  // @ 0x821AC0B0
void xact2LoadEffects();                          // @ 0x821AC228
void xact2CreateGlobalEffect(const char* pName);  // @ 0x821AC628

}  // namespace rage
