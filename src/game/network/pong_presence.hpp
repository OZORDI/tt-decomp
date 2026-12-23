/**
 * pong_presence.hpp — what friends on Xbox Live see of the users
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"

namespace rage {
class rlGamer;
class rlSchema;
}

/**
 * pongPresence — vtable @ 0x82070914, 0x24 bytes, a part of the live manager
 * Keeps the text that belongs to each user's profile up to date: "in a match, 5 to 3" and the like.
 */
class pongPresence final : public pongMessageSink {
public:
    pongPresence() { RegisterMessageSink(this, 2); }        // inlined in the original
    ~pongPresence() override { UnregisterMessageSink(this); }   // [0] @ 0x823C82A8
    void OnMessage(const pongMessage* message) override;    // [1] @ 0x823C9560

    /** Tells the console what it could not be told before. @ 0x823C9740 */
    void Update();
    void SetDefault(rage::rlGamer* gamer);                  // @ 0x823C8310
    void SetPreparingExhibition(rage::rlGamer* gamer);      // @ 0x823C9008
    void SetPreparingTournament(rage::rlGamer* gamer);      // @ 0x823C90F0
    void SetPreparingOnlineMatch(rage::rlGamer* gamer);     // @ 0x823C91D8
    /** The text that fits the kind of match, with the score. @ 0x823C9408 */
    void SetInGamePresence(rage::rlGamer* gamer);

private:
    static constexpr int kUserCount = 4;

    enum Activity : int32_t {
        DEFAULT = 0,
        ONLINE_EXHIBITION = 1,
        SPECTATING_EXHIBITION = 2,
        EXHIBITION_ONE_PLAYER = 3,
        EXHIBITION_TWO_PLAYERS = 4,
        ONLINE_TOURNAMENT = 5,
        SPECTATING_TOURNAMENT = 6,
        TOURNAMENT = 7,
        PREPARING_EXHIBITION = 8,
        PREPARING_TOURNAMENT = 9,
        PREPARING_ONLINE_MATCH = 10,
        TRAINING = 11,
    };

    void SetOnlineExhibition(rage::rlGamer* gamer);         // @ 0x823C83E8
    void SetSpectatingExhibition(rage::rlGamer* gamer);     // @ 0x823C85F8
    void SetExhibitionTwoPlayers(rage::rlGamer* gamer);     // @ 0x823C86E0
    void SetExhibitionOnePlayer(rage::rlGamer* gamer);      // @ 0x823C88F0
    void SetOnlineTournament(rage::rlGamer* gamer);         // @ 0x823C8B00
    void SetSpectatingTournament(rage::rlGamer* gamer);     // @ 0x823C8D10
    void SetTournament(rage::rlGamer* gamer);               // @ 0x823C8DF8
    void SetTraining(rage::rlGamer* gamer);                 // @ 0x823C92C0

    /** False if the console cannot be told now. Expanded inline in the original, like the next one. */
    bool Begin(rage::rlGamer* gamer, Activity activity);
    void ShowScore(rage::rlGamer* gamer, int presence, const char* format);

    int32_t m_shown[kUserCount] = {};   // +0x04  an Activity, the last one that the console was told
    int32_t m_wanted[kUserCount] = {};  // +0x14
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
static_assert(sizeof(pongPresence) == 0x24, "pongPresence layout");
#endif
