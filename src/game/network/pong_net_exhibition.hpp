/**
 * pong_net_exhibition.hpp — PongNetExhibitionCoordinator
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/match/match_score.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_spectate_request.hpp"

namespace pongnet {

/**
 * PongNetExhibitionCoordinator — vtable @ 0x8206D4FC, 0x198 bytes
 * A single match. The two players are in the first session.
 */
class PongNetExhibitionCoordinator final : public PongNetGameModeCoordinator {
public:
    PongNetExhibitionCoordinator();                            // inlined in the original
    ~PongNetExhibitionCoordinator() override;                  // [0] @ 0x823A41C8

    void Update() override;                                    // [2] @ 0x823A53B0
    void Reset() override;                                     // [3] @ 0x823A4490
    bool OnEvent(const pongGameEvent& event) override;         // [5] @ 0x823A4258
    int  OnMessage(void* unk, int connection, rage::netBitBuffer& buffer) override;   // [6] @ 0x823A5598
    void RequestGameModeData() override;                       // [9] @ 0x823A58C0
    bool IsFinished() const override { return m_isFinished; }  // [10] @ 0x823A5970
    bool CanContinue() const override;                         // [11] @ 0x823A5978
    bool IsReadyToStart() override;                            // [12] @ 0x823A4508
    int  GetPlayerCount() const override { return 2; }         // [15] @ 0x8210CC08
    void StartSession() override;                              // [16] @ 0x823A4600
    void WriteStats() override;                                // [17] @ 0x823A46C8
    void OnForfeit(ForfeitMatchMessage& message, bool isMessage) override;   // [22] @ 0x823A5F18
    void OnSpectatorForfeit(void* gamer) override;             // [23] @ 0x823A6030

    // Numbers in the first session, -1 before the end of the match
    int GetWinner() const { return m_winner; }
    int GetLoser() const { return m_loser; }
    const MatchScore& GetScore() const { return m_score; }

private:
    /** Gets the answer to RequestGameModeData. @ 0x823A8420, body @ 0x823A5908 */
    static void OnMatchData(void* coordinator, bool isReceived, int connection, rage::netBitBuffer* buffer);

    void UpdateSpectateRequest(uint32_t now);                  // @ 0x823A5AC0
    /** Takes over a score. Its first player is the host if `isHost` is set. @ 0x823A5DC0 */
    void SetScore(bool isHost, const netMatchState& score);
    /** The match is over: writes the results, once. @ 0x823A60B8 */
    void FinalizeMatch(int winner);
    /** The host sends the score to the spectators. @ 0x823A61A8 */
    void SendScore(bool unused);
    void WriteRelativeScores();                                // @ 0x823A6308

    int32_t          m_winner = -1;                            // +0x054  index in the first session
    int32_t          m_loser = -1;                             // +0x058
    SpectateRequest* m_pSpectateRequest = nullptr;             // +0x05C
    bool             m_isFinished = false;                     // +0x060
    MatchScore       m_score = {};                             // +0x064
    uint32_t         m_unk188[3];                              // +0x188  rest of the score in the original
    bool             m_isFinalized = false;                    // +0x194
};

} // namespace pongnet
