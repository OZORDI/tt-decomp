/**
 * pong_creature_replay.cpp - pongCreature in replays, emotes and larger than life
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_creature.hpp"

#include "anim/pcr_face_anim_blender.hpp"
#include "game/data/player_slots.hpp"
#include "game/player/pong_blender.hpp"
#include "game/player/pong_player_internal.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_level.hpp"
#include "pong_mover.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/camera/replay_data.hpp"

using namespace pongGuest;

extern "C" const float g_identityMatrix[16];     // @ 0x825CB800
extern void* g_pPhLevel;               // @ 0x826065E4  the physics level
extern uint8_t g_phBoundTypeDescriptor[];  // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t g_phBoundCompositeTypeDescriptor[];  // @ 0x825D2C94  type descriptor of rage::phBoundComposite

extern void  pongCreature_RequestTeleport(pongCreature* creature, const char* caller, const float* matrix, bool resetSimulated,
                                          bool immediate, bool skipInstance);             // @ 0x820C7CE8
extern void  ph_BuildRotationMatrixY(void* outMatrix, float angle);              // @ 0x820C3F98
extern void  Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);      // @ 0x820C3BC8
extern void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType,
                              int isReference);                                      // @ 0x82430978  __RTDynamicCast

namespace {

constexpr float kPi = 3.14159274f;           // @ 0x82079B30
constexpr float kRadiusForEmotes = 2.0f;     // @ 0x8202D184

}  // namespace

/**
 * game_56B0 @ 0x820C56B0 | size: 0xCC
 *
 * Makes the sphere around the bound large enough for every pose and tells the
 * physics level about it.
 */
void game_56B0(void* creaturePtr) {
    const pongCreature* const creature = static_cast<const pongCreature*>(creaturePtr);
    if (!creature->m_type->m_unk18)
        return;
    pongCreatureInst* const instance = creature->m_instance;
    CallVirtual<void>(instance, 41, 1);
    void* const archetype = ReadGuestPtr<void>(instance, 0x04);
    FieldAt<int32_t>(archetype, 0x10) = 8;
    FieldAt<int32_t>(archetype, 0x14) = -1;

    void* const bound = ReadGuestPtr<void>(archetype, 0x0C);
    const float previousRadius = FieldAt<float>(bound, 0x08);
    void* const composite = rage_DynamicCast(bound, 0, g_phBoundTypeDescriptor, g_phBoundCompositeTypeDescriptor, 0);
    FieldAt<float>(composite, 0x08) = kRadiusForEmotes;
    static_cast<rage::phLevelNew*>(g_pPhLevel)->UpdateRadius(FieldAt<uint16_t>(instance, 0x08), previousRadius);
}
