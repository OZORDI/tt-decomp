/**
 * pong_audio_tuning.hpp — values from tune/audio/global.data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

/**
 * 0x25C bytes. The file has a label in front of every value, but the game skips the labels, so that the original names
 * are not known.
 */
struct pongAudioTuning {
    bool Load();  // @ 0x821BCC40

    static constexpr int32_t kNumStreamBuffers = 7;  // that are allocated

    int32_t m_numMenuSongs;              // +0x000  songs FEMUSIC_01 onwards
    int32_t m_streamBufferSizes[kNumStreamBuffers];  // +0x004
    int32_t m_loadFinishedDelay;         // +0x020  milliseconds, see hudLoadingScreen::PostReady
    int32_t m_announcerEffect;           // +0x024
    int32_t m_voiceEffect;               // +0x028
    int32_t m_focusEffects[6];           // +0x02C  see pongAudioEffectManager
    bool    m_unk044;                    // +0x044
    float   m_unk048[2];                 // +0x048
    float   m_announcerParameter5;       // +0x050  parameters of the announcer's effect
    float   m_announcerParameter2;       // +0x054
    float   m_announcerParameter6;       // +0x058
    float   m_announcerReverbLevel;      // +0x05C
    float   m_announcerLevel;            // +0x060
    float   m_announcerParameter14;      // +0x064
    float   m_announcerParameter15;      // +0x068
    float   m_voiceParameter5;           // +0x06C  parameters of m_voiceEffect
    float   m_timeWarpVoiceParameter5;   // +0x070
    float   m_voiceParameter2;           // +0x074
    float   m_voiceParameter6;           // +0x078
    float   m_timeWarpVoiceParameter6;   // +0x07C
    float   m_voiceReverbLevel;          // +0x080
    float   m_voiceLevel;                // +0x084
    float   m_voiceParameter14;          // +0x088
    float   m_voiceParameter15;          // +0x08C
    float   m_impactReverbVolumes[6];    // +0x090
    float   m_narratorProbability;       // +0x0A8  that he comments on the same progress again
    float   m_narratorDelay;             // +0x0AC  seconds between two cues, at random up to 20 % more or less
    float   m_focusReverbLevel01;        // +0x0B0  of the first two focus effects
    float   m_focusLevel01;              // +0x0B4
    float   m_focusReverbLevel23;        // +0x0B8
    float   m_focusLevel23;              // +0x0BC
    float   m_focusReverbLevel4;         // +0x0C0
    float   m_focusLevel4;               // +0x0C4
    float   m_focusResonance;            // +0x0C8  of the first two focus effects without focus
    float   m_focusResonance5;           // +0x0CC
    float   m_focusCutoffOffset5;        // +0x0D0  the last focus effect cuts off this much lower
    float   m_announcerDelay;            // +0x0D4  seconds between two cues, at random up to 20 % more or less
    float   m_scoreProbability;          // +0x0D8  that the announcer says the score after a point
    float   m_bothScoresProbability;     // +0x0DC  that the announcer says the score from both views
    float   m_calloutDelay[2];           // +0x0E0  limits of a random interval between two callouts of fans, seconds
    float   m_fanProbability[5];         // +0x0E8  of a fan's callout, for five steps of the progress of the match
    float   m_postPointCalloutDelay[2];  // +0x0FC  the same after the start of a scene
    float   m_emoteReverbVolume;         // +0x104
    float   m_anticipationCalloutDelay[2];  // +0x108  likewise
    float   m_calloutMessageDelay;       // +0x110  seconds from a fan's callout to the message about it
    float   m_announcerBoredomProbability;  // +0x114  that it is the announcer who is bored
    float   m_boredomProbability;        // +0x118
    float   m_boredomTime;               // +0x11C  seconds without a hit
    float   m_shutUpProbability;         // +0x120  of the answer to a fan's callout out of boredom
    float   m_heckleProbability;         // +0x124
    float   m_heckleSupportFactor;       // +0x128  the more fans of the opponent, the less probable
    float   m_noiseDelay[2];             // +0x12C  between two noises of the level, seconds
    float   m_specialNoiseDelay[2];      // +0x134  the same, minutes
    float   m_superSpecialNoiseDelay[2];  // +0x13C  the same, minutes
    float   m_priorityDropDelay;         // +0x144  seconds until any reaction of the crowd may replace the last one
    float   m_cueEndingTime;             // +0x148  seconds before the end of a cue at which the crowd stops moving
    float   m_shortCueMoveTime;          // +0x14C  the same from the start of a cue that is not longer than that
    float   m_idleNoiseDelay;            // +0x150  seconds until a silent crowd makes a noise
    float   m_reactionDelay;             // +0x154  seconds
    float   m_slowMotionFadeRate;        // +0x158  all rates are volume per second
    float   m_slowMotionReturnRate;      // +0x15C
    float   m_postPointVolume;           // +0x160  music and crowd, see pongControlGroup::UpdateFades
    float   m_postPointFadeRate;         // +0x164  rate
    float   m_postPointReturnRate;       // +0x168  return rate
    float   m_gameAmbienceVolume;        // +0x16C  ambience
    float   m_gameAmbienceFadeRate;      // +0x170  rate
    float   m_gameAmbienceReturnRate;    // +0x174  return rate
    float   m_loadingUiVolume;           // +0x178  user interface
    float   m_loadingUiFadeRate;         // +0x17C  rate
    float   m_loadingUiReturnRate;       // +0x180  return rate
    float   m_replayRallyVolume;         // +0x184  rally effects
    float   m_replayRallyFadeRate;       // +0x188  rate, also for the footwork
    float   m_replayRallyReturnRate;     // +0x18C  return rate
    float   m_footworkVolume;            // +0x190  footwork
    float   m_focusResonanceThreshold;   // +0x194  the resonance falls below this amount
    float   m_focusCutoff;               // +0x198  Hz with full focus
    float   m_focusFadeRate;             // +0x19C
    float   m_focusReturnRate;           // +0x1A0
    int32_t m_maxEmoteChants;            // +0x1A4  per match
    int32_t m_maxAnticipationChants;     // +0x1A8  per game
    int32_t m_unk1AC;                    // +0x1AC
    float   m_matchPointChantPercent;    // +0x1B0  probability
    float   m_unk1B4;                    // +0x1B4
    float   m_rallyHitStart;             // +0x1B8  rally intensity above which BALL_PADDLE_RALLYHIT is played
    float   m_rallyHitMinVolume;         // +0x1BC  its volume there, 1 at intensity 1
    int32_t m_unk1C0;                    // +0x1C0
    float   m_footSoundChances[2];       // +0x1C4  of a run and of a side step, the rest is a scuff
    float   m_minFootSoundInterval;      // +0x1CC  seconds
    bool    m_playsFootSoundsAtRest;     // +0x1D0  also looks at the feet of a player who does not move
    int32_t m_minRollContacts[2];        // +0x1D4
    int32_t m_heckleLeads[4];            // +0x1DC  minimum lead for games to 5, 7, 11 and 21 points
    // Pairs, one for each value of pongAudioOptionsView::m_masteringOption.
    bool    m_unk1EC[2];                 // +0x1EC
    float   m_unk1F0[2];                 // +0x1F0
    float   m_unk1F8[2];                 // +0x1F8
    float   m_unk200[2];                 // +0x200
    float   m_unk208[2];                 // +0x208
    float   m_unk210[2];                 // +0x210
    float   m_unk218[2];                 // +0x218
    bool    m_isMasteringEnabled[2];     // +0x220
    int32_t m_masteringParameter8[2];    // +0x224  parameters of the effect of the final mix
    float   m_masteringParameter2[2];    // +0x22C
    float   m_masteringParameter15[2];   // +0x234
    float   m_masteringParameter14[2];   // +0x23C
    float   m_masteringParameter4[2];    // +0x244
    float   m_masteringParameter3[2];    // +0x24C
    float   m_masteringParameter16[2];   // +0x254
};
static_assert(offsetof(pongAudioTuning, m_focusResonance) == 0xC8, "tuning layout");
static_assert(offsetof(pongAudioTuning, m_slowMotionFadeRate) == 0x158, "tuning layout");
static_assert(offsetof(pongAudioTuning, m_unk1EC) == 0x1EC, "tuning layout");
static_assert(sizeof(pongAudioTuning) == 0x25C, "tuning layout");

extern pongAudioTuning* g_pAudioTuning;  // @ 0x8271A398
