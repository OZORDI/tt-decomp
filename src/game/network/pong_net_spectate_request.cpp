/**
 * pong_net_spectate_request.cpp — looking for a player to watch
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_spectate_request.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "rage/game_loop_types.h"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

}
extern gameLoop* g_pShell;                    // @ 0x825EAB30

namespace pongnet {

SpectateRequest g_spectateRequest = {{SpectateRequest::kNotAsked, SpectateRequest::kNotAsked}, -1, 0, 0};   // @ 0x825D1754
int32_t g_spectateRequestUsers = 0;   // @ 0x826066BC

namespace {

/** Tells a player that this machine wants to watch his match. @ 0x823A8290 */
void SendConnectRequest(int session, int index) {
    const PooledMessage<SpectatorConnectRequest> message;
    if (Gamer* gamer = g_pLiveManager->GetSessionGamer(session, index)) {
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
            rage_DebugLog(text, i);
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
    return dynamic_cast<SpectatorNetworkClient*>(PongNet::Get()->SetClient(PongNet::kSpectator));
}

bool IsWatchingPossible() {
    if (PongNet::Get()->m_clientIndex != PongNet::kSpectator) {
        return false;
    }
    const SpectatorNetworkClient* client = UseSpectatorClient();
    return client != nullptr && client->m_isSpectating;
}

void UpdateSpectateRequest(SpectateRequest*& request, SpectateKind kind,
                           const netRoundRobinData::Match* match, uint32_t now) {
    constexpr uint32_t kTimeoutMs = 10000;
    // Events. The names are conclusions from the use here.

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
            rage_DebugLog(isExternal ? "External spectator request:%d timed out"
                                     : "Internal spectator request:%d timed out", i);
            ++deniedCount;
            state = SpectateRequest::kDenied;
        } else if (state == SpectateRequest::kNotAsked) {
            const int player = match != nullptr ? match->m_players[i] : i;
            Gamer* gamer = g_pLiveManager->GetSessionGamer(session, player);
            if (gamer == nullptr || (isExternal && !IsGamerConnected(gamer))) {
                continue;
            }
            rage_DebugLog("Requesting to spectate off gamer:\"%s\"", gamer->GetName());
            client->Connect(FindGamerConnection(gamer));
            SendConnectRequest(session, player);
            state = SpectateRequest::kAsked;
            request->m_deadline = now + kTimeoutMs;
            request->m_flags &= static_cast<uint8_t>(~SpectateRequest::kIsTimedOut);
            return;
        } else if (state == SpectateRequest::kAccepted) {
            if (client->m_connection != kNoConnection) {
                client->m_isSpectating = true;
            }
            GetMatchSettings()->m_controlModes[0] = gdGameData::CONTROL_REMOTE;
            GetMatchSettings()->m_controlModes[1] = gdGameData::CONTROL_REMOTE;
            SetGamerRole(GetLocalGamer(), isExternal ? kRoleSpectatorOnly : kRoleSpectator);
            if (match != nullptr) {
                SetTournamentMatch(GetLocalGamer(), request->m_match);
            }
            if (isExternal) {
                GetLocalGamer()->m_watchedPlayer = match != nullptr ? match->m_players[i] : i;
            }
            SpectateRequest::End(request);
            PostEvent(msgGame::kSetNextLogic, kEventSendNow, static_cast<int32_t>(2));
            if (isExternal) {
                const bool isInState9 = match != nullptr && g_pShell->m_currentState == 9;
                PostEvent(msgNet::kExternalSpectatorJoinSucceeded, kEventSendNow, static_cast<int32_t>(isInState9 ? 1 : 0));
            } else {
                PostEvent(msgNet::kInternalSpectatorJoinSucceeded, kEventSendNow);
            }
            return;
        }
    }

    if (deniedCount >= SpectateRequest::kPlayerCount) {
        client->Connect(kNoConnection);
        if (isExternal) {
            GetLocalGamer()->m_watchedPlayer = -1;
        }
        SpectateRequest::End(request);
        PostEvent(isExternal ? msgNet::kExternalSpectatorJoinFailed : msgNet::kInternalSpectatorJoinFailed, kEventSendNow);
    }
}

} // namespace pongnet
