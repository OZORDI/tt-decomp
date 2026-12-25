/**
 * pong_ambience_player.hpp — pongAmbiencePlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include "game/random_order.hpp"
#include "rage/audio/aud_control.hpp"
#include "rage/data/dat_base.hpp"

/**
 * Reactions of the crowd. The names are those of the sounds. LG, MD and SM are for the size of the reaction.
 * kAnticipateRally also appears in a debug message.
 */
enum pongCrowdReaction : int32_t {
    kMatchPointChant = -1,        // the name of a player
    kAnticipationChant = -2,      // likewise
    kNoReaction = -3,
    kCheerMatch = 0,
    kCheerGame = 1,
    kCheerLarge = 2,
    kCheerMedium = 3,
    kCheerSmall = 4,
    kApplauseLarge = 5,
    kApplauseMedium = 6,
    kApplauseSmall = 7,
    kMixedLarge = 8,
    kMixedMedium = 9,
    kMixedSmall = 10,
    kControversialLarge = 11,     // these three only for a full crowd
    kControversialMedium = 12,
    kControversialSmall = 13,
    kControversial = 14,          // for a small crowd
    kSubdued = 15,
    kSympathy = 16,
    kMildAwe = 17,
    kMildAweClap = 18,
    kAnticipateRally = 19,
    kDeepRallyCheer = 20,
    kFaultOutNegative = 21,
    kFaultOutPositive = 22,
    kFaultShortNegative = 23,
    kFaultShortPositive = 24,
    kShocked = 25,
    kSlug = 26,
    kEmoteWin = 27,
    kEmoteLose = 28,
    kAnticipateFeet = 29,
    kCheerBeerDrunk = 30,
    kSpikeAh = 31,
    kSpikeAhShort = 32,
    kSpikeAw = 33,
    kSpikeAwShort = 34,
    kSpikeOh = 35,
    kSpikeOhShort = 36,
    kSpikeOo = 37,
    kSpikeOoShort = 38,
    kSpikeGasp = 39,
    kBodyFall = 40,
    kEndingApplause = 41,
    kEndingCheer = 42,
    kFanGeneric = 43,
    kFanFemale = 44,              // only for a full crowd
    kNumCrowdReactions = 45,
};

/**
 * pongAmbiencePlayer, 0x1F0 bytes  [vtable @ 0x8203C36C] — the background noise of a level and its crowd.
 *
 * The name comes from debug messages. A crowd reacts with one cue at a time, which consists of a sound in front of the
 * listener and one around him. A reaction with a lower priority than that of the current cue is dropped.
 */
class pongAmbiencePlayer : public rage::datBase {
public:
    struct CrowdCue {
        char        m_name[0x20];         // +0x00
        aRandomizer m_fullCrowdOrder;     // +0x20  numbers of the sounds
        aRandomizer m_smallCrowdOrder;    // +0x34
        bool        m_usesLowFrequency;   // +0x48  the rear sound goes to the low frequency speaker too; always true
        int32_t     m_movements;          // +0x4C  flags of what the bystanders do, for msgCrowd::kCompound
        float       m_movementWeights[3]; // +0x50
    };

    pongAmbiencePlayer();                       // @ 0x821B8918
    ~pongAmbiencePlayer() override;             // [0] @ 0x821B8C90
    pongAmbiencePlayer(const pongAmbiencePlayer&) = delete;
    pongAmbiencePlayer& operator=(const pongAmbiencePlayer&) = delete;

    void Start();                                                  // @ 0x821B8D60
    void Stop();                                                   // @ 0x821B9028
    void Update();                                                 // @ 0x821BBC68

    void WelcomePlayers();                                         // @ 0x821B9198
    void PlayNoise();                                              // @ 0x821B9278
    void PlaySpecialNoise(bool isSuperSpecial);                    // @ 0x821B9410

    // Reactions to messages. A player is 0 or 1.
    void OnGameWon(bool isMatch);                                  // @ 0x821B9650
    void OnClosePoint(int32_t winner);                             // @ 0x821B97F0
    void EndCheering();                                            // @ 0x821B99D8
    void Cheer();                                                  // @ 0x821B9AC0
    void OnPointScored();                                          // @ 0x821B9B70
    void OnServeFault(int32_t loser);                              // @ 0x821B9D00
    void OnServiceAce(int32_t winner);                             // @ 0x821B9E10
    void OnNetBall(int32_t loser);                                 // @ 0x821B9F40
    void OnLungeMissed(int32_t loser, bool isFar);                 // @ 0x821BA080
    void OnLungeHit(int32_t player, bool isFar);                   // @ 0x821BA290
    void OnWinningShot(int32_t loser);                             // @ 0x821BA360
    void OnWhiff(int32_t loser);                                   // @ 0x821BA508
    void OnTableEdge();                                            // @ 0x821BA5F8
    void OnTableEdgeMissed(int32_t loser);                        // @ 0x821BA6C0
    void OnTableEdgeReturned(int32_t player);                     // @ 0x821BA808
    void OnFocusShot(int32_t player, bool isLanded);               // @ 0x821BA980
    void OnSoftShot(int32_t player, bool isLanded);                // @ 0x821BAB18
    void OnBallHitPlayer(int32_t loser);                           // @ 0x821BAD38
    void OnLobApex();                                              // @ 0x821BAED0
    void Applaud();                                                // @ 0x821BAFE0
    void OnPostPointScene(bool isGame, bool isMatch, int32_t winner, int32_t shownPlayer);  // @ 0x821BB060
    void OnMatchPoint(int32_t player);                             // @ 0x821BB7C0
    void OnAnticipationCamera(int32_t player, int32_t scene);      // @ 0x821BBA90

    void ForcePriorityDrop(bool evenInAnticipateRally);            // @ 0x821BC098
    void React(int32_t reaction, int32_t priority, float delay);   // @ 0x821BC2F8
    bool PlayCue(const char* pName, int32_t number, bool usesLowFrequency, int32_t movements, float weight0, float weight1,
                 float weight2, int32_t priority);                 // @ 0x821BC440

    bool IsCueActive() const { return m_pCueFront || m_pCueSurround; }
    bool IsSlowMotionCuePlaying() const {
        return IsCueActive() && (m_reaction == kMatchPointChant || m_reaction == kAnticipationChant ||
                                 m_reaction == kAnticipateFeet || m_reaction == kDeepRallyCheer);
    }

    static constexpr float kDefaultDelay = -1.0f;  // for React: the one from pongAudioTuning

    bool              m_isStarted = false;           // +0x04
    bool              m_hasCrowd = false;            // +0x05
    bool              m_reservedFlag = false;        // +0x06  only cleared, purpose unknown
    bool              m_isDeepRally = false;         // +0x07  the current rally has reached the threshold
    float             m_lastDeepRally = 0.0f;        // +0x08  plyrIntensityMgr::m_lastDeepRally at the last point
    bool              m_hasTouchedTableEdge = false;  // +0x0C  the last shot
    int32_t           m_numEmoteChants = 0;          // +0x10
    int32_t           m_reservedAfterEmoteChants = 0;  // +0x14  only cleared, purpose unknown
    int32_t           m_numAnticipationChants = 0;   // +0x18
    bool              m_hasChantedAtMatchPoint = false;  // +0x1C
    bool              m_hasStampedFeet = false;      // +0x1D
    int32_t           m_game = 1;                    // +0x20  number of the game
    rage::audControl  m_front;                       // +0x24
    rage::audControl  m_surround;                    // +0x6C
    rage::audControl  m_roomTone;                    // +0xB4
    rage::audControl* m_pCueFront = nullptr;         // +0xFC  from the pool of the audio manager
    rage::audControl* m_pCueSurround = nullptr;      // +0x100
    CrowdCue*         m_apCues[kNumCrowdReactions];  // +0x104
    float             m_priorityDropTime;            // +0x1B8  seconds left
    float             m_idleTime;                    // +0x1BC  seconds left until a noise
    float             m_bigCheerTime = 0.0f;         // +0x1C0  time of the match during the last one
    bool              m_isPointAfterBigCheer = false;  // +0x1C4
    int32_t           m_priority = 0;                // +0x1C8  of the current cue
    float             m_cueLength = 0.0f;            // +0x1CC  seconds
    float             m_cueTime = 0.0f;              // +0x1D0  seconds
    bool              m_isCueEnding = false;         // +0x1D4
    bool              m_isShortCueMoving = false;    // +0x1D5
    int32_t           m_reaction = kNoReaction;      // +0x1D8  current or last pongCrowdReaction
    float             m_pendingDelay = 0.0f;         // +0x1DC
    int32_t           m_pendingPriority = 4;         // +0x1E0
    int32_t           m_pendingReaction = kNoReaction;  // +0x1E4
    int32_t*          m_pLastSpecialNoises;          // +0x1E8  one per level
    int32_t*          m_pLastSuperSpecialNoises;     // +0x1EC  one per level

    /** Does not use the object. @ 0x821BC220 */
    static bool IsTournamentFinal();

private:
    bool IsHomeLevel(int32_t player) const;                        // @ 0x821BC110
    bool IsAgainstHomePlayer(int32_t player) const;
    bool IsFavorite(int32_t player) const;                         // @ 0x821BC160
};
static_assert(offsetof(pongAmbiencePlayer, m_reaction) == 0x1D8 || sizeof(void*) != 4, "layout");
