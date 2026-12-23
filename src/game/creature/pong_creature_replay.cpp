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

using namespace pongGuest;

extern "C" const float g_identityMatrix[16];     // @ 0x825CB800
extern void*   g_pPhLevel;             // @ 0x826065E4  the physics level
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

/** Place of a player in the data of a replay. */
struct ReplayPlace {
    uint8_t m_pad00[0x10];   // +0x00
    float   m_position[4];   // +0x10
    float   m_unk20;         // +0x20  0 to 1; goes to the view of the player
};
const ReplayPlace* ReplayPlaceOf(int32_t playerIndex) {
    return &FieldAt<ReplayPlace>(GuestPtr<void>(g_pReplayMgr), (playerIndex == 0 ? 0x11370 : 0x1BC70) + 0xA8D0);
}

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

/**
 * pongCreature_ReplayStarting_5780 @ 0x820C5780 | size: 0x138
 *
 * Puts the creature where the replay begins, facing the table.
 */
void pongCreature_ReplayStarting_5780(void* creaturePtr, int skipInstance) {
    pongCreature* const creature = static_cast<pongCreature*>(creaturePtr);
    const ReplayPlace* const place = ReplayPlaceOf(creature->m_playerIndex);

    alignas(16) phMat44 matrix = *reinterpret_cast<const phMat44*>(g_identityMatrix);
    if (place->m_position[2] < 0.0f) {
        alignas(16) phMat44 turn;
        ph_BuildRotationMatrixY(&turn, kPi);
        Matrix_MultiplyColumns(&matrix, &turn);
    }
    matrix.row[3] = *reinterpret_cast<const phVec4*>(place->m_position);

    gdCharEmotionManager::Player& player = g_pCharEmotionManager->m_players[creature->m_playerIndex];
    player.m_sweatBeforeReplay = player.m_sweat;
    player.m_sweat = ClampToRange(place->m_unk20, 0.0f, 1.0f);
    pongCreature_RequestTeleport(creature, "pongCreature::ReplayStarting", &matrix.row[0].x, true, false, skipInstance);
}

/**
 * pongCreature_StartEmote @ 0x820C7530 | size: 0x360
 *
 * Plays the clip of g_creatureAnimationRequests. Without a place in the
 * request the creature goes to where the clip starts, on its side of the table.
 */
void pongCreature_StartEmote(void* creaturePtr, int resetSimulated) {
    pongCreature* const creature = static_cast<pongCreature*>(creaturePtr);
    const CreatureAnimationRequest& request = g_creatureAnimationRequests[creature->m_playerIndex];
    const char* const clipName = request.m_clipName;
    if (!clipName) {
        nop_8240E6D0("pongCreature::StartEmote() - specify an animation before starting to play");
        return;
    }
    const pongAnimationInfo* const info = pongCreatureType_FindAnimation(creature->m_type, clipName);
    AnimClip* const clip = info ? info->m_clip : nullptr;
    if (!clip) {
        nop_8240E6D0("pongCreature::StartEmote() - trying to play nonexistent anim '%s'", clipName);
        return;
    }

    const bool isIdentity = Matrix_IsIdentity(&request.m_matrix[0][0]) != 0;
    alignas(16) phMat44 matrix = *reinterpret_cast<const phMat44*>(request.m_matrix);
    if (isIdentity) {
        AnimDofQuaternion rotation(kAnimDofMoverRotation, 0);
        AnimDofVector3 translation(kAnimDofMoverTranslation, 0);
        AnimClip_SampleDof(clip, 0.0f, &rotation);
        AnimClip_SampleDof(clip, 0.0f, &translation);
        Quat_ToMatrix(&matrix.row[0].x, rotation.m_value);
        matrix.row[3] = *reinterpret_cast<const phVec4*>(translation.m_value);
        if (!MatchSlots()->m_unk40[creature->m_playerIndex])
            Matrix_RotateYHalfTurn(&matrix.row[0].x);
    }
    const void* const character = plrPlayerMgr_GetCharData(g_pGameData, creature->m_playerIndex);
    nop_8240E6D0("pongCreature::StartEmote() - '%s' playing '%s' anim at (%.2f, %.2f, %.2f)",
                 ReadGuestPtr<char>(ReadGuestPtr<void>(character, 0x2C), 0x10), clipName, matrix.row[3].x,
                 matrix.row[3].y, matrix.row[3].z);

    pongPlayerState* const blender = static_cast<pongPlayerState*>(creature->m_animBlock);
    const float startTime = request.m_startTime;
    alignas(16) phVec4 motion;
    motion.x = motion.y = motion.z = 0.0f;
    if (CallVirtual<bool>(blender->m_pCreatureState, 5, clip, &motion, startTime) && blender->m_unk084)
        GuestPtr<pcrFaceAnimBlender>(blender->m_unk084)->StartEmote(clip->m_name, startTime);

    creature->m_unkE6 = 1;
    if (request.m_startTime > 0.0f) {
        const phVec4 local = motion;
        motion.x = matrix.row[0].x * local.x + (matrix.row[2].x * local.z + matrix.row[1].x * local.y);
        motion.y = matrix.row[0].y * local.x + (matrix.row[2].y * local.z + matrix.row[1].y * local.y);
        motion.z = matrix.row[0].z * local.x + (matrix.row[2].z * local.z + matrix.row[1].z * local.y);
        matrix.row[3] = matrix.row[3] + motion;
    }
    pongCreature_RequestTeleport(creature, "pongCreature::StartEmote", &matrix.row[0].x, resetSimulated, true, false);
}
