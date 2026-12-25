/**
 * pong_audio_tuning.hpp — values from tune/audio/global.data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

/**
 * 0x25C bytes. The file has a label in front of every value. The game skips the labels; the names of the fields are made
 * from them.
 */
struct pongAudioTuning {
    bool Load();  // @ 0x821BCC40

    static constexpr int32_t kNumStreamBuffers = 7;  // that are allocated

    int32_t m_numFeMusicBanks;           // +0x000  songs FEMUSIC_01 onwards
    int32_t m_bankSlotSizes[kNumStreamBuffers];  // +0x004  FE, HUD, BALL, VOP0, VOP1, LS, FS
    int32_t m_loadingMusicFadeoutMs;     // +0x020  milliseconds, see hudLoadingScreen::PostReady
    int32_t m_announcerDelayFxIndex;     // +0x024
    int32_t m_ballDelayFxIndex;          // +0x028
    int32_t m_lpfIndices[6];             // +0x02C  crowd and ambience (front, surround), room tone, music; see pongAudioEffectManager
    bool    m_useFrequencyDucking;       // +0x044
    float   m_speechBandstopCenterFreq;  // +0x048
    float   m_speechBandstopBandwidth;   // +0x04C
    float   m_announcerDelayTime;        // +0x050  parameters of the announcer's effect
    float   m_announcerDelayGain;        // +0x054
    float   m_announcerDelayFeedback;    // +0x058
    float   m_announcerDelayOutputWet;   // +0x05C
    float   m_announcerDelayOutputDry;   // +0x060
    float   m_announcerDelayHighcutHz;   // +0x064
    float   m_announcerDelayLowcutHz;    // +0x068
    float   m_ballDelayTime;             // +0x06C  parameters of m_ballDelayFxIndex
    float   m_ballDelayTimeSlowmo;       // +0x070
    float   m_ballDelayGain;             // +0x074
    float   m_ballDelayFeedback;         // +0x078
    float   m_ballDelayFeedbackSlowmo;   // +0x07C
    float   m_ballDelayOutputWet;        // +0x080
    float   m_ballDelayOutputDry;        // +0x084
    float   m_ballDelayHighcutHz;        // +0x088
    float   m_ballDelayLowcutHz;         // +0x08C
    float   m_ballReverbSends[6];        // +0x090  soft, medium, hard, smash, net, cheat
    float   m_narratorCommentProbability;  // +0x0A8  that he comments on the same progress again
    float   m_narratorLineTimerSeconds;         // +0x0AC  seconds between two cues, at random up to 20 % more or less
    float   m_crowdLpfOutputWet;         // +0x0B0  of the first two focus effects
    float   m_crowdLpfOutputDry;         // +0x0B4
    float   m_ambienceLpfOutputWet;      // +0x0B8
    float   m_ambienceLpfOutputDry;      // +0x0BC
    float   m_roomtoneLpfOutputWet;      // +0x0C0
    float   m_roomtoneLpfOutputDry;      // +0x0C4
    float   m_crowdLpfResonance;         // +0x0C8  of the first two focus effects without focus
    float   m_musicLpfResonance;         // +0x0CC
    float   m_musicLpfFudgeFactorHz;     // +0x0D0  the last focus effect cuts off this much lower
    float   m_announcerLineTimerSeconds;        // +0x0D4  seconds between two cues, at random up to 20 % more or less
    float   m_announcerShortScoreProb;  // +0x0D8  that the announcer says the score after a point
    float   m_announcerReverseShortScoreProb;  // +0x0DC  that the announcer says the score from both views
    float   m_fanCalloutTimer[2];        // +0x0E0  limits of a random interval between two callouts of fans, seconds
    float   m_fanCalloutProbabilities[5];  // +0x0E8  of a fan's callout, for five steps of the progress of the match
    float   m_emoteCalloutDelay[2];      // +0x0FC  the same after the start of a scene
    float   m_emoteReverbVolume;         // +0x104
    float   m_antCamCalloutDelay[2];     // +0x108  likewise
    float   m_fanCalloutLookatDelaySeconds;     // +0x110  seconds from a fan's callout to the message about it
    float   m_announcerBoredomProbability;  // +0x114  that it is the announcer who is bored
    float   m_boredomCalloutProbability; // +0x118
    float   m_boredomCalloutTimerSeconds;       // +0x11C  seconds without a hit
    float   m_fanResponseProbability;    // +0x120  of the answer to a fan's callout out of boredom
    float   m_fanHeckleProbability;      // +0x124
    float   m_fanHeckleRegionalModifier; // +0x128  the more fans of the opponent, the less probable
    float   m_fanNoizTimer[2];           // +0x12C  between two noises of the level, seconds
    float   m_noizSpecialTimer[2];       // +0x134  the same, minutes
    float   m_noizSuperTimer[2];         // +0x13C  the same, minutes
    float   m_cheerPriorityDecaySeconds;        // +0x144  seconds until any reaction of the crowd may replace the last one
    float   m_cheerEndingThresholdSeconds;      // +0x148  seconds before the end of a cue at which the crowd stops moving
    float   m_shortCheerStopTimeSeconds;        // +0x14C  the same from the start of a cue that is not longer than that
    float   m_crowdSilenceTimerSeconds;         // +0x150  seconds until a silent crowd makes a noise
    float   m_crowdPrescienceDelaySeconds;      // +0x154  seconds
    float   m_slomoDuckingRate;          // +0x158  all rates are volume per second
    float   m_slomoUnduckingRate;        // +0x15C
    float   m_emoteSpeechDuckingFactor;  // +0x160  music and crowd, see pongControlGroup::UpdateFades
    float   m_emoteSpeechDuckingRate;    // +0x164  rate
    float   m_emoteSpeechUnduckingRate;  // +0x168  return rate
    float   m_ambIngameDuckingFactor;    // +0x16C  ambience
    float   m_ambIngameDuckingRate;      // +0x170  rate
    float   m_ambIngameUnduckingRate;    // +0x174  return rate
    float   m_uiLoadingDuckingFactor;    // +0x178  user interface
    float   m_uiLoadingDuckingRate;      // +0x17C  rate
    float   m_uiLoadingUnduckingRate;    // +0x180  return rate
    float   m_rallyFxDuckingFactor;      // +0x184  rally effects
    float   m_rallyFxDuckingRate;        // +0x188  rate, also for the footwork
    float   m_rallyFxUnduckingRate;      // +0x18C  return rate
    float   m_introFootworkDuckingFactor;  // +0x190  footwork
    float   m_rallyFilterResReductionStart;  // +0x194  the resonance falls below this amount
    float   m_rallyFilterCutoffFrequency;  // +0x198  Hz with full focus
    float   m_rallyFilterSweepRateDown;  // +0x19C
    float   m_rallyFilterSweepRateUp;    // +0x1A0
    int32_t m_maxEmoteChantsPerMatch;    // +0x1A4  per match
    int32_t m_maxAntChantsPerGame;       // +0x1A8  per game
    int32_t m_maxRallyChantsPerMatch;    // +0x1AC
    float   m_matchPointChantProbability;  // +0x1B0  in percent
    float   m_rallyHeartbeatStartDepth;  // +0x1B4
    float   m_rallyPaddlehitStartDepth;  // +0x1B8  rally intensity above which BALL_PADDLE_RALLYHIT is played
    float   m_rallyPaddlehitStartVolume; // +0x1BC  its volume there, 1 at intensity 1
    int32_t m_minRallyDepthDifferential; // +0x1C0  copied to gdGameData
    float   m_rallyFootworkProbabilities[2]; // +0x1C4  of a run and of a side step, the rest is a scuff
    float   m_footworkMinTime;           // +0x1CC  seconds
    bool    m_alwaysUseProceduralFootsteps; // +0x1D0  also looks at the feet of a player who does not move
    int32_t m_tableSettleBounceCount;    // +0x1D4  bounces on the table before the ball rolls
    int32_t m_bogusBallImpactCount;      // +0x1D8  the same away from the table
    int32_t m_heckleMargins[4];          // +0x1DC  minimum lead for games to 5, 7, 11 and 21 points
    // Pairs, one for each value of gdOptionsValues::m_speakers.
    bool    m_isCompressorEnabled[2];    // +0x1EC
    float   m_compressorThreshold[2];    // +0x1F0
    float   m_compressorGain[2];         // +0x1F8
    float   m_compressorRatio[2];        // +0x200
    float   m_compressorAttack[2];       // +0x208
    float   m_compressorRelease[2];      // +0x210
    float   m_compressorAverage[2];      // +0x218
    bool    m_isSpeakerCompensationEnabled[2];  // +0x220
    int32_t m_speakerCompensationFilterMode[2];  // +0x224  parameters of the effect of the final mix
    float   m_speakerCompensationGain[2];  // +0x22C
    float   m_speakerCompensationFreqLow[2];  // +0x234
    float   m_speakerCompensationFreqHigh[2];  // +0x23C
    float   m_speakerCompensationGainLow[2];  // +0x244
    float   m_speakerCompensationGainHigh[2];  // +0x24C
    float   m_speakerCompensationSlope[2];  // +0x254
};
static_assert(offsetof(pongAudioTuning, m_crowdLpfResonance) == 0xC8, "tuning layout");
static_assert(offsetof(pongAudioTuning, m_slomoDuckingRate) == 0x158, "tuning layout");
static_assert(offsetof(pongAudioTuning, m_isCompressorEnabled) == 0x1EC, "tuning layout");
static_assert(sizeof(pongAudioTuning) == 0x25C, "tuning layout");

extern pongAudioTuning* g_pAudioTuning;  // @ 0x8271A398
