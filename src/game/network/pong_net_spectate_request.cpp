/**
 * pong_net_spectate_request.cpp — looking for a player to watch
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_spectate_request.hpp"

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_spectator_client.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

// Type descriptors for rlEvent_Init
extern const uint8_t lbl_825DEE1C[];          // @ 0x825DEE1C — LogicNetworkClient
extern const uint8_t lbl_825DEE40[];          // @ 0x825DEE40 — SpectatorNetworkClient
}
extern void* g_pShell;                        // @ 0x825EAB30  the game loop

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);

namespace pongnet {

SpectateRequest g_spectateRequest = {{SpectateRequest::kNotAsked, SpectateRequest::kNotAsked}, -1, 0, 0};   // @ 0x825D1754
int32_t g_spectateRequestUsers = 0;   // @ 0x826066BC

namespace {

/** Tells a player that this machine wants to watch his match. @ 0x823A8290 */
void SendConnectRequest(int session, int index) {
    const PooledMessage<SpectatorConnectRequest> message;
    if (void* gamer = GetSessionGamer(session, index)) {
        SendReliableMessage(FindGamerConnection(gamer), *message);
    }
}

} // namespace

SpectateRequest* SpectateRequest::Begin(int32_t match) {
    ++g_spectateRequestUsers;
    g_spectateRequest.m_states[0] = kNotAsked;
    g_spectateRequest.m_states[1] = kNotAsked;
    g_spectateRequest.m_match = match;
    g_spectateRequest.m_deadline = 0;
    g_spectateRequest.m_flags |= kIsTimedOut;
    return &g_spectateRequest;
}

void SpectateRequest::End(SpectateRequest*& request) {
    if (request != nullptr) {
        request = nullptr;
        --g_spectateRequestUsers;
    }
}

bool SpectateRequest::Answer(State answer, const char* text) {
    for (int i = 0; i < kPlayerCount; ++i) {
        if (m_states[i] == kAsked) {
            nop_8240E6D0(text, i);
            m_states[i] = answer;
            return true;
        }
    }
    return false;
}

bool SpectateRequest::IsTimedOut(uint32_t now) {
    if ((m_flags & kIsTimedOut) == 0 && static_cast<int32_t>(now - m_deadline) >= 0) {
        m_flags |= kIsTimedOut;
    }
    return (m_flags & kIsTimedOut) != 0;
}

SpectatorNetworkClient* UseSpectatorClient() {
    return static_cast<SpectatorNetworkClient*>(rlEvent_Init(
        PongNet::Get()->SetClient(PongNet::kSpectator), 0, const_cast<uint8_t*>(lbl_825DEE1C),
        const_cast<uint8_t*>(lbl_825DEE40), 0));
}

bool IsWatchingPossible() {
    if (PongNet::Get()->m_clientIndex != PongNet::kSpectator) {
        return false;
    }
    const SpectatorNetworkClient* client = UseSpectatorClient();
    return client != nullptr && client->m_unk3E4;
}

void UpdateSpectateRequest(SpectateRequest*& request, SpectateKind kind,
                           const netRoundRobinData::Match* match, uint32_t now) {
    constexpr uint32_t kTimeoutMs = 10000;
    constexpr int kWatchedPlayer = 0x1D0;        // in the local gamer: index of the player, -1 without one
    constexpr int kUnk38 = 0x38, kUnk3C = 0x3C;  // in the match settings
    constexpr int kLoopState = 0x0C;
    // Events. The names are conclusions from the use here.
    constexpr int kUnk86D = 0x86D;
    constexpr int kExternalAccepted = 0x3837, kExternalDenied = 0x3836;
    constexpr int kInternalAccepted = 0x382D, kInternalDenied = 0x382E;

    const bool isExternal = kind == SpectateKind::kExternal;
    const int session = isExternal ? 1 : 0;
    SpectatorNetworkClient* client = UseSpectatorClient();

    int deniedCount = 0;
    for (int i = 0; i < SpectateRequest::kPlayerCount; ++i) {
        int32_t& state = request->m_states[i];
        if (state == SpectateRequest::kDenied) {
            ++deniedCount;
        } else if (state == SpectateRequest::kAsked) {
            if (!request->IsTimedOut(now)) {
                return;
            }
            nop_8240E6D0(isExternal ? "External spectator request:%d timed out"
                                    : "Internal spectator request:%d timed out", i);
            ++deniedCount;
            state = SpectateRequest::kDenied;
        } else if (state == SpectateRequest::kNotAsked) {
            const int player = match != nullptr ? match->m_players[i] : i;
            void* gamer = GetSessionGamer(session, player);
            if (gamer == nullptr || (isExternal && !IsGamerConnected(gamer))) {
                continue;
            }
            nop_8240E6D0("Requesting to spectate off gamer:\"%s\"", GamerName(gamer));
            client->Connect(FindGamerConnection(gamer));
            SendConnectRequest(session, player);
            state = SpectateRequest::kAsked;
            request->m_deadline = now + kTimeoutMs;
            request->m_flags &= static_cast<uint8_t>(~SpectateRequest::kIsTimedOut);
            return;
        } else if (state == SpectateRequest::kAccepted) {
            if (client->m_connection != kNoConnection) {
                client->m_unk3E4 = true;
            }
            Field<int32_t>(GetMatchSettings(), kUnk38) = 2;
            Field<int32_t>(GetMatchSettings(), kUnk3C) = 2;
            SetGamerRole(GetLocalGamer(), isExternal ? kRoleSpectatorOnly : kRoleSpectator);
            if (match != nullptr) {
                SetTournamentMatch(GetLocalGamer(), request->m_match);
            }
            if (isExternal) {
                Field<int32_t>(GetLocalGamer(), kWatchedPlayer) = match != nullptr ? match->m_players[i] : i;
            }
            SpectateRequest::End(request);
            PostEvent(kUnk86D, kEvent40, static_cast<int32_t>(2));
            if (isExternal) {
                const bool isInState9 = match != nullptr && Field<int32_t>(g_pShell, kLoopState) == 9;
                PostEvent(kExternalAccepted, kEvent40, static_cast<int32_t>(isInState9 ? 1 : 0));
            } else {
                PostEvent(kInternalAccepted, kEvent40);
            }
            return;
        }
    }

    if (deniedCount >= SpectateRequest::kPlayerCount) {
        client->Connect(kNoConnection);
        if (isExternal) {
            Field<int32_t>(GetLocalGamer(), kWatchedPlayer) = -1;
        }
        SpectateRequest::End(request);
        PostEvent(isExternal ? kExternalDenied : kInternalDenied, kEvent40);
    }
}

} // namespace pongnet
