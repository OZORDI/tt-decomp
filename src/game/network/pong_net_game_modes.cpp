/**
 * pong_net_game_modes.cpp — PongNetGameModeManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_game_modes.hpp"

#include "game/match/pong_context.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_connections.hpp"
#include "game/network/pong_net_exhibition.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_messages_session.hpp"
#include "game/network/pong_net_round_robin.hpp"
#include "game/network/pong_net_session_gamers.hpp"
#include "game/network/pong_net_tuning.hpp"

namespace rage {
struct snNotifier;
void SinglesNetworkClient_RegisterNotify(void* connectionManager, snNotifier* node);   // @ 0x823DA940
}
void snNotifyHandler_Unregister(void* notifyList, void* handler);   // @ 0x823B3D80

namespace pongnet {

namespace {

constexpr int kUpdateCallback = 0xA54;   // in a gamer
constexpr int kUnk1F4B4 = 0x1F4B4;       // in the session manager: number of the opponent, -1 without one
constexpr int32_t kNoNumber = -1;

void SetUpdateCallbacks(const netGamerUpdateCallback& callback) {
    // As in the original, the address of the fourth gamer is not checked.
    for (int i = 0; i < kMaxLocalGamers; ++i) {
        Field<netGamerUpdateCallback>(GetLocalGamer(i), kUpdateCallback) = callback;
    }
}

} // namespace

/** PongNetGameModeManager::PongNetGameModeManager @ 0x8239DB00 | size: 0x27C */
PongNetGameModeManager::PongNetGameModeManager()
    : m_pModes{new PongNetExhibitionCoordinator, new PongNetRoundRobinCoordinator,
               new PongNetProxyCoordinator} {
    RegisterMessageSink(reinterpret_cast<pongMessageSink*>(static_cast<netEventSink*>(this)), kEventGroups);
    SetUpdateCallbacks({this, &SendGamerUpdate});
}

/** PongNetGameModeManager::~PongNetGameModeManager @ 0x8239DDD0 | size: 0x11C */
PongNetGameModeManager::~PongNetGameModeManager() {
    for (PongNetGameModeCoordinator*& coordinator : m_pModes) {
        delete coordinator;
        coordinator = nullptr;
    }
    m_pCoordinator = nullptr;
    m_mode = kNoMode;
    SetUpdateCallbacks({});
}

/** PongNetGameModeManager::SetState @ 0x8239DEF0 | size: 0x40 */
bool PongNetGameModeManager::SetState(int state) {
    if (!m_isActive) {
        m_state = state;
        m_isActive = true;
    }
    return m_pCoordinator != nullptr && m_pCoordinator->SetState(state);
}

/** PongNetGameModeManager::Update @ 0x8239DF30 | size: 0x24 */
void PongNetGameModeManager::Update() {
    if (m_pCoordinator != nullptr) {
        m_pCoordinator->Update();
    }
}

/** PongNetGameModeManager::SendGamerUpdate @ 0x8239DF58 | size: 0x28 */
bool PongNetGameModeManager::SendGamerUpdate(PongNetGameModeManager* manager, const netGamerId& gamer) {
    return manager->m_pCoordinator != nullptr && manager->m_pCoordinator->SendGamerUpdate(gamer);
}

/** PongNetGameModeManager::Reset @ 0x8239DF80 | size: 0x84 */
void PongNetGameModeManager::Reset() {
    constexpr int kMessageHandlers = 0x2E0;   // in the session manager
    if (m_isActive) {
        m_state = NetworkClient::kNone;
        m_isActive = false;
    }
    m_mode = kNoMode;
    if (m_pCoordinator != nullptr) {
        m_pCoordinator->Reset();
        m_pCoordinator = nullptr;
    }
    if (m_unk20) {
        snNotifyHandler_Unregister(&Field<uint8_t>(GetSessionManager(), kMessageHandlers), &m_messageHandler);
        m_messageHandler.m_pManager = nullptr;
        m_unk20 = false;
    }
}

/** PongNetGameModeManager::Start @ 0x8239E010 | size: 0x10C */
void PongNetGameModeManager::Start(GameMode mode, int state) {
    constexpr int kModeStarted = 0x813;   // event

    SetInitialPolicies(GetNetworkTuning()->m_initialPolicies.m_values);
    Reset();
    m_mode = mode;
    PostEvent(kModeStarted, kEvent40, static_cast<int32_t>(state == kState3 ? 2 : 0));
    Field<int32_t>(GetSessionManager(), kUnk1F4B4) = kNoNumber;
    SetTournamentMatch(GetLocalGamer(), kNoNumber);

    m_pCoordinator = m_pModes[mode];
    SetState(state);
    if (!m_unk20) {
        rage::SinglesNetworkClient_RegisterNotify(GetConnections(),
                                                  reinterpret_cast<rage::snNotifier*>(&m_messageHandler));
        m_unk20 = true;
    }
}

/** PongNetGameModeManager::TakeOverFromProxy @ 0x8239E120 | size: 0x88 */
void PongNetGameModeManager::TakeOverFromProxy(GameMode mode) {
    m_mode = mode;
    m_pCoordinator = m_pModes[mode];
    PongNetGameModeCoordinator* proxy = m_pModes[kProxy];   // cast to PongNetProxyCoordinator in the original
    m_pCoordinator->TakeOver(*proxy);
    proxy->Reset();
}

/** PongNetGameModeManager::Stop @ 0x8239E1A8 | size: 0xB4 */
void PongNetGameModeManager::Stop() {
    if (m_mode == kNoMode || m_pCoordinator == nullptr) {
        return;
    }
    PongNet::Get()->SetClient(PongNet::kNoClient);
    SetTournamentMatch(GetLocalGamer(), kNoNumber);
    Reset();
}

/** PongNetGameModeManager::OnMessage @ 0x8239E260 | size: 0x28 */
int PongNetGameModeManager::OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) {
    return m_pCoordinator != nullptr ? m_pCoordinator->OnMessage(unk, connection, buffer) : kNotHandled;
}

/** PongNetGameModeManager::OnEvent @ 0x8239E2A0 | size: 0x28 */
bool PongNetGameModeManager::OnEvent(const pongGameEvent& event) {
    return m_pCoordinator != nullptr && m_pCoordinator->OnEvent(event);
}

/** PongNetGameModeManager::CancelLobbyCountdown @ 0x8239E2C8 | size: 0x60 */
void PongNetGameModeManager::CancelLobbyCountdown() {
    if (m_pCoordinator != nullptr) {
        const PooledMessage<CancelLobbyCountdownMessage> message;
        SendToMatchMembers(*message);
    }
}

} // namespace pongnet
