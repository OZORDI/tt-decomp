/**
 * frag_events.hpp — parameters for the events of breakable objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "rage/event/evt_player.hpp"

namespace rage {

struct fragInst;

// Assignments of a value to a rage::atAny (see rage/memory/holder.h), given as the
// address of its holder. A holder that is there is taken to be of the same type.
void phAny_SetVector(uint32_t* any, const phVec4* value);       // @ 0x82121710
void phAny_SetFloat(uint32_t* any, const float* value);         // @ 0x821217E0
void phAny_SetFragInst(uint32_t* any, const uint32_t* value);   // @ 0x821218A8
void phAny_SetInt(uint32_t* any, const int32_t* value);         // @ 0x82121970
void phAny_SetInst(uint32_t* any, const uint32_t* value);       // @ 0x82121A38
void phAny_SetMatrix(uint32_t* any, const uint32_t* value);     // @ 0x8212ABC8

/** Place of a parameter in a player. The list says where each of all parameters is among its own. */
inline uint32_t* evtPlayer_GetParameter(evtPlayerLayout* player, int32_t number) {
    const evtParameterListLayout* list = phGuestPtr<const evtParameterListLayout>(player->m_pParameterSource);
    return phGuestPtr<uint32_t>(player->m_parameters.m_pItems) + phGuestPtr<const int32_t>(list->m_pPlaces)[number];
}

}  // namespace rage

// Numbers of the parameters. The names say what the objects here put in.
extern int32_t g_matrixEventParameter;  // @ 0x825F33C8
// of a break
extern "C" int32_t g_positionEventParameter;   // @ 0x825EB2A8
extern "C" int32_t g_childEventParameter;      // @ 0x825EB2B0
extern "C" int32_t g_instEventParameter;       // @ 0x825EB2DC  fragInst
extern "C" int32_t g_otherInstEventParameter;  // @ 0x825EB2E0  phInst
// of a collision
extern "C" int32_t g_hitVelocityEventParameter;      // @ 0x825EB2A4
extern "C" int32_t g_hitDamageEventParameter;        // @ 0x825EB2AC
extern "C" int32_t g_hitElementEventParameter;       // @ 0x825EB2B4
extern "C" int32_t g_hitInstEventParameter;          // @ 0x825EB2B8  fragInst
extern "C" int32_t g_hitNormalEventParameter;        // @ 0x825EB2BC
extern "C" int32_t g_hitPositionEventParameter;      // @ 0x825EB2C0
extern "C" int32_t g_hitHealthEventParameter;        // @ 0x825EB2C4  after the hit
extern "C" int32_t g_hitPartEventParameter;          // @ 0x825EB2C8
extern "C" int32_t g_hitOtherInstEventParameter;     // @ 0x825EB2CC  phInst
extern "C" int32_t g_hitOtherElementEventParameter;  // @ 0x825EB2D0
extern "C" int32_t g_hitSpeedEventParameter;         // @ 0x825EB2D4
extern "C" int32_t g_hitOldHealthEventParameter;     // @ 0x825EB2D8
extern "C" int32_t g_hitOtherPartEventParameter;     // @ 0x825EB2E4

extern uint32_t g_continuousEventParameters[5];  // @ 0x82619B80  rage::evtParameterListLayout
