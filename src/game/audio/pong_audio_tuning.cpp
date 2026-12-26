/**
 * pong_audio_tuning.cpp — pongAudioTuning
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_audio_tuning.hpp"

#include "pong_audio_data.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/fiAssetManager.hpp"

pongAudioTuning* g_pAudioTuning = nullptr;

namespace {

/** Reads labelled values one after the other. Inlined in the original. */
class ValueReader {
public:
    explicit ValueReader(fiStream* pStream) { rage::audOpenTokenizer(&m_tokenizer, "global.data", pStream); }

    void Read(int32_t& value) {
        rage::audSkipLabel(&m_tokenizer);
        value = m_tokenizer.GetInt();
    }
    void Read(float& value) {
        rage::audSkipLabel(&m_tokenizer);
        value = m_tokenizer.GetFloat();
    }
    void Read(bool& value) {
        rage::audSkipLabel(&m_tokenizer);
        value = m_tokenizer.GetInt() != 0;
    }
    template <typename T, int32_t kCount>
    void Read(T (&values)[kCount]) {
        for (T& value : values) {
            Read(value);
        }
    }

private:
    rage::fiTokenizer m_tokenizer;
};

}  // namespace

/** pongAudioTuning::Load @ 0x821BCC40 | size: 0x1BE8 — the values in the file have a different order. */
bool pongAudioTuning::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/audio");
    auto* const pStream = static_cast<fiStream*>(fiStream_OpenAll(&g_assetManager, "global", "data", 0, 1));
    const bool isFound = pStream != nullptr;
    if (isFound) {
        ValueReader reader(pStream);
        reader.Read(m_numFeMusicBanks);
        reader.Read(m_bankSlotSizes);
        reader.Read(m_loadingMusicFadeoutMs);
        reader.Read(m_announcerDelayFxIndex);
        reader.Read(m_ballDelayFxIndex);
        reader.Read(m_lpfIndices);
        reader.Read(m_useFrequencyDucking);
        reader.Read(m_speechBandstopCenterFreq);
        reader.Read(m_speechBandstopBandwidth);

        reader.Read(m_announcerDelayTime);
        reader.Read(m_announcerDelayGain);
        reader.Read(m_announcerDelayFeedback);
        reader.Read(m_announcerDelayHighcutHz);
        reader.Read(m_announcerDelayLowcutHz);
        reader.Read(m_announcerDelayOutputWet);
        reader.Read(m_announcerDelayOutputDry);
        reader.Read(m_ballDelayTime);
        reader.Read(m_ballDelayTimeSlowmo);
        reader.Read(m_ballDelayGain);
        reader.Read(m_ballDelayFeedback);
        reader.Read(m_ballDelayFeedbackSlowmo);
        reader.Read(m_ballDelayHighcutHz);
        reader.Read(m_ballDelayLowcutHz);
        reader.Read(m_ballDelayOutputWet);
        reader.Read(m_ballDelayOutputDry);
        reader.Read(m_ballReverbSends);
        reader.Read(m_narratorCommentProbability);
        reader.Read(m_narratorLineTimerSeconds);

        reader.Read(m_crowdLpfOutputWet);
        reader.Read(m_crowdLpfOutputDry);
        reader.Read(m_ambienceLpfOutputWet);
        reader.Read(m_ambienceLpfOutputDry);
        reader.Read(m_roomtoneLpfOutputWet);
        reader.Read(m_roomtoneLpfOutputDry);
        reader.Read(m_crowdLpfResonance);
        reader.Read(m_musicLpfResonance);
        reader.Read(m_musicLpfFudgeFactorHz);

        reader.Read(m_announcerLineTimerSeconds);
        reader.Read(m_announcerShortScoreProb);
        reader.Read(m_announcerReverseShortScoreProb);
        reader.Read(m_fanCalloutTimer);
        reader.Read(m_fanCalloutProbabilities);
        reader.Read(m_emoteCalloutDelay);
        reader.Read(m_emoteReverbVolume);
        reader.Read(m_antCamCalloutDelay);
        reader.Read(m_fanCalloutLookatDelaySeconds);
        reader.Read(m_announcerBoredomProbability);
        reader.Read(m_boredomCalloutProbability);
        reader.Read(m_boredomCalloutTimerSeconds);
        reader.Read(m_fanResponseProbability);
        reader.Read(m_fanHeckleProbability);
        reader.Read(m_fanHeckleRegionalModifier);
        reader.Read(m_heckleMargins);
        reader.Read(m_fanNoizTimer);
        reader.Read(m_noizSpecialTimer);
        reader.Read(m_noizSuperTimer);
        reader.Read(m_cheerPriorityDecaySeconds);
        reader.Read(m_cheerEndingThresholdSeconds);
        reader.Read(m_shortCheerStopTimeSeconds);
        reader.Read(m_crowdSilenceTimerSeconds);
        reader.Read(m_crowdPrescienceDelaySeconds);
        reader.Read(m_maxEmoteChantsPerMatch);
        reader.Read(m_maxAntChantsPerGame);
        reader.Read(m_maxRallyChantsPerMatch);
        reader.Read(m_matchPointChantProbability);

        reader.Read(m_slomoDuckingRate);
        reader.Read(m_slomoUnduckingRate);
        reader.Read(m_emoteSpeechDuckingFactor);
        reader.Read(m_emoteSpeechDuckingRate);
        reader.Read(m_emoteSpeechUnduckingRate);
        reader.Read(m_ambIngameDuckingFactor);
        reader.Read(m_ambIngameDuckingRate);
        reader.Read(m_ambIngameUnduckingRate);
        reader.Read(m_uiLoadingDuckingFactor);
        reader.Read(m_uiLoadingDuckingRate);
        reader.Read(m_uiLoadingUnduckingRate);
        reader.Read(m_rallyFxDuckingFactor);
        reader.Read(m_rallyFxDuckingRate);
        reader.Read(m_rallyFxUnduckingRate);
        reader.Read(m_introFootworkDuckingFactor);
        reader.Read(m_rallyFilterResReductionStart);
        reader.Read(m_rallyFilterCutoffFrequency);
        reader.Read(m_rallyFilterSweepRateDown);
        reader.Read(m_rallyFilterSweepRateUp);

        reader.Read(m_rallyHeartbeatStartDepth);
        reader.Read(m_rallyPaddlehitStartDepth);
        reader.Read(m_rallyPaddlehitStartVolume);
        reader.Read(m_minRallyDepthDifferential);
        reader.Read(m_rallyFootworkProbabilities);
        reader.Read(m_footworkMinTime);
        reader.Read(m_alwaysUseProceduralFootsteps);
        reader.Read(m_tableSettleBounceCount);
        reader.Read(m_bogusBallImpactCount);
        for (int32_t option = 1; option >= 0; --option) {
            reader.Read(m_isCompressorEnabled[option]);
            reader.Read(m_compressorThreshold[option]);
            reader.Read(m_compressorGain[option]);
            reader.Read(m_compressorRatio[option]);
            reader.Read(m_compressorAttack[option]);
            reader.Read(m_compressorRelease[option]);
            reader.Read(m_compressorAverage[option]);
        }
        for (int32_t option = 1; option >= 0; --option) {
            reader.Read(m_isSpeakerCompensationEnabled[option]);
            reader.Read(m_speakerCompensationFilterMode[option]);
            reader.Read(m_speakerCompensationGain[option]);
            reader.Read(m_speakerCompensationFreqLow[option]);
            reader.Read(m_speakerCompensationFreqHigh[option]);
            reader.Read(m_speakerCompensationGainLow[option]);
            reader.Read(m_speakerCompensationGainHigh[option]);
            reader.Read(m_speakerCompensationSlope[option]);
        }
        fiStream_Close(pStream);
    }
    --g_assetManager.m_folderDepth;
    g_pGameData->m_minRallyDepthDifferential = m_minRallyDepthDifferential;
    return isFound;
}
