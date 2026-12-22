/**
 * pong_announcer.cpp — pongAnnouncer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the cues are "BANK:CUE", and most of them contain the names of the players or numbers.
 */
#include "pong_announcer.hpp"

#include <cstdio>
#include <cstdlib>

#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "rage/audio/aud_bank.hpp"
#include "rage/audio/aud_control_pool.hpp"

extern "C" float g_cm_frameTime;  // @ 0x825CAEC0
extern void* g_pPongNet;      // @ 0x8271A328
extern void* g_pLiveManager;  // @ 0x8271A7B0

extern "C" uint8_t lbl_825E0AFC[];  // type descriptor of PongNetGameModeCoordinator
extern "C" uint8_t lbl_825E0B54[];  // type descriptor of PongNetRoundRobinCoordinator

// @ 0x82430978 — __RTDynamicCast, see net_io_dynamic_cast.cpp
void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType, int isReference);
int32_t PongNetRoundRobinCoordinator_0E48_g(void* tournament);  // @ 0x82210E48  id of the winner, -1 for a tie

namespace {

constexpr int kCueNameSize = 0x80;

/** Name of the bank with the announcer's cues. */
const char* GetBankName() {
    return static_cast<const pongAudioManager*>(g_pAudioManager)->m_announcerBankName;
}

const char* GetName(int32_t player) {
    return GetAudioCharacter(player)->m_pAudio->m_pName;
}

int32_t GetOther(int32_t player) {
    return player == 0 ? 1 : 0;
}

/** Splits a pair of values into that of the player and that of the opponent. */
struct ScorePair {
    ScorePair(const int32_t (&values)[2], int32_t player)
        : own(player == 0 ? values[0] : values[1]), other(player == 1 ? values[0] : values[1]) {}

    int32_t own;
    int32_t other;
};

int32_t GetPointsPerGame(int32_t pointsSetting) {
    switch (pointsSetting) {
        case 0:
            return 5;
        case 1:
            return 7;
        case 2:
            return 11;
        default:
            return 21;
    }
}

struct NetView {
    struct Session {
        uint8_t m_unk00[0x2C];
        void*   m_pCoordinator;  // +0x2C  a PongNetGameModeCoordinator
    };

    uint8_t  m_unk00[8];
    Session* m_pSession;         // +0x08
};

struct RoundRobinView {
    uint8_t m_unk00[0x54];
    void*   m_pTournament;       // +0x54
};

struct LiveManagerView {
    struct Player {
        uint8_t m_unk00[0x28];
        int32_t m_id;            // +0x28
        int32_t m_character;     // +0x2C
        uint8_t m_unk30[8];
    };

    uint8_t m_unk00[0x1DCE0];
    Player  m_players[8];        // +0x1DCE0
    int32_t m_numPlayers;        // +0x1DEA0
};

}  // namespace

/** pongAnnouncer::pongAnnouncer @ 0x821B2C98 | size: 0x110 */
pongAnnouncer::pongAnnouncer() : m_pControl(new rage::audControl) {
    constexpr int32_t kNumBoredomCues = 10;

    audControl_SetGroup(m_pControl, static_cast<pongAudioManager*>(g_pAudioManager)->m_pAnnouncerGroup);
    m_pControl->m_unk38 = 2;
    m_pControl->m_effect = g_pAudioTuning->m_announcerEffect;
    m_pControl->m_changes |= rage::kAudChangeEffect;
    m_pControl->m_isEffectEnabled = false;
    m_boredomCues.Init(kNumBoredomCues, true, false);
}

/**
 * pongAnnouncer::SayMatchIntroduction @ 0x821B2DA8 | size: 0x200
 *
 * Plays "BANK:NAME_VS_NAME" and then the cue for the length of the match. Both names use the same form, picked at
 * random; when both players are the same character it is always the second one.
 */
void pongAnnouncer::SayMatchIntroduction() {
    const pongAudioCharacterView* const pCharacter0 = GetAudioCharacter(0);
    const pongAudioCharacterView* const pCharacter1 = GetAudioCharacter(1);
    const bool useSecondForm = pCharacter0 == pCharacter1 || NextRandomFraction() >= 0.5f;
    const char* const pName0 = useSecondForm ? pCharacter0->m_pAudio->m_pName : pCharacter0->m_pAudio->m_pShortName;
    const char* const pName1 = useSecondForm ? pCharacter1->m_pAudio->m_pName : pCharacter1->m_pAudio->m_pShortName;

    char aCue[kCueNameSize];
    snprintf(aCue, sizeof(aCue), "%s:%s_VS_%s", GetBankName(), pName0, pName1);
    Play(aCue);

    const pongAudioMatchView* const pMatch = GetAudioMatch();
    const int32_t points = GetPointsPerGame(pMatch->m_pointsSetting);
    if (pMatch->m_isTimed) {
        const int32_t minutes = static_cast<int32_t>(pMatch->m_timeLimit * (1.0f / 60.0f));
        snprintf(aCue, sizeof(aCue), "%s:%dPOINTS_%dMINUTES", GetBankName(), points, minutes);
    } else if (pMatch->m_gamesSetting == 0) {
        snprintf(aCue, sizeof(aCue), "%s:SINGLEGAME_%dPOINTS", GetBankName(), points);
    } else {
        const int32_t games = pMatch->m_gamesSetting == 1 ? 3 : 5;
        snprintf(aCue, sizeof(aCue), "%s:BESTOF%d_%dPOINTS", GetBankName(), games, points);
    }
    Play(aCue);
}

/** pongAnnouncer::SayGameWon @ 0x821B2FA8 | size: 0x16C — player is the winner of the game or the match. */
void pongAnnouncer::SayGameWon(int32_t player, bool isMatch, bool isMatchSilent) {
    const char* const pName = GetName(player);
    char aCue[kCueNameSize];
    if (isMatch) {
        if (isMatchSilent) {
            return;
        }
        snprintf(aCue, sizeof(aCue), "%s:Announcer_MATCH_%s", GetBankName(), pName);
    } else {
        const ScorePair games(GetAudioScore()->m_games, player);
        if (NextRandomFraction() >= 0.5f) {
            snprintf(aCue, sizeof(aCue), "%s:Announcer_Game_%s", GetBankName(), pName);
        } else {
            snprintf(aCue, sizeof(aCue), "%s:%d_GAME_%d", GetBankName(), games.own, games.other);
        }
    }
    Play(aCue);

    m_hasSaidDeuce = false;
    m_hasSaidScore = false;
    m_hasSaidBothScores = false;
}

/** pongAnnouncer::SayTournamentResult @ 0x821B3118 | size: 0x124 — for the end of a tournament on the network. */
void pongAnnouncer::SayTournamentResult() {
    const auto* const pCoordinator = static_cast<const RoundRobinView*>(rlEvent_Init(
        static_cast<const NetView*>(g_pPongNet)->m_pSession->m_pCoordinator, 0, lbl_825E0AFC, lbl_825E0B54, 0));
    const int32_t winner = PongNetRoundRobinCoordinator_0E48_g(pCoordinator->m_pTournament);

    char aCue[kCueNameSize];
    if (winner == -1) {
        snprintf(aCue, sizeof(aCue), "%s:TOURNAMENT_TIE", GetBankName());
    } else {
        // The original does not handle a winner that is not in the list; it reads from address 0x2C then.
        const LiveManagerView* const pLive = static_cast<const LiveManagerView*>(g_pLiveManager);
        const LiveManagerView::Player* pWinner = nullptr;
        for (int32_t i = 0; i < pLive->m_numPlayers; ++i) {
            if (pLive->m_players[i].m_id == winner) {
                pWinner = &pLive->m_players[i];
                break;
            }
        }
        const pongAudioCharacterView* const pCharacter =
            static_cast<const pongAudioCharacterListView*>(g_pCharDataMgr)->m_ppCharacters[pWinner->m_character];
        snprintf(aCue, sizeof(aCue), "%s:TOURNAMENT_WIN_%s", GetBankName(), pCharacter->m_pAudio->m_pName);
    }
    Play(aCue);
}

/**
 * pongAnnouncer::SayBeforeServe @ 0x821B3240 | size: 0x4D4
 *
 * Announces game point, match point, advantage or deuce, and then who serves or the score. player is the server.
 */
void pongAnnouncer::SayBeforeServe(int32_t player, bool sayServer) {
    constexpr int32_t kLargeLead = 7;

    const MatchScore* pScore = GetAudioScore();
    const ScorePair points(pScore->m_points, player);
    const int32_t otherPlayer = GetOther(player);
    const int32_t pointsPerGame = GetAudioMatch()->m_pointsPerGame;
    bool hasAdvantage = false;
    char aCue[kCueNameSize];

    if (pScore->IsGamePoint()) {
        if (!m_hasSaidDeuce) {
            const bool isMatchPoint = !GetAudioMatch()->m_isTimed && pScore->IsMatchPoint();
            snprintf(aCue, sizeof(aCue), isMatchPoint ? "%s:MATCHPOINT" : "%s:GAMEPOINT", GetBankName());
        } else {
            const int32_t leader = pScore->m_points[0] > pScore->m_points[1] ? 0 : 1;
            snprintf(aCue, sizeof(aCue), "%s:ADVANTAGE_%s", GetBankName(), GetName(leader));
            hasAdvantage = true;
        }
        Play(aCue);
    } else if (pScore->IsDeuce()) {
        snprintf(aCue, sizeof(aCue), "%s:DEUCE", GetBankName());
        Play(aCue);
        m_hasSaidDeuce = true;
    }

    pScore = GetAudioScore();
    aCue[0] = '\0';
    if (!m_hasSaidBothScores && (sayServer || (pScore->m_points[0] == 0 && pScore->m_points[1] == 0))) {
        if (!hasAdvantage) {
            const char* const pName = GetName(player);
            const char* const pOtherName = GetName(otherPlayer);
            const int32_t lead = points.own - points.other;
            if (NextRandomFraction() > 0.5f || GetAudioCharacter(player) == GetAudioCharacter(otherPlayer) ||
                points.own == points.other) {
                snprintf(aCue, sizeof(aCue), "%s:Announcer_Serve_%s", GetBankName(), pName);
            } else if (std::abs(lead) <= kLargeLead) {
                snprintf(aCue, sizeof(aCue), "%s:%s_%s_%d", GetBankName(), pName, lead > 0 ? "UP" : "DOWN",
                         std::abs(lead));
            } else if (points.own <= points.other) {
                snprintf(aCue, sizeof(aCue), "%s:%s_trail_%s", GetBankName(), pName, pOtherName);
            } else if (NextRandomFraction() > 0.5f) {
                snprintf(aCue, sizeof(aCue), "%s:%s_lead_%s", GetBankName(), pName, pOtherName);
            } else {
                snprintf(aCue, sizeof(aCue), "%s:%s_LEAD", GetBankName(), pName);
            }
        }
    } else if (points.own < pointsPerGame && points.other < pointsPerGame && !m_hasSaidScore) {
        snprintf(aCue, sizeof(aCue), "%s:Announcer_%dserving%d", GetBankName(), points.own, points.other);
    } else if (points.own == points.other) {
        snprintf(aCue, sizeof(aCue), "%s:Announcer_ScoreTied", GetBankName());
    } else if (!m_hasSaidScore) {
        const int32_t leader = points.own > points.other ? player : otherPlayer;
        snprintf(aCue, sizeof(aCue), "%s:Announcer_Point_%s", GetBankName(), GetName(leader));
    }
    if (aCue[0] != '\0') {
        Play(aCue);
    }
    m_hasSaidScore = false;
    m_hasSaidBothScores = false;
}

/** pongAnnouncer::SayPoint @ 0x821B3718 | size: 0xF4 — player has won the point. */
void pongAnnouncer::SayPoint(int32_t player) {
    char aCue[kCueNameSize];
    if (NextRandomFraction() <= 0.5f) {
        snprintf(aCue, sizeof(aCue), "%s:Announcer_Point_%s", GetBankName(), GetName(player));
    } else {
        snprintf(aCue, sizeof(aCue), "%s:POINT", GetBankName());
    }
    Play(aCue);
}

/** pongAnnouncer::SayScore @ 0x821B3810 | size: 0x198 — starts with the points of the player. */
void pongAnnouncer::SayScore(int32_t player) {
    const MatchScore* const pScore = GetAudioScore();
    const ScorePair points(pScore->m_points, player);
    if ((points.own == 0 && points.other == 0) || (pScore->IsDeuce() && m_hasSaidDeuce)) {
        return;
    }

    char aCue[kCueNameSize];
    const char* const pFormat = m_pControl->IsActive() ? "%s:%d_%d" : "%s:TS_%d_%d";
    snprintf(aCue, sizeof(aCue), pFormat, GetBankName(), points.own, points.other);
    Play(aCue);

    if (points.own != points.other && GetAudioScore()->IsServeChange() &&
        NextRandomFraction() <= g_pAudioTuning->m_bothScoresProbability) {
        snprintf(aCue, sizeof(aCue), "%s:%d_%d", GetBankName(), points.other, points.own);
        Play(aCue);
        m_hasSaidBothScores = true;
    }
    m_hasSaidScore = true;
}

/** pongAnnouncer::SayBoredom @ 0x821B39A8 | size: 0x64 — a cue from 1 to 10, or -1 for the next one. */
void pongAnnouncer::SayBoredom(int32_t cue) {
    if (cue == -1) {
        cue = m_boredomCues.Next();
    }
    char aCue[kCueNameSize];
    snprintf(aCue, sizeof(aCue), "%s:BOREDOM_%02d", GetBankName(), cue);
    Play(aCue);
}

/** pongAnnouncer::Stop @ 0x821B3A10 | size: 0x5C */
void pongAnnouncer::Stop() {
    m_pControl->Stop();
    m_delay = 0.0f;
    m_pPendingEntry = nullptr;
    m_hasSaidDeuce = false;
    m_hasSaidScore = false;
    m_hasSaidBothScores = false;
}

/** pongAnnouncer::IsBusy @ 0x821B3A70 | size: 0x6C */
bool pongAnnouncer::IsBusy() const {
    return m_pControl->IsActive() || m_pPendingEntry != nullptr;
}

/** pongAnnouncer::Play @ 0x821B3AE0 | size: 0x84 — levels without a crowd have no announcer. */
bool pongAnnouncer::Play(const char* pCue) {
    if (!GetAudioLevel()->m_hasCrowd) {
        return false;
    }
    return PlayEntry(rage::g_pAudBankMgr->FindEntry(pCue));
}

/**
 * pongAnnouncer::PlayEntry @ 0x821B3B68 | size: 0x15C
 *
 * Plays a cue, or keeps it until the current one has ended and a random time has passed; in the latter case the
 * result is false. Only one cue can wait, and a later one replaces it.
 */
bool pongAnnouncer::PlayEntry(rage::audBankEntry* pEntry) {
    if (!m_pControl->IsActive() && !(m_delay > 0.0f)) {
        const pongAudioMatchView* const pMatch = GetAudioMatch();
        if (m_pControl->SetEntry(pEntry) && !(pMatch->m_players[0].m_unk00 && pMatch->m_players[1].m_unk00)) {
            m_pControl->Play();
        }
        return true;
    }

    m_pPendingEntry = pEntry;
    if (m_pControl->IsActive()) {
        const float delay = g_pAudioTuning->m_announcerDelay;
        const float spread = delay * 0.2f;
        m_delay = spread * 2.0f * NextRandomFraction() + (delay - spread);
    }
    return false;
}

/** Plays the cue that has been waiting. Inlined in pongAudioManager::Update. */
void pongAnnouncer::Update() {
    if (!m_pPendingEntry || m_pControl->IsActive() || static_cast<const pongAudioManager*>(g_pAudioManager)->m_isPaused) {
        return;
    }
    m_delay -= g_cm_frameTime;
    if (m_delay <= 0.0f) {
        PlayEntry(m_pPendingEntry);
        m_pPendingEntry = nullptr;
    }
}
