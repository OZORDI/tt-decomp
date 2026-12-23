/**
 * pong_player_resource.cpp — making a player from its resource file and taking it apart
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"

#include <initializer_list>
#include <new>

#include "ai_player.hpp"
#include "pong_hit_timing.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/network/pong_remote_player.hpp"
#include "graphics/fx_body_springs.hpp"
#include "graphics/fx_effects.hpp"
#include "graphics/fx_reticle.hpp"
#include "graphics/fx_strings.hpp"
#include "rage/data/resource_map.hpp"

using namespace pongGuest;

extern "C" void rage_free(void* memory);                                    // @ 0x820C00C0
extern void game_FBD8(void* hairGroup, const rage::ResourceMap& map);       // @ 0x820FFBD8  constructor of an fxHairGroup in a resource

namespace {

constexpr uint32_t kDatBaseVtable       = 0x820276C4;
constexpr uint32_t kMessageSinkVtable   = 0x82027B34;
constexpr uint32_t kPlayerVtables[3]    = {0x8203A43C, 0x8203A46C, 0x8203A47C};
constexpr uint32_t kSwingTrackerVtable  = 0x8203A824;
constexpr uint32_t kShaderParamsVtable  = 0x8203A8F8;
constexpr uint32_t kTrailVtable         = 0x8206ACDC;

/** The members of pongRenderable. */
struct RenderableView {
    uint32_t m_pVtable;     // +0x00
    float    m_sortKey;     // +0x04
    uint32_t m_unk08;       // +0x08
    int32_t  m_lightGroup;  // +0x0C

    void Clear() {
        m_sortKey    = 0.0f;
        m_unk08      = 0;
        m_lightGroup = -1;
    }
};

void SetVtables(pongPlayer* player) {
    FieldAt<uint32_t>(player, 0) = kPlayerVtables[0];
    FieldAt<uint32_t>(player, 4) = kPlayerVtables[1];
    FieldAt<uint32_t>(player, 8) = kPlayerVtables[2];
}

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
    if (member != nullptr) {
        CallVirtual(member, 0, 1);
    }
    member = nullptr;
}

template <typename T>
void FreeMember(T*& member) {
    rage_free(member);
    member = nullptr;
}

} // namespace

/** pongPlayer_PlaceResource @ 0x82198BA0 | size: 0x4A8 (was game_8BA0). Constructor of a player in a resource. */
pongPlayer* pongPlayer_PlaceResource(pongPlayer* player, const rage::ResourceMap* loaded) {
    const rage::ResourceMap& map = *loaded;
    static_cast<RenderableView*>(static_cast<void*>(&player->m_pCreature))->Clear();
    SetVtables(player);
    new (&player->_pad1F8) pongHitTiming;
    player->m_unk17E8 = 0.0f;
    player->m_unk17EC = 0;
    rage::Relocate(player->m_pAccessories, map);
    reinterpret_cast<plrSwingLogic*>(&player->_pad185C)->Construct();
    player->m_deferredCall.m_isPending = 0;
    player->m_deferredCall.m_argument  = nullptr;
    player->m_deferredCall.m_function  = nullptr;

    PlaceMember(player->m_pOpponent, map, [&](pongPlayer* creature) {
        reinterpret_cast<pongCreature*>(creature)->Restore(map);
    });
    PlaceMember(player->m_pActionState, map, [&](void* ai) { static_cast<aiPlayer*>(ai)->PlaceResource(map); });
    PlaceMember(player->m_pMessageHandler, map, [](void* remote) { new (remote) pongRemotePlayer; });
    PlaceMember(player->m_pSwingTracker, map, [](void* object) {
        pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(object);
        FieldAt<uint32_t>(tracker, 0) = kSwingTrackerVtable;
        tracker->m_gridA.Construct();
        tracker->m_gridB.Construct();
    });
    rage::Relocate(player->m_pServeMeter, map);
    PlaceMember(player->m_pStrings, map, [&](fxStringGroup* strings) { strings->PlaceResource(map); });
    PlaceMember(player->m_pHair, map, [&](void* hair) { game_FBD8(hair, map); });
    PlaceMember(player->m_pBoobs, map, [&](fxBoobs* boobs) { boobs->PlaceResource(map); });
    PlaceMember(player->m_pReticle, map, [&](fxReticle* reticle) { new (reticle) fxReticle(map); });
    PlaceMember(player->m_pShaderParams, map, [&](pongPlayerShaderParams* params) {
        FieldAt<uint32_t>(params, 0) = kShaderParamsVtable;
        rage::Relocate(params->m_player, map);
    });
    for (int i = 0; i < player->m_accessoryCount; ++i) {
        uint32_t& accessory = player->m_pAccessories[i];
        rage::Relocate(accessory, map);
        if (accessory != 0) {
            GuestPtr<fxBoneSpringAnim>(accessory)->PlaceResource(map);
        }
    }
    for (void*& trail : player->m_pCreatureSlots) {
        PlaceMember(trail, map, [](void* object) {
            static_cast<RenderableView*>(object)->Clear();
            FieldAt<uint32_t>(object, 0) = kTrailVtable;
            static_cast<fxBallTrail*>(object)->fxBallTrail::Reset();
        });
    }
    return player;
}

/** pongPlayer_Destruct @ 0x8218B410 | size: 0x2E0. Destructor without the freeing of the memory. */
void pongPlayer_Destruct(pongPlayer* player) {
    constexpr uint32_t kAveragerVtable   = 0x8203A910;
    constexpr uint32_t kAveragerVtable20 = 0x8203A91C;  // of the ones with fewer samples

    SetVtables(player);
    DeleteMember(player->m_pOpponent);
    DeleteMember(player->m_pShaderParams);
    DeleteMember(player->m_pReticle);
    for (int i = 0; i < player->m_accessoryCount; ++i) {
        uint32_t& accessory = player->m_pAccessories[i];
        if (accessory != 0) {
            CallVirtual(GuestPtr<void>(accessory), 0, 1);
        }
        player->m_pAccessories[i] = 0;
    }
    DeleteMember(player->m_pBoobs);
    DeleteMember(player->m_pSwingTracker);
    DeleteMember(player->m_pActionState);
    DeleteMember(player->m_pMessageHandler);
    FreeMember(player->m_pServeMeter);
    DeleteMember(player->m_pStrings);
    DeleteMember(player->m_pHair);
    for (void*& trail : player->m_pCreatureSlots) {
        FreeMember(trail);
    }

    // The members and the base classes.
    FieldAt<uint32_t>(player, 0x185C) = kDatBaseVtable;
    if (FieldAt<uint16_t>(player, 0x181A) != 0) {           // capacity of m_pAccessories
        rage_free(player->m_pAccessories);
    }
    for (const int offset : {0x1714, 0xE70, 0xDA4}) {
        FieldAt<uint32_t>(player, offset) = kAveragerVtable20;
    }
    for (const int offset : {0x1328, 0xF3C, 0x9C0, 0x5DC, 0x1F8}) {
        FieldAt<uint32_t>(player, offset) = kAveragerVtable;
    }
    FieldAt<uint32_t>(player, 4) = kMessageSinkVtable;
    FieldAt<uint32_t>(player, 0) = kDatBaseVtable;
}
