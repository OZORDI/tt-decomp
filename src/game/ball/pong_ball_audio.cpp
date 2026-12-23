/**
 * pong_ball_audio.cpp — The sounds of the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ball_internal.hpp"

#include "game/audio/pong_audio_manager.hpp"
#include "game/audio/pong_audio_tuning.hpp"
#include "game/player/ai_player.hpp"
#include "rage/audio/aud_control.hpp"
#include "rage/audio/aud_control_pool.hpp"
#include "rage/audio/aud_driver.hpp"
#include "rage/audio/aud_text_file.hpp"

#include <cstring>
#include <new>

using namespace pongGuest;

extern uint8_t  lbl_825C5EC8[];            // @ 0x825C5EC8  options; [8] sounds of the game Pong, [0x30] big ball
extern void*    g_pLevelDataManager;       // @ 0x8271A310
extern void*    g_pIntensityMgr;           // @ 0x8271A308  plyrIntensityMgr
extern void*    g_pPlayerMgr;              // @ 0x82606430
extern void*    g_pInlineCinematics;       // @ 0x82606424
extern uint32_t g_unk825CAEE0;             // @ 0x825CAEE0  number of the frame
extern float    g_audRealFrameTime;        // @ 0x825CAF0C  seconds
extern uint8_t  g_ballSoundOffsetEnabled;  // @ 0x8260656D
uint8_t         g_ballSoundOffsetBySpin = 0;  // @ 0x8260656E  its size depends on the spin
float           g_ballSpinSoundMargin = 0.0f;  // @ 0x82606584  how much more spin about X is needed than about Y

extern bool  io_23E0();                                                                // @ 0x822823E0
extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key);                 // @ 0x821DC2A0  a level
extern bool  game_EA00(void* inlineCinematics);                                        // @ 0x8216EA00  one is running
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);              // @ 0x821C9C00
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
uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}
rage::audControl3d* Sound3d(uint8_t (&sound)[0xA0]) {
    return reinterpret_cast<rage::audControl3d*>(sound);
}
void SetPosition(rage::audControl3d* sound, const vec3* position) {
    sound->SetPosition(*reinterpret_cast<const rage::audVector*>(position));
}

// The virtual functions of audControl by their slots in the original.
bool SetSound(rage::audControl* sound, const char* name) {
    return (CallVirtual<int>(sound, 9, name) & 0xFF) != 0;
}
void Play(rage::audControl* sound) {
    CallVirtual(sound, 3);
}

/** Bank with the sounds of the current level. */
const char* LevelBank() {
    return ReadGuestPtr<const char>(xmlNodeStruct_GetChild(g_pLevelDataManager, FieldAt<uint32_t>(g_pGameData, 0x28)),
                                    0x28);
}
bool UsesPongSounds() {
    return lbl_825C5EC8[8] != 0;
}
bool IsBigBall() {
    return lbl_825C5EC8[0x30] && io_23E0();
}

/** The frames from `frame` until now are fewer than those of `seconds`. */
bool IsSoonAfter(uint32_t frame, float seconds) {
    return static_cast<double>(g_unk825CAEE0 - frame) < seconds / g_audRealFrameTime;
}

float Positive(float value) {
    return value > 0.0f ? value : 0.0f;
}
float Negative(float value) {
    return value < 0.0f ? -value : 0.0f;
}

void SendVoiceParameter(int32_t effect, uint32_t parameter, float value) {
    uint32_t arguments[3] = {static_cast<uint32_t>(effect), parameter, reinterpret_cast<const uint32_t&>(value)};
    rage::audDriver_Send(1, 0x101E, arguments, 3);
}

}  // namespace

/** pongBallAudio::pongBallAudio @ 0x8228A7D8 | size: 0x404 (was rage_A7D8) */
pongBallAudio* pongBallAudio::Construct() {
    m_pVtable = 0x82057CDC;
    rage::audControl3d* const impact = new (m_impactSound) rage::audControl3d;
    rage::audControl3d* const paddle = new (m_paddleSound) rage::audControl3d;
    rage::audControl* const   focus  = new (m_focusSound) rage::audControl;
    rage::audControl3d* const roll   = new (m_rollSound) rage::audControl3d;
    rage::audControl3d* const spin   = new (m_spinSound) rage::audControl3d;
    m_minimumDistance     = 6.0f;
    m_maximumDistance     = 15.0f;
    m_spinMinimumDistance = 5.0f;
    m_spinMaximumDistance = 25.0f;
    m_spinRolloff         = 2.0f;
    m_smashImpact         = 9.0f;
    m_hardImpact          = 5.0f;
    m_mediumImpact        = 3.5f;
    m_unk300              = 24.0f;
    m_unk304              = 10.0f;
    m_unk308              = 6.0f;
    m_unk30C              = 1.0f;
    m_playerImpact        = 16.0f;
    m_spinOffset          = 0.0f;
    m_itemCount     = 0;
    m_pItems        = 0;
    m_highContacts  = 0;
    m_isRolling     = 0;
    m_tableContacts = 0;
    m_contactFrame  = 0;
    m_netFrame      = 0;
    m_playerFrame   = 0;
    m_unk338        = 1;

    impact->SetDistances(m_minimumDistance, m_maximumDistance);
    audControl_SetGroup(impact, Manager()->m_pBallGroup);
    impact->SetRolloff(0.0f);
    paddle->SetDistances(m_minimumDistance, m_maximumDistance);
    audControl_SetGroup(paddle, Manager()->m_pBallGroup);
    paddle->SetRolloff(0.0f);
    audControl_SetGroup(focus, Manager()->m_pBallGroup);
    focus->m_unk38 = 0;
    focus->SetEffect(g_pAudioTuning->m_voiceEffect);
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
        m_itemCount = tokenizer.rage::fiAsciiTokenizer::GetInt();
        uint32_t* const items = reinterpret_cast<uint32_t*>(new char*[m_itemCount]);
        m_pItems = ToGuest(items);
        for (int32_t i = 0; i < m_itemCount; ++i) {
            char name[0x40];
            tokenizer.rage::fiAsciiTokenizer::GetInt();  // its number
            tokenizer.rage::fiAsciiTokenizer::GetToken(name, 0x80);
            GuestPtr<uint32_t>(m_pItems)[i] = ToGuest(rage_strDuplicate(name));
        }
        fiStreamBuf_Close(stream);
    }
    --g_assetManager.m_folderDepth;
    return this;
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
    rage::audControl3d* const impact = Sound3d(m_impactSound);
    rage::audControl3d* const roll   = Sound3d(m_rollSound);
    SetPosition(impact, position);
    SetPosition(roll, position);
    SetPosition(Sound3d(m_spinSound), position);

    const int32_t framesSinceContact = static_cast<int32_t>(g_unk825CAEE0) - m_contactFrame;
    if (collision == BALL_HIT_TABLE || collision == BALL_HIT_UNKNOWN)
        m_contactFrame = static_cast<int32_t>(g_unk825CAEE0);

    const bool isAtTable = position->y >= TableDims()->m_surfaceY - 0.12f;
    const bool startsRolling = isAtTable ? m_tableContacts > tuning.m_unk1D4[0] : m_highContacts >= tuning.m_unk1D4[1];
    if (startsRolling && !m_isRolling && !Manager()->m_isTimeWarp) {
        bool hasSound = false;
        if (collision == BALL_HIT_TABLE) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_BOUNCE", bank);
            hasSound = !hasOtherSounds && SetSound(roll, name);
        } else if (collision == BALL_HIT_UNKNOWN) {
            if (material < m_itemCount) {
                rage_snprintf(name, sizeof(name), "%s:%s_BOUNCE", bank,
                              GuestPtr<const char>(GuestPtr<uint32_t>(m_pItems)[material]));
                hasSound = !hasOtherSounds && SetSound(roll, name);
            } else {
                nop_8240E6D0("[pongBallAudio] Sound index %d out of range!", material);
            }
        }
        if (hasSound)
            Play(roll);
        m_isRolling = 1;
    }
    if (framesSinceContact < 2 && framesSinceContact != m_contactFrame) {
        ++m_highContacts;
        return false;
    }
    if ((CallVirtual<int>(roll, 19) & 0xFF) != 0 && !isAtTable)  // IsActive
        CallVirtual(roll, 4);                                    // Stop
    m_highContacts = 0;
    if (!isAtTable)
        m_isRolling = 0;

    bool  hasSound     = false;
    float volume       = 1.0f;
    float reverbVolume = 1.0f;
    switch (collision) {
    case BALL_HIT_TABLE:
        if (m_isRolling)
            return false;
        if (isPong) {
            rage_snprintf(name, sizeof(name), "%s:PONG_BALL_TABLE", bank);
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[5];
        } else if (isBigBall) {
            rage_snprintf(name, sizeof(name), "HUD:KICKBALL_TABLE");
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[5];
        } else if (impactSquared >= m_smashImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_SMASH", bank);
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[3];
        } else if (impactSquared >= m_hardImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_HARD", bank);
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[2];
        } else if (impactSquared >= m_mediumImpact * kImpactScale) {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_MEDIUM", bank);
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[1];
        } else {
            rage_snprintf(name, sizeof(name), "%s:BALL_TABLE_SOFT", bank);
            hasSound     = SetSound(impact, name);
            reverbVolume = tuning.m_unk090[0];
        }
        ++m_tableContacts;
        break;

    case BALL_HIT_NET:
        rage_snprintf(name, sizeof(name), isPong ? "%s:PONG_BALL_NET" : "%s:BALL_NET", bank);
        reverbVolume = tuning.m_unk090[isPong ? 5 : 4];
        hasSound     = SetSound(impact, name);
        if (IsSoonAfter(m_netFrame, 2.0f))
            hasSound = false;
        else
            m_tableContacts = 0;
        m_netFrame = g_unk825CAEE0;
        if (!game_EA00(g_pInlineCinematics) && !isPong)
            volume = 0.5f;
        break;

    case BALL_HIT_PLAYER:
        if (!isPong) {
            if (isBigBall)
                rage_snprintf(name, sizeof(name), "HUD:KICKBALL_PERSON");
            else
                rage_snprintf(name, sizeof(name), "%s:BALL_HIT_PERSON", bank);
            hasSound = SetSound(impact, name);
        }
        reverbVolume = 0.0f;
        if (IsSoonAfter(m_playerFrame, 3.0f))  // @ 0x825C2EA0
            hasSound = false;
        m_playerFrame   = g_unk825CAEE0;
        m_tableContacts = 0;
        break;

    case BALL_HIT_UNKNOWN: {
        const char* loudness;
        if (impactSquared >= m_smashImpact * kImpactScale) {
            reverbVolume = tuning.m_unk090[2];
            loudness     = "_HARD";
        } else if (impactSquared >= m_hardImpact * kImpactScale) {
            reverbVolume = tuning.m_unk090[1];
            loudness     = "_MEDIUM";
        } else {
            reverbVolume = tuning.m_unk090[0];
            loudness     = "_SOFT";
        }
        if (material == kNetMaterial) {
            rage_snprintf(name, sizeof(name), isPong ? "%s:PONG_BALL_NET" : "%s:BALL_NET", bank);
            reverbVolume = tuning.m_unk090[isPong ? 5 : 4];
            volume       = 0.5f;
        } else if (!hasOtherSounds) {
            if (material == kFloorMaterial && position->y <= BallRestHeight() && MatchSlots()->m_unk014 > 0)
                volume = 0.25f;  // @ 0x825C8080
            rage_snprintf(name, sizeof(name), "%s:%s%s", Manager()->GetLevelBankName(),
                          GuestPtr<const char>(GuestPtr<uint32_t>(m_pItems)[material]), loudness);
        } else if (isBigBall) {
            rage_snprintf(name, sizeof(name), "HUD:KICKBALL_TABLE");
            volume = 0.5f;
        }
        if (!isPong || material == kNetMaterial)
            hasSound = SetSound(impact, name);
        m_tableContacts = 0;
        break;
    }

    default:
        nop_8240E6D0("Unhandled instance type (%d) in pongBallAudio::PreImpact", collision);
        break;
    }
    if (!hasSound)
        return false;
    audControl_SetVolume(impact, volume);
    impact->SetReverbVolume(reverbVolume);
    Play(impact);
    return true;
}

/**
 * pongBallAudio::PlayPaddle @ 0x8228B6D0 | size: 0x5B4 (was pg_B6D0_g)
 *
 * The sound of a hit by the player of `slot`. It is louder in a deep rally.
 */
void pongBallAudio::PlayPaddle(const vec3* position, int32_t slot) {
    const char* const bank = LevelBank();
    const bool isBigBall = IsBigBall();
    const bool isPong    = UsesPongSounds();
    m_isRolling     = 0;
    m_tableContacts = 0;
    m_highContacts  = 0;
    m_contactFrame  = 0;
    m_netFrame      = 0;
    m_playerFrame   = 0;
    const float rally = ClampToRange(FieldAt<float>(g_pIntensityMgr, 0x88), 0.0f, 1.0f);
    void* const character    = plrPlayerMgr_GetCharData(g_pGameData, slot);
    const int32_t paddleType = FieldAt<int32_t>(ReadGuestPtr<void>(character, 0x34), 0x1C);

    const pongBallHitData& hit = reinterpret_cast<const pongShot*>(g_ballSplashArray + slot * kShotEntrySize)->m_hit;
    const int32_t swingType = hit.m_swingType;
    const int32_t hitZone   = hit.m_hitZone;
    const bool isTricky     = swingType == 3 || swingType == 2;
    const bool isFocusShot  = swingType == 9 || swingType == 10 || swingType == 11;
    const bool isTimeWarp   = Manager()->m_isTimeWarp;

    char  name[0x40];
    float volume       = 1.0f;
    float reverbVolume = 1.0f;
    rage::audControl3d* const paddle = Sound3d(m_paddleSound);
    if (isPong) {
        rage_snprintf(name, sizeof(name), "%s:PONG_BALL_PADDLE", bank);
        SetSound(paddle, name);
        reverbVolume = g_pAudioTuning->m_unk090[5];
    } else if (isBigBall) {
        rage_snprintf(name, sizeof(name), "HUD:KICKBALL_PADDLE");
        SetSound(paddle, name);
        reverbVolume = g_pAudioTuning->m_unk090[5];
    } else if (rally > g_pAudioTuning->m_unk1B4[1]) {
        const char* const cue = paddleType == 0   ? "BALL_PADDLE_RALLYHIT"
                                : paddleType == 1 ? "BALL_PENPADDLE_RALLYHIT"
                                                  : "BALL_PROPADDLE_RALLYHIT";
        rage_snprintf(name, sizeof(name), "%s:%s", bank, cue);
        SetSound(paddle, name);
        const float start  = g_pAudioTuning->m_unk1B4[1];
        const float lowest = g_pAudioTuning->m_unk1B4[2];
        volume = 1.0f / (1.0f - start) * (rally - start) * (1.0f - lowest) + lowest;
        reverbVolume = volume;
    } else {
        int32_t loudness = kZoneLoudness[hitZone];
        if (isTricky)
            loudness = kTrickyLoudness;
        else if (loudness < 2 && NextRandomFraction() > 0.5f)
            ++loudness;
        if (static_cast<uint32_t>(loudness) < kTrickyLoudness)
            reverbVolume = g_pAudioTuning->m_unk090[loudness];
        else if (loudness == kTrickyLoudness)
            reverbVolume = 0.0f;
        rage_snprintf(name, sizeof(name), "%s:%s", bank, kPaddleCues[loudness][paddleType]);
        SetSound(paddle, name);
    }

    if (isFocusShot && MatchSlots()->TrackedColumns(slot)[2].m_value) {
        rage::audControl* const focus = reinterpret_cast<rage::audControl*>(m_focusSound);
        SetSound(focus, name);
        const pongAudioTuning& tuning = *g_pAudioTuning;
        const int32_t effect = tuning.m_voiceEffect;
        if (Manager()->m_isEnabled) {
            SendVoiceParameter(effect, 5, isTimeWarp ? tuning.m_unk070 : tuning.m_voiceParameter5);
            SendVoiceParameter(effect, 6, isTimeWarp ? tuning.m_unk07C : tuning.m_voiceParameter6);
        }
        const int32_t player = FieldAt<int32_t>(g_pPlayerMgr, (slot + 0x21) * 4);
        float focusMeter = 0.0f;
        if (void* const object = ReadGuestPtr<void>(g_pPlayerMgr, (player + 0x1D) * 4))
            focusMeter = FieldAt<float>(object, 0x1864) * 0.001f;
        focus->m_effectVolume = focusMeter;
        focus->m_changes |= rage::kAudChangeEffectVolume;
        focus->SetReverbVolume(1.0f);
        Play(focus);
    } else {
        SetPosition(paddle, position);
        audControl_SetVolume(paddle, volume);
        paddle->SetReverbVolume(reverbVolume);
        Play(paddle);
    }
    PlaceSpin(slot, position, false);
}

/** pongBallAudio::PlayRobotLaunch @ 0x8228BC88 | size: 0xD0 (was pg_BC88_g) */
void pongBallAudio::PlayRobotLaunch(const vec3* position) {
    m_isRolling     = 0;
    m_tableContacts = 0;
    rage::audControl3d* sound = nullptr;
    if (Manager()->m_pControlPool != nullptr)
        sound = static_cast<rage::audControl3d*>(Manager()->m_pControlPool->Get(true, true));
    SetSound(sound, "LS_LVL_TRAINING:ROBOPONG_LAUNCH");  // the original does not check for null either
    audControl_SetGroup(sound, Manager()->m_pBallGroup);
    SetPosition(sound, position);
    sound->SetReverbVolume(1.0f);
    audControl_SetVolume(sound, 0.5f);
    Play(sound);
    PlaceSpin(1, position, true);
}

/**
 * pongBallAudio::PlaceSpin @ 0x8228BD58 | size: 0x444 (was pg_BD58_g_BD58_1)
 *
 * Chooses the sound for the strongest spin of the shot, but does not start it.
 * With an offset topspin and backspin come first, and sidespin always uses the
 * sound for the right.
 */
void pongBallAudio::PlaceSpin(int32_t slot, const vec3* position, bool isAfterLaunch) {
    const vec3& axis = reinterpret_cast<const pongShot*>(g_ballSplashArray + slot * kShotEntrySize)->m_hit.m_spinAxis;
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
    rage::audControl3d* const sound = Sound3d(m_spinSound);
    if (!g_ballSoundOffsetEnabled) {
        if (!(vertical > 0.0f) && !(side > 0.0f))
            return;
        const bool isVertical = vertical > 0.0f && side > 0.0f ? vertical - g_ballSpinSoundMargin > side
                                                               : vertical > side;
        const char* const cue = isVertical ? (isTopspin ? topCue : backCue) : (isLeft ? leftCue : rightCue);
        if (SetSound(sound, cue))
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
    if (!SetSound(sound, cue))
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
