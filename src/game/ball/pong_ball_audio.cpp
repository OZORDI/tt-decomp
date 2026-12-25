/**
 * pong_ball_audio.cpp — The sounds of the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ball_audio.hpp"
#include "pong_ball_internal.hpp"

#include "game/player/pong_player.hpp"
#include "game/audio/pong_audio_manager.hpp"
#include "game/audio/pong_audio_tuning.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/player/ai_player.hpp"
#include "game/player/player_char_data.hpp"
#include "game/player/plyr_intensity_mgr.hpp"
#include "rage/audio/aud_control_pool.hpp"
#include "rage/audio/aud_driver.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "game/data/player_slots.hpp"
#include "game/data/gd_game_data.hpp"

#include <cstring>

using namespace pongGuest;

extern uint8_t  g_cheatStates[];           // @ 0x825C5EC8  options; [8] sounds of the game Pong, [0x30] big ball
extern void*    g_pLevelDataManager;       // @ 0x8271A310
extern void*    g_pIntensityMgr;           // @ 0x8271A308  plyrIntensityMgr
extern void*    g_pPlayerMgr;              // @ 0x82606430
extern void*    g_pInlineCinematics;       // @ 0x82606424
extern uint32_t g_frameNumber;             // @ 0x825CAEE0  number of the frame
extern float    g_audRealFrameTime;        // @ 0x825CAF0C  seconds
extern uint8_t  g_ballSoundOffsetEnabled;  // @ 0x8260656D
uint8_t         g_ballSoundOffsetBySpin = 0;  // @ 0x8260656E  its size depends on the spin
float           g_ballSpinSoundMargin = 0.0f;  // @ 0x82606584  how much more spin about X is needed than about Y

extern bool  IsOfflineMatch();                                                                // @ 0x822823E0
extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key);                 // @ 0x821DC2A0  a level
extern void  audControl_SetGroup(rage::audControl* pControl, rage::audControlGroup* pGroup);  // @ 0x821621B8
extern void  audControl_SetVolume(rage::audControl* pControl, float volume);           // @ 0x82162218
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);      // @ 0x820C0B40
extern "C" char* rage_strDuplicate(const char* text);                                  // @ 0x820C29E0

namespace {

constexpr float kImpactScale   = 0.0001f;  // @ 0x82079B18
constexpr int   kPaddleTypes   = 3;
constexpr int   kTrickyLoudness = 4;
constexpr int   kNetMaterial   = 15;
constexpr int   kFloorMaterial = 7;   // the one that is quieter near the floor of the table

/** By the loudness and the type of the paddle. @ 0x825C48EC */
const char* const kPaddleCues[][kPaddleTypes] = {
    {"BALL_PADDLE_SOFT", "BALL_PENPADDLE_SOFT", "BALL_PROPADDLE_SOFT"},
    {"BALL_PADDLE_MEDIUM", "BALL_PENPADDLE_MEDIUM", "BALL_PROPADDLE_MEDIUM"},
    {"BALL_PADDLE_HARD", "BALL_PENPADDLE_HARD", "BALL_PROPADDLE_HARD"},
    {"BALL_PADDLE_SMASH", "BALL_PENPADDLE_SMASH", "BALL_PROPADDLE_SMASH"},
    {"BALL_PADDLE_TRICKY", "BALL_PENPADDLE_TRICKY", "BALL_PROPADDLE_TRICKY"},
};
/** By the hit zone. @ 0x8202CF98 */
constexpr int32_t kZoneLoudness[] = {1, 1, 2, 1, 3, 2, 0, 0, 0, 1, 2, 1};

pongAudioManager* Manager() {
    return static_cast<pongAudioManager*>(g_pAudioManager);
}
void SetPosition(rage::audControl3d* sound, const vec3* position) {
    sound->SetPosition(*reinterpret_cast<const rage::audVector*>(position));
}

/** Bank with the sounds of the current level. */
const char* LevelBank() {
    return ReadGuestPtr<const char>(xmlNodeStruct_GetChild(g_pLevelDataManager, g_pGameData->m_level),
                                    0x28);
}
bool UsesPongSounds() {
    return g_cheatStates[8] != 0;
}
bool IsBigBall() {
    return g_cheatStates[0x30] && IsOfflineMatch();
}

/** The frames from `frame` until now are fewer than those of `seconds`. */
bool IsSoonAfter(uint32_t frame, float seconds) {
    return static_cast<double>(g_frameNumber - frame) < seconds / g_audRealFrameTime;
}

float Positive(float value) {
    return value > 0.0f ? value : 0.0f;
}
float Negative(float value) {
    return value < 0.0f ? -value : 0.0f;
}

void SendVoiceParameter(int32_t effect, uint32_t parameter, float value) {
    uint32_t arguments[3] = {static_cast<uint32_t>(effect), parameter, reinterpret_cast<const uint32_t&>(value)};
    rage::audDriver_Send(1, msgPlyr::kDeactivateReticle, arguments, 3);
}

}  // namespace

/** pongBallAudio::pongBallAudio @ 0x8228A7D8 | size: 0x404 */
pongBallAudio::pongBallAudio() {
    rage::audControl3d* const impact = &m_impactSound;
    rage::audControl3d* const paddle = &m_paddleSound;
    rage::audControl* const   focus  = &m_focusSound;
    rage::audControl3d* const roll   = &m_rollSound;
    rage::audControl3d* const spin   = &m_spinSound;

    impact->SetDistances(m_minimumDistance, m_maximumDistance);
    audControl_SetGroup(impact, Manager()->m_pBallGroup);
    impact->SetRolloff(0.0f);
    paddle->SetDistances(m_minimumDistance, m_maximumDistance);
    audControl_SetGroup(paddle, Manager()->m_pBallGroup);
    paddle->SetRolloff(0.0f);
    audControl_SetGroup(focus, Manager()->m_pBallGroup);
    focus->m_panTable = 0;
    focus->SetEffect(g_pAudioTuning->m_ballDelayFxIndex);
    audControl_SetVolume(focus, 0.0f);
    focus->m_effectVolume = 1.0f;
    focus->m_changes |= rage::kAudChangeEffectVolume;
    roll->SetDistances(m_minimumDistance, m_maximumDistance);
    audControl_SetGroup(roll, Manager()->m_pBallGroup);
    roll->SetReverbVolume(0.0f);
    roll->SetRolloff(0.0f);
    spin->SetDistances(m_spinMinimumDistance, m_spinMaximumDistance);
    spin->SetRolloff(m_spinRolloff);
    audControl_SetGroup(spin, Manager()->m_pHudGroup);

    fiAssetManager_PushFolder(&g_assetManager, "$\\audio");
    if (auto* const stream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, "ballsounds", "list", 0, 1))) {
        rage::fiAsciiTokenizer tokenizer;
        rage::audOpenTokenizer(&tokenizer, "ballsounds.list", stream);
        rage::audSkipLabel(&tokenizer);
        m_materialCount = tokenizer.rage::fiAsciiTokenizer::GetInt();
        m_materialNames = new char*[m_materialCount];
        for (int32_t i = 0; i < m_materialCount; ++i) {
            char name[0x40];
            tokenizer.rage::fiAsciiTokenizer::GetInt();  // its number
            tokenizer.rage::fiAsciiTokenizer::GetToken(name, 0x80);
            m_materialNames[i] = rage_strDuplicate(name);
        }
        fiStreamBuf_Close(stream);
    }
    --g_assetManager.m_folderDepth;
}

/** pongBallAudio::~pongBallAudio @ 0x8228ABE0 | size: 0x50 (body 0x8228AC30, size 0x124) */
pongBallAudio::~pongBallAudio() {
    if (m_materialNames != nullptr) {
        for (int32_t i = 0; i < m_materialCount; ++i)
            rage_free(m_materialNames[i]);
        delete[] m_materialNames;
    }
}

/**
 * pongBallAudio::PreImpact @ 0x8228AD58 | size: 0x974 (was pg_AD58_g; the name comes from its log text)
 *
 * After many contacts in a row it starts the sound of a rolling ball instead.
 * `material` counts for the level only.
 */
bool pongBallAudio::PreImpact(float impactSquared, int32_t collision, const vec3* position, int32_t material) {
    char name[0x80] = "";
    const bool isBigBall       = IsBigBall();
    const bool isPong          = UsesPongSounds();
    const bool hasOtherSounds  = isBigBall || isPong;
    const char* const bank     = LevelBank();
    const pongAudioTuning& tuning = *g_pAudioTuning;
    rage::audControl3d* const impact = &m_impactSound;
    rage::audControl3d* const roll   = &m_rollSound;
    SetPosition(impact, position);
    SetPosition(roll, position);
    SetPosition(&m_spinSound, position);

    const int32_t framesSinceContact = static_cast<int32_t>(g_frameNumber) - m_contactFrame;
    if (collision == BALL_HIT_TABLE || collision == BALL_HIT_UNKNOWN)
        m_contactFrame = static_cast<int32_t>(g_frameNumber);

    const bool isAtTable = position->y >= TableDims()->m_surfaceY - 0.12f;
    const bool startsRolling = isAtTable ? m_tableContacts > tuning.m_tableSettleBounceCount : m_highContacts >= tuning.m_bogusBallImpactCount;
    if (startsRolling && !m_isRolling && !Manager()->m_isTimeWarp) {
        bool hasSound = false;
        if (collision == BALL_HIT_TABLE) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_BOUNCE", bank);
            hasSound = !hasOtherSounds && roll->SetSound(name);
        } else if (collision == BALL_HIT_UNKNOWN) {
            if (material < m_materialCount) {
                rage_snprintf(name, sizeof(name), "%s:%s_BOUNCE", bank,
                              m_materialNames[material]);
                hasSound = !hasOtherSounds && roll->SetSound(name);
            } else {
                rage_DebugLog("[pongBallAudio] Sound index %d out of range!", material);
            }
        }
        if (hasSound)
            roll->Play();
        m_isRolling = true;
    }
    if (framesSinceContact < 2 && framesSinceContact != m_contactFrame) {
        ++m_highContacts;
        return false;
    }
    if (roll->IsActive() && !isAtTable)
        roll->Stop();
    m_highContacts = 0;
    if (!isAtTable)
        m_isRolling = false;

    bool  hasSound     = false;
    float volume       = 1.0f;
    float reverbVolume = 1.0f;
    switch (collision) {
    case BALL_HIT_TABLE:
        if (m_isRolling)
            return false;
        if (isPong) {
            rage_snprintf(name, sizeof(name), "%s:PONG_BALL_TABLE", bank);
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[5];
        } else if (isBigBall) {
            rage_snprintf(name, sizeof(name), "HUD:KICKBALL_TABLE");
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[5];
        } else if (impactSquared >= m_smashImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_SMASH", bank);
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[3];
        } else if (impactSquared >= m_hardImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_HARD", bank);
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[2];
        } else if (impactSquared >= m_mediumImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_MEDIUM", bank);
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[1];
        } else {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_SOFT", bank);
            hasSound     = impact->SetSound(name);
            reverbVolume = tuning.m_ballReverbSends[0];
        }
        ++m_tableContacts;
        break;

    case BALL_HIT_NET:
        rage_snprintf(name, sizeof(name), isPong ? "%s:PONG_BALL_NET" : "%s:BALL_NET", bank);
        reverbVolume = tuning.m_ballReverbSends[isPong ? 5 : 4];
        hasSound     = impact->SetSound(name);
        if (IsSoonAfter(m_netFrame, 2.0f))
            hasSound = false;
        else
            m_tableContacts = 0;
        m_netFrame = g_frameNumber;
        if (!static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->IsRunning() && !isPong)
            volume = 0.5f;
        break;

    case BALL_HIT_PLAYER:
        if (!isPong) {
            if (isBigBall)
                rage_snprintf(name, sizeof(name), "HUD:KICKBALL_PERSON");
            else
                rage_snprintf(name, sizeof(name), "%s:BALL_HIT_PERSON", bank);
            hasSound = impact->SetSound(name);
        }
        reverbVolume = 0.0f;
        if (IsSoonAfter(m_playerFrame, 3.0f))  // @ 0x825C2EA0
            hasSound = false;
        m_playerFrame   = g_frameNumber;
        m_tableContacts = 0;
        break;

    case BALL_HIT_UNKNOWN: {
        const char* loudness;
        if (impactSquared >= m_smashImpact * kImpactScale) {
            reverbVolume = tuning.m_ballReverbSends[2];
            loudness     = "_HARD";
        } else if (impactSquared >= m_hardImpact * kImpactScale) {
            reverbVolume = tuning.m_ballReverbSends[1];
            loudness     = "_MEDIUM";
        } else {
            reverbVolume = tuning.m_ballReverbSends[0];
            loudness     = "_SOFT";
        }
        if (material == kNetMaterial) {
            rage_snprintf(name, sizeof(name), isPong ? "%s:PONG_BALL_NET" : "%s:BALL_NET", bank);
            reverbVolume = tuning.m_ballReverbSends[isPong ? 5 : 4];
            volume       = 0.5f;
        } else if (!hasOtherSounds) {
            if (material == kFloorMaterial && position->y <= BallRestHeight() && MatchSlots()->m_trainingType > 0)
                volume = 0.25f;  // @ 0x825C8080
            rage_snprintf(name, sizeof(name), "%s:%s%s", Manager()->GetLevelBankName(),
                          m_materialNames[material], loudness);
        } else if (isBigBall) {
            rage_snprintf(name, sizeof(name), "HUD:KICKBALL_TABLE");
            volume = 0.5f;
        }
        if (!isPong || material == kNetMaterial)
            hasSound = impact->SetSound(name);
        m_tableContacts = 0;
        break;
    }

    default:
        rage_DebugLog("Unhandled instance type (%d) in pongBallAudio::PreImpact", collision);
        break;
    }
    if (!hasSound)
        return false;
    audControl_SetVolume(impact, volume);
    impact->SetReverbVolume(reverbVolume);
    impact->Play();
    return true;
}

/**
 * pongBallAudio::PlayPaddle @ 0x8228B6D0 | size: 0x5B4
 *
 * The sound of a hit by the player of `slot`. It is louder in a deep rally.
 */
void pongBallAudio::PlayPaddle(const vec3* position, int32_t slot) {
    const char* const bank = LevelBank();
    const bool isBigBall = IsBigBall();
    const bool isPong    = UsesPongSounds();
    m_isRolling     = false;
    m_tableContacts = 0;
    m_highContacts  = 0;
    m_contactFrame  = 0;
    m_netFrame      = 0;
    m_playerFrame   = 0;
    const float rally = ClampToRange(static_cast<const plyrIntensityMgr*>(g_pIntensityMgr)->m_deepRally, 0.0f, 1.0f);
    const int32_t paddleType = GetPlayerCharData(slot).m_pAudio->m_paddleSound;

    const pongBallHitData& hit = g_playerShots[slot].m_hit;
    const int32_t swingType = hit.m_swingType;
    const int32_t hitZone   = hit.m_hitZone;
    const bool isTricky     = swingType == pongBallHitData::SWING_SOFT ||
                            swingType == pongBallHitData::SWING_SOFT_SERVE;
    const bool isFocusShot  = swingType == pongBallHitData::SWING_ITZ_PARTIAL ||
                              swingType == pongBallHitData::SWING_ITZ_FULL ||
                              swingType == pongBallHitData::SWING_ITZ_MAX;
    const bool isTimeWarp   = Manager()->m_isTimeWarp;

    char  name[0x40];
    float volume       = 1.0f;
    float reverbVolume = 1.0f;
    rage::audControl3d* const paddle = &m_paddleSound;
    if (isPong) {
        rage_snprintf(name, sizeof(name), "%s:PONG_BALL_PADDLE", bank);
        paddle->SetSound(name);
        reverbVolume = g_pAudioTuning->m_ballReverbSends[5];
    } else if (isBigBall) {
        rage_snprintf(name, sizeof(name), "HUD:KICKBALL_PADDLE");
        paddle->SetSound(name);
        reverbVolume = g_pAudioTuning->m_ballReverbSends[5];
    } else if (rally > g_pAudioTuning->m_rallyPaddlehitStartDepth) {
        const char* const cue = paddleType == 0   ? "BALL_PADDLE_RALLYHIT"
                                : paddleType == 1 ? "BALL_PENPADDLE_RALLYHIT"
                                                  : "BALL_PROPADDLE_RALLYHIT";
        rage_snprintf(name, sizeof(name), "%s:%s", bank, cue);
        paddle->SetSound(name);
        const float start  = g_pAudioTuning->m_rallyPaddlehitStartDepth;
        const float lowest = g_pAudioTuning->m_rallyPaddlehitStartVolume;
        volume = 1.0f / (1.0f - start) * (rally - start) * (1.0f - lowest) + lowest;
        reverbVolume = volume;
    } else {
        int32_t loudness = kZoneLoudness[hitZone];
        if (isTricky)
            loudness = kTrickyLoudness;
        else if (loudness < 2 && NextRandomFraction() > 0.5f)
            ++loudness;
        if (static_cast<uint32_t>(loudness) < kTrickyLoudness)
            reverbVolume = g_pAudioTuning->m_ballReverbSends[loudness];
        else if (loudness == kTrickyLoudness)
            reverbVolume = 0.0f;
        rage_snprintf(name, sizeof(name), "%s:%s", bank, kPaddleCues[loudness][paddleType]);
        paddle->SetSound(name);
    }

    if (isFocusShot && MatchSlots()->m_onFire[slot][2].m_isSet) {
        rage::audControl* const focus = &m_focusSound;
        focus->SetSound(name);
        const pongAudioTuning& tuning = *g_pAudioTuning;
        const int32_t effect = tuning.m_ballDelayFxIndex;
        if (Manager()->m_isEnabled) {
            SendVoiceParameter(effect, 5, isTimeWarp ? tuning.m_ballDelayTimeSlowmo : tuning.m_ballDelayTime);
            SendVoiceParameter(effect, 6, isTimeWarp ? tuning.m_ballDelayFeedbackSlowmo : tuning.m_ballDelayFeedback);
        }
        float focusMeter = 0.0f;
        if (const pongPlayer* const player = plrPlayerMgr::GetPlayer(slot))
            focusMeter = player->m_swingLogic.m_focusMeter.m_value * 0.001f;
        focus->m_effectVolume = focusMeter;
        focus->m_changes |= rage::kAudChangeEffectVolume;
        focus->SetReverbVolume(1.0f);
        focus->Play();
    } else {
        SetPosition(paddle, position);
        audControl_SetVolume(paddle, volume);
        paddle->SetReverbVolume(reverbVolume);
        paddle->Play();
    }
    PlaceSpin(slot, position, false);
}

/** pongBallAudio::PlayRobotLaunch @ 0x8228BC88 | size: 0xD0 */
void pongBallAudio::PlayRobotLaunch(const vec3* position) {
    m_isRolling     = false;
    m_tableContacts = 0;
    rage::audControl3d* sound = nullptr;
    if (Manager()->m_pControlPool != nullptr)
        sound = static_cast<rage::audControl3d*>(Manager()->m_pControlPool->Get(true, true));
    sound->SetSound("LS_LVL_TRAINING:ROBOPONG_LAUNCH");  // the original does not check for null either
    audControl_SetGroup(sound, Manager()->m_pBallGroup);
    SetPosition(sound, position);
    sound->SetReverbVolume(1.0f);
    audControl_SetVolume(sound, 0.5f);
    sound->Play();
    PlaceSpin(1, position, true);
}

/**
 * pongBallAudio::PlaceSpin @ 0x8228BD58 | size: 0x444
 *
 * Chooses the sound for the strongest spin of the shot, but does not start it.
 * With an offset topspin and backspin come first, and sidespin always uses the
 * sound for the right.
 */
void pongBallAudio::PlaceSpin(int32_t slot, const vec3* position, bool isAfterLaunch) {
    const vec3& axis = g_playerShots[slot].m_hit.m_spinAxis;
    const float topspin  = Negative(axis.x);
    const float backspin = Positive(axis.x);
    const float left     = Positive(axis.y);
    const float right    = Negative(axis.y);
    const bool  isTopspin = topspin > backspin;
    const bool  isLeft    = left > right;
    const float vertical  = isTopspin ? topspin : backspin;
    const float side      = isLeft ? left : right;

    const char* const topCue   = isAfterLaunch ? "HUD:BALL_TOPSPIN" : "HUD:TOPSPIN_WHOOSH";
    const char* const backCue  = isAfterLaunch ? "HUD:BALL_BACKSPIN" : "HUD:BACKSPIN_WHOOSH";
    const char* const leftCue  = isAfterLaunch ? "HUD:BALL_SIDESPIN_LEFT" : "HUD:SIDESPIN_LEFT_WHOOSH";
    const char* const rightCue = isAfterLaunch ? "HUD:BALL_SIDESPIN_RIGHT" : "HUD:SIDESPIN_RIGHT_WHOOSH";
    rage::audControl3d* const sound = &m_spinSound;
    if (!g_ballSoundOffsetEnabled) {
        if (!(vertical > 0.0f) && !(side > 0.0f))
            return;
        const bool isVertical = vertical > 0.0f && side > 0.0f ? vertical - g_ballSpinSoundMargin > side
                                                               : vertical > side;
        const char* const cue = isVertical ? (isTopspin ? topCue : backCue) : (isLeft ? leftCue : rightCue);
        if (sound->SetSound(cue))
            SetPosition(sound, position);
        return;
    }

    const char* cue;
    if (vertical > 0.0f)
        cue = isTopspin ? topCue : backCue;
    else if (side > 0.0f)
        cue = rightCue;
    else
        return;
    if (!sound->SetSound(cue))
        return;
    alignas(16) vec3 place = *position;
    if (right > 0.0f)
        m_spinOffset = (g_ballSoundOffsetBySpin ? right : 1.0f) * 2.0f;
    else if (left > 0.0f)
        m_spinOffset = (g_ballSoundOffsetBySpin ? left : 1.0f) * -2.0f;
    else
        m_spinOffset = 0.0f;
    place.x += m_spinOffset;
    SetPosition(sound, &place);
}
