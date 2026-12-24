/**
 * pong_audio_tuning.cpp — pongAudioTuning
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_audio_tuning.hpp"

#include "pong_audio_data.hpp"
#include "rage/audio/aud_text_file.hpp"

pongAudioTuning* g_pAudioTuning = nullptr;

namespace {

/** Reads labelled values one after the other. Inlined in the original. */
class ValueReader {
public:
    explicit ValueReader(fiStreamBuf* pStream) { rage::audOpenTokenizer(&m_tokenizer, "global.data", pStream); }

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
    rage::fiAsciiTokenizer m_tokenizer;
};

}  // namespace

/** pongAudioTuning::Load @ 0x821BCC40 | size: 0x1BE8 — the values in the file have a different order. */
bool pongAudioTuning::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/audio");
    auto* const pStream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, "global", "data", 0, 1));
    const bool isFound = pStream != nullptr;
    if (isFound) {
        ValueReader reader(pStream);
        reader.Read(m_numMenuSongs);
        reader.Read(m_streamBufferSizes);
        reader.Read(m_loadFinishedDelay);
        reader.Read(m_announcerEffect);
        reader.Read(m_voiceEffect);
        reader.Read(m_focusEffects);
        reader.Read(m_unk044);
        reader.Read(m_unk048);

        reader.Read(m_announcerParameter5);
        reader.Read(m_announcerParameter2);
        reader.Read(m_announcerParameter6);
        reader.Read(m_announcerParameter14);
        reader.Read(m_announcerParameter15);
        reader.Read(m_announcerReverbLevel);
        reader.Read(m_announcerLevel);
        reader.Read(m_voiceParameter5);
        reader.Read(m_timeWarpVoiceParameter5);
        reader.Read(m_voiceParameter2);
        reader.Read(m_voiceParameter6);
        reader.Read(m_timeWarpVoiceParameter6);
        reader.Read(m_voiceParameter14);
        reader.Read(m_voiceParameter15);
        reader.Read(m_voiceReverbLevel);
        reader.Read(m_voiceLevel);
        reader.Read(m_impactReverbVolumes);
        reader.Read(m_narratorProbability);
        reader.Read(m_narratorDelay);

        reader.Read(m_focusReverbLevel01);
        reader.Read(m_focusLevel01);
        reader.Read(m_focusReverbLevel23);
        reader.Read(m_focusLevel23);
        reader.Read(m_focusReverbLevel4);
        reader.Read(m_focusLevel4);
        reader.Read(m_focusResonance);
        reader.Read(m_focusResonance5);
        reader.Read(m_focusCutoffOffset5);

        reader.Read(m_announcerDelay);
        reader.Read(m_scoreProbability);
        reader.Read(m_bothScoresProbability);
        reader.Read(m_calloutDelay);
        reader.Read(m_fanProbability);
        reader.Read(m_postPointCalloutDelay);
        reader.Read(m_emoteReverbVolume);
        reader.Read(m_anticipationCalloutDelay);
        reader.Read(m_calloutMessageDelay);
        reader.Read(m_announcerBoredomProbability);
        reader.Read(m_boredomProbability);
        reader.Read(m_boredomTime);
        reader.Read(m_shutUpProbability);
        reader.Read(m_heckleProbability);
        reader.Read(m_heckleSupportFactor);
        reader.Read(m_heckleLeads);
        reader.Read(m_noiseDelay);
        reader.Read(m_specialNoiseDelay);
        reader.Read(m_superSpecialNoiseDelay);
        reader.Read(m_priorityDropDelay);
        reader.Read(m_cueEndingTime);
        reader.Read(m_shortCueMoveTime);
        reader.Read(m_idleNoiseDelay);
        reader.Read(m_reactionDelay);
        reader.Read(m_maxEmoteChants);
        reader.Read(m_maxAnticipationChants);
        reader.Read(m_unk1AC);
        reader.Read(m_matchPointChantPercent);

        reader.Read(m_slowMotionFadeRate);
        reader.Read(m_slowMotionReturnRate);
        reader.Read(m_postPointVolume);
        reader.Read(m_postPointFadeRate);
        reader.Read(m_postPointReturnRate);
        reader.Read(m_gameAmbienceVolume);
        reader.Read(m_gameAmbienceFadeRate);
        reader.Read(m_gameAmbienceReturnRate);
        reader.Read(m_loadingUiVolume);
        reader.Read(m_loadingUiFadeRate);
        reader.Read(m_loadingUiReturnRate);
        reader.Read(m_replayRallyVolume);
        reader.Read(m_replayRallyFadeRate);
        reader.Read(m_replayRallyReturnRate);
        reader.Read(m_footworkVolume);
        reader.Read(m_focusResonanceThreshold);
        reader.Read(m_focusCutoff);
        reader.Read(m_focusFadeRate);
        reader.Read(m_focusReturnRate);

        reader.Read(m_unk1B4);
        reader.Read(m_rallyHitStart);
        reader.Read(m_rallyHitMinVolume);
        reader.Read(m_unk1C0);
        reader.Read(m_footSoundChances);
        reader.Read(m_minFootSoundInterval);
        reader.Read(m_playsFootSoundsAtRest);
        reader.Read(m_minRollContacts);
        for (int32_t option = 1; option >= 0; --option) {
            reader.Read(m_unk1EC[option]);
            reader.Read(m_unk1F0[option]);
            reader.Read(m_unk1F8[option]);
            reader.Read(m_unk200[option]);
            reader.Read(m_unk208[option]);
            reader.Read(m_unk210[option]);
            reader.Read(m_unk218[option]);
        }
        for (int32_t option = 1; option >= 0; --option) {
            reader.Read(m_isMasteringEnabled[option]);
            reader.Read(m_masteringParameter8[option]);
            reader.Read(m_masteringParameter2[option]);
            reader.Read(m_masteringParameter15[option]);
            reader.Read(m_masteringParameter14[option]);
            reader.Read(m_masteringParameter4[option]);
            reader.Read(m_masteringParameter3[option]);
            reader.Read(m_masteringParameter16[option]);
        }
        fiStreamBuf_Close(pStream);
    }
    --g_assetManager.m_folderDepth;
    g_pGameData->m_unk128 = m_unk1C0;
    return isFound;
}
