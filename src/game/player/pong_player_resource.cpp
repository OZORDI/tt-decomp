/**
 * pong_player_resource.cpp — making a player from its resource file and taking it apart
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"
#include "game/creature/fx_hair.hpp"

#include <initializer_list>
#include <new>

#include "ai_player.hpp"
#include "pong_hit_timing.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/network/pong_remote_player.hpp"
#include "graphics/fx_body_springs.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_reticle.hpp"
#include "graphics/fx_strings.hpp"
#include "rage/data/resource_map.hpp"

using namespace pongGuest;

extern "C" void rage_free(void* memory);                                    // @ 0x820C00C0

namespace {

/** Moves a pointer to an object and finishes the object with place(object). */
template <typename T, typename Place>
void PlaceMember(T*& member, const rage::ResourceMap& map, Place place) {
    rage::Relocate(member, map);
    if (member != nullptr) {
        place(member);
    }
}

template <typename T>
void DeleteMember(T*& member) {
    delete member;
    member = nullptr;
}

template <typename T>
void FreeMember(T*& member) {
    rage_free(member);
    member = nullptr;
}

} // namespace

/** pongPlayer::pongPlayer @ 0x82198BA0 | size: 0x4A8 (was game_8BA0). For a player in a resource. */
pongPlayer::pongPlayer(const rage::ResourceMap& map) {
    m_serveLockTime = 0.0f;
    m_serveLockReason = 0;
    rage::Relocate(m_pAccessories, map);
    m_isServeStarted.m_isPending = 0;
    m_isServeStarted.m_argument = nullptr;
    m_isServeStarted.m_function = nullptr;

    PlaceMember(m_creature, map, [&](pongCreature* creature) {
        new (creature) pongCreature(map);
    });
    PlaceMember(m_pActionState, map, [&](aiPlayer* ai) { new (ai) aiPlayer(map); });
    PlaceMember(m_pMessageHandler, map, [](pongRemotePlayer* remote) { new (remote) pongRemotePlayer; });
    PlaceMember(m_pSwingTracker, map, [](pongSwingTracker* tracker) {
        new (tracker) pongSwingTracker;
        tracker->m_gridA.Construct();
        tracker->m_gridB.Construct();
    });
    rage::Relocate(m_pServeMeter, map);
    PlaceMember(m_pStrings, map, [&](fxStringGroup* strings) { new (strings) fxStringGroup(map); });
    PlaceMember(m_pHair, map, [&](fxHairGroup* hair) { new (hair) fxHairGroup(map); });
    PlaceMember(m_pBoobs, map, [&](fxBoobs* boobs) { new (boobs) fxBoobs(map); });
    PlaceMember(m_pReticle, map, [&](fxReticle* reticle) { new (reticle) fxReticle(map); });
    PlaceMember(m_pShaderParams, map, [&](pongPlayerShaderParams* params) {
        new (params) pongPlayerShaderParams;
        rage::Relocate(params->m_player, map);
    });
    for (int i = 0; i < m_accessoryCount; ++i) {
        PlaceMember(m_pAccessories[i], map, [&](fxBoneSpringAnim* accessory) { new (accessory) fxBoneSpringAnim(map); });
    }
    for (fxTrail*& trail : m_pTrails) {
        rage::RelocateObject(trail, map);
    }
}

/** pongPlayer::~pongPlayer @ 0x8218B410 | size: 0x2E0, deleting destructor [0] @ 0x8218B3C0 */
pongPlayer::~pongPlayer() {
    DeleteMember(m_creature);
    DeleteMember(m_pShaderParams);
    DeleteMember(m_pReticle);
    for (int i = 0; i < m_accessoryCount; ++i) {
        DeleteMember(m_pAccessories[i]);
    }
    DeleteMember(m_pBoobs);
    DeleteMember(m_pSwingTracker);
    DeleteMember(m_pActionState);
    DeleteMember(m_pMessageHandler);
    FreeMember(m_pServeMeter);
    DeleteMember(m_pStrings);
    DeleteMember(m_pHair);
    for (fxTrail*& trail : m_pTrails) {
        FreeMember(trail);
    }
    if (m_accessoryCapacity != 0) {
        rage_free(m_pAccessories);
    }
}
