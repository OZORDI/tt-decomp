/**
 * pong_net_round_robin.hpp — PongNetRoundRobinCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_messages_match.hpp"
#include "game/network/pong_net_round_robin_data.hpp"
#include "game/network/pong_net_spectate_request.hpp"

class Gamer;

namespace pongnet {

/**
 * PongNetRoundRobinCoordinator — vtable @ 0x8206D56C, 0x70 bytes
 * A tournament of four to eight players, who are all in the first session. Several
 * matches run at the same time. The host starts the matches of each round.
 */
class PongNetRoundRobinCoordinator final : public PongNetGameModeCoordinator {
public:
    PongNetRoundRobinCoordinator() = default;                  // inlined in the original
    ~PongNetRoundRobinCoordinator() override;                  // [0] @ 0x823A03E8, body @ 0x823A0438

    void Update() override;                                    // [2] @ 0x823A1E98
    void Reset() override;                                     // [3] @ 0x823A09B0
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x823A04D8
    int  OnMessage(const rage::rlPeerAddress* from, int connection, rage::netBitBuffer& buffer) override;   // [6] @ 0x823A2370
    void RequestGameModeData() override;                       // [9] @ 0x823A2778
    bool IsFinished() const override { return m_pData->IsFinished(); }   // [10] @ 0x823A2830
    bool CanContinue() const override;                         // [11] @ 0x823A2868
    bool IsReadyToStart() override;                            // [12] @ 0x823A09E8
    int  GetPlayerCount() const override { return m_pData->m_playerCount; }   // [15] @ 0x823A0B48
    void StartSession() override;                              // [16] @ 0x823A0B58
    void WriteStats() override;                                // [17] @ 0x823A15A8
    void WriteQuitterStats(int player) override;               // [18] @ 0x823A1868
    void OnNextMatch(NextMatchMessage& message) override;      // [20] @ 0x823A30D0
    void OnForfeit(ForfeitMatchMessage& message, bool isMessage) override;   // [22] @ 0x823A31A0
    void OnSpectatorForfeit(Gamer* gamer) override;             // [23] @ 0x823A3808

    /** Forgets the last tournament and chooses the matches of a new one. Expanded inline in the original. */
    void Prepare(int playerCount) {
        m_pData->Reset();
        m_pData->m_playerCount = playerCount;
        m_pData->m_roundCount = playerCount - 1;
        m_pData->m_matchesPerRound = playerCount / 2;
        m_pData->ArrangeMatches();
        m_isNextSenderHost = false;
        m_nextOpponent = -1;
        m_nextMatch = -1;
    }
    const netRoundRobinData& GetData() const { return *m_pData; }
    netRoundRobinData* GetTournament() const { return m_pData; }
    /** Number of the player for the next match, -1 while it is not known. */
    int32_t GetNextOpponent() const { return m_nextOpponent; }

private:
    using Match = netRoundRobinData::Match;

    /** Gets the answer to RequestGameModeData. @ 0x823A8418, body @ 0x823A27C0 */
    static void OnTournamentData(void* coordinator, bool isReceived, int connection, rage::netBitBuffer* buffer);

    void OnMatchScoreChanged(bool isFinal);                    // these are inlined in the original
    void WatchPeer(int spectatorIndex);
    void StartRound();
    void AnnounceWinner();
    bool CanWriteStats() const;
    bool CanWriteQuitterStats() const;

    /** Waits for an answer of players of the first session. @ 0x823A3940 */
    void UpdateInternalRequest(uint32_t now);
    /** The same for the second one. Also counts finished rounds. @ 0x823A32E0 */
    void UpdateExternalRequest(uint32_t now);
    /** Writes the results as soon as the outcome is known. @ 0x823A2218 */
    void UpdateFinalize();

    /** Tells the players of a match to start, or that the opponent has gone. @ 0x823A2E80 */
    void StartMatch(const Match& match);
    /** @ 0x823A2FF8 */
    void SendNextMatch(int player, int opponent, bool isSenderHost, int match);
    /** The local gamer goes on to his next match. @ 0x823A2978 */
    void StartPendingMatch();
    void SendMatchScore(const netMatchScore& score);           // @ 0x823A2B28
    void SetMatchScore(const netMatchScore& score);            // @ 0x823A2BC8

    // Results of a player who has not left
    void WriteFourPlayerWin(Gamer* gamer);                     // @ 0x823A0C68
    void WriteEightPlayerWin(Gamer* gamer);                    // @ 0x823A0F78
    void WriteLoss(Gamer* gamer);                              // @ 0x823A1288
    void WriteRelativeScores();                                // @ 0x823A3C38
    /** For somebody who has quit. @ 0x823A4030 */
    void WriteRelativeScoreOf(int player);

    netRoundRobinData* m_pData = new netRoundRobinData;        // +0x54
    SpectateRequest*   m_pInternalRequest = nullptr;           // +0x58
    SpectateRequest*   m_pExternalRequest = nullptr;           // +0x5C
    int32_t            m_nextOpponent = -1;                    // +0x60  from the last NextMatchMessage
    bool               m_isNextSenderHost = false;             // +0x64
    int32_t            m_nextMatch = -1;                       // +0x68
    bool               m_isFinalized = false;                  // +0x6C
};

} // namespace pongnet
