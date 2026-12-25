/**
 * pong_net_game_modes.cpp — PongNetGameModeManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_game_modes.hpp"

#include "game/network/pong_live_manager.hpp"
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

namespace pongnet {

namespace {

constexpr int32_t kNoNumber = -1;

void SetUpdateCallbacks(const Gamer::ChangeHandler& callback) {
    // As in the original, the address of the fourth gamer is not checked.
    for (int i = 0; i < kMaxLocalGamers; ++i) {
        GetLocalGamer(i)->m_onChange = callback;
    }
}

} // namespace

/** PongNetGameModeManager::PongNetGameModeManager @ 0x8239DB00 | size: 0x27C */
PongNetGameModeManager::PongNetGameModeManager()
    : m_pModes{new PongNetExhibitionCoordinator, new PongNetRoundRobinCoordinator,
               new PongNetProxyCoordinator} {
    RegisterMessageSink(this, kEventGroups);
    SetUpdateCallbacks({this, &SendGamerUpdate});
    m_messageHandler.Bind(this, &DispatchMessage);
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
    NetworkClient::SetState(state);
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
    NetworkClient::Reset();
    m_mode = kNoMode;
    if (m_pCoordinator != nullptr) {
        m_pCoordinator->Reset();
        m_pCoordinator = nullptr;
    }
    if (m_isHandlerRegistered) {
        GetConnections()->RemoveHandler(&m_messageHandler);
        m_isHandlerRegistered = false;
    }
}

/** PongNetGameModeManager::Start @ 0x8239E010 | size: 0x10C */
void PongNetGameModeManager::Start(GameMode mode, int state) {

    PongNet::Get()->ApplyInitialPolicies();
    Reset();
    m_mode = mode;
    PostEvent(msgGame::kSetGameLogicType, kEventSendNow, static_cast<int32_t>(state == kSpectator ? 2 : 0));
    g_pLiveManager->m_opponentPlayer = kNoNumber;
    SetTournamentMatch(GetLocalGamer(), kNoNumber);

    m_pCoordinator = m_pModes[mode];
    SetState(state);
    if (!m_isHandlerRegistered) {
        GetConnections()->AddHandler(&m_messageHandler);
        m_isHandlerRegistered = true;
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
int PongNetGameModeManager::OnMessage(const rage::rlPeerAddress* from, int connection, rage::netBitBuffer& buffer) {
    return m_pCoordinator != nullptr ? m_pCoordinator->OnMessage(from, connection, buffer) : kNotHandled;
}

/** PongNetGameModeManager::Process @ 0x8239E288 | size: 0x14. pongGameEvent describes the same bytes as pongMessage. */
void PongNetGameModeManager::Process(const pongMessage* message) {
    OnEvent(*reinterpret_cast<const pongGameEvent*>(message));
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
