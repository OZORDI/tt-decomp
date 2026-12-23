/**
 * pong_gamer.cpp — a gamer of this console, or one of another console that we have met in a session
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_gamer.hpp"

#include "game/network/pong_net.hpp"
#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message.hpp"

using pongnet::SetSessionNumber;

/** Gamer::Gamer @ 0x823B4048 | size: 0x90 */
Gamer::Gamer() {
    Reset();
}

/** Gamer::~Gamer @ 0x823B40D8 | size: 0x78 */
Gamer::~Gamer() {
    Reset();
}

/** Gamer::Update @ 0x823B4150 | size: 0x130 */
void Gamer::Update() {
    snGamer::Update();

    if (m_changes != 0 && m_onChange.m_function != nullptr && m_onChange.m_function(m_onChange.m_object, GetId())) {
        m_changes = 0;
    }

    if (m_pInvitation == nullptr) {
        return;
    }
    if (pongnet::GetSessionNumber(this, 0) != -1) {
        m_pInvitation->Use();
        m_pInvitation->ReturnToPool();
        m_pInvitation = nullptr;
        return;
    }
    // Here the time of the message is what is left of it.
    m_pInvitation->m_time -= pongnet::PongNet::Get()->m_pMainClock->m_frameLength;
    if (m_pInvitation->m_time < 0.0f) {
        m_pInvitation->ReturnToPool();
        m_pInvitation = nullptr;
    }
}

/** Gamer::Reset @ 0x823B4280 | size: 0x284 */
void Gamer::Reset() {
    constexpr int kDataBytes = 7;
    constexpr pongnet::netGamerValue kUnk28{28, 3};   // no change is noted for this one

    for (int i = 0; i < kDataBytes; ++i) {
        m_netData.WriteUnsigned(0, 8);
    }
    SetSessionNumber(this, 0, -1);
    SetSessionNumber(this, 1, -1);
    pongnet::SetGamerCharacter(this, -1, 0);
    pongnet::SetGamerValue(this, kUnk28, 0);
    pongnet::ClearSpectatorCount(this);
    pongnet::SetGamerRole(this, pongnet::kRolePlayer);
    pongnet::SetGamerUnk41(this, 0);
    pongnet::SetPlaying(this, false);
    pongnet::SetTournamentMatch(this, -1);

    for (SessionFlags& flags : m_sessions) {
        flags = {};
    }
    if (m_pInvitation != nullptr) {
        m_pInvitation->ReturnToPool();
        m_pInvitation = nullptr;
    }
    m_isReady = false;
    m_changes = 0;
    m_friendCount = 0;
    m_unk1D0 = -1;
    m_isShared = true;
    for (int32_t& total : m_totals) {
        total = 0;
    }
    Shutdown();
}
