/**
 * pong_music_player.cpp — pongMusicPlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_music_player.hpp"

#include <cstdio>

#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "../pong_controls.hpp"
#include "rage/audio/aud_control_pool.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern void* g_pShell;                                   // @ 0x825EAB30
extern ControllerRecords* g_pInputDataMgr;               // @ 0x8271A31C

/** State of a game pad. char_view_camera.cpp has its own view of it. */
struct PadView {
    uint8_t  m_unk00[4];
    uint32_t m_buttons;          // +0x04
    uint32_t m_previousButtons;  // +0x08
    uint8_t  m_unk0C[0x18];
};
extern PadView lbl_82619AF0[4];  // @ 0x82619AF0

namespace {

constexpr int32_t kNumPads = 4;

struct ShellView {
    uint8_t m_unk000[0x1ED];
    bool    m_unk1ED;            // +0x1ED
    bool    m_unk1EE;            // +0x1EE
};

struct DirectionButton {
    int32_t  index;              // in ControllerRecord::m_pButtons
    uint32_t mask;               // in PadView::m_buttons
};

constexpr int32_t kDirectionRight = 3;
constexpr DirectionButton kDirectionButtons[4] = {{18, 0x1000}, {19, 0x4000}, {20, 0x8000}, {21, 0x2000}};

}  // namespace

/** The first button of the directional pad that has just been pressed, or -1. Inlined in the original. */
static int32_t GetPressedDirection(const ControllerRecord& record, const PadView& pad) {
    for (int32_t i = 0; i < 4; ++i) {
        const DirectionButton& button = kDirectionButtons[i];
        if (CheckButtonPressed(&record.m_pButtons[button.index]) &&
            (pad.m_buttons & ~pad.m_previousButtons & button.mask)) {
            return i;
        }
    }
    return -1;
}

/**
 * pongMusicPlayer::Play @ 0x821B8230 | size: 0x364
 *
 * Starts music unless the type does not fit the level. character is only used for the character view.
 */
void pongMusicPlayer::Play(pongMusicType type, int32_t character) {
    const pongAudioLevelView* const pLevel = GetAudioLevel();
    const pongAudioManager* const pManager = static_cast<const pongAudioManager*>(g_pAudioManager);
    const char* pBankName = "MUSIC";
    const char* pCue = nullptr;
    char aCharacterCue[0x20];

    switch (type) {
        case kPongMusicFrontend:
            pBankName = pManager->m_pMenuMusicBank ? pManager->m_menuMusicBankName : nullptr;
            pCue = "FRONTEND_LP";
            break;
        case kPongMusicUnlockableLow:
            if (!pLevel->m_isUnlockable) {
                return;
            }
            m_lastUnlockableType = type;
            pCue = "UN_START_LOW_LP";
            break;
        case kPongMusicUnlockableMedium:
            if (!pLevel->m_isUnlockable) {
                return;
            }
            m_lastUnlockableType = type;
            pCue = "UN_START_MED_LP";
            break;
        case kPongMusicUnlockableHigh:
            if (!pLevel->m_isUnlockable) {
                return;
            }
            m_lastUnlockableType = type;
            pCue = "UN_START_HIGH_LP";
            break;
        case kPongMusicUnlockable:
            if (!pLevel->m_isUnlockable) {
                return;
            }
            m_lastUnlockableType = type;
            pCue = "UN_START_LP";
            break;
        case kPongMusicGameEnd:
            pCue = pLevel->m_isUnlockable ? "UN_GAME_END" : "GAME_END";
            break;
        case kPongMusicMatchEnd:
            pCue = pLevel->m_isUnlockable ? "UN_MATCH_END" : "MATCH_END";
            break;
        case kPongMusicIntro:
            if (pLevel->m_isUnlockable || !pLevel->m_pIntroMusic) {
                return;
            }
            pCue = pLevel->m_pIntroMusic;
            break;
        case kPongMusicReplay:
            if (pLevel->m_isUnlockable) {
                return;
            }
            pCue = "REPLAY_LP";
            break;
        case kPongMusicReplayEnd:
            if (pLevel->m_isUnlockable) {
                return;
            }
            pCue = "REPLAY_END";
            break;
        case kPongMusicCharacterView: {
            const pongAudioCharacterView* const pCharacter =
                static_cast<const pongAudioCharacterListView*>(g_pCharDataMgr)->m_ppCharacters[character];
            snprintf(aCharacterCue, sizeof(aCharacterCue), "CHARVIEW_%s_LP", pCharacter->m_pAudio->m_pName);
            pCue = aCharacterCue;
            break;
        }
        case kPongMusicTraining:
            pCue = "TRAINING_START_LP";
            break;
        case kPongMusicRally:
            if (pLevel->m_isUnlockable) {
                return;
            }
            pCue = "RALLY";
            break;
        default:
            rage_DebugLog("[pongMusicPlayer] Invalid music type!");
            return;
    }

    char aSound[0x80];
    snprintf(aSound, sizeof(aSound), "%s:%s", pBankName, pCue);

    rage::audControl* const pControl = pManager->m_pControlPool ? pManager->m_pControlPool->Get(false, true) : nullptr;
    if (!pControl) {
        rage_DebugLog("[pongMusicPlayer] Cannot get control from pool!");
        return;
    }
    if (type != kPongMusicReplay && type != kPongMusicReplayEnd) {
        audControl_SetGroup(pControl, pManager->m_pMusicGroup);
        pControl->SetEffect(g_pAudioTuning->m_focusEffects[5]);
    }
    pControl->m_unk38 = type == kPongMusicReplayEnd ? 6 : 5;

    if (pControl->SetSound(aSound)) {
        pControl->Play();
        m_pControl = pControl;
        m_type = type;
    } else {
        rage_DebugLog("[pongMusicPlayer] Can't find music: %s", aSound);
        if (m_pControl) {
            m_pControl->Stop();
        }
    }
}

/** pongMusicPlayer::Stop @ 0x821B8598 | size: 0x68 */
void pongMusicPlayer::Stop() {
    if (m_pControl) {
        m_pControl->Stop();
    }
    m_pControl = nullptr;
}

/** pongMusicPlayer::IsPlaying @ 0x821B8600 | size: 0x80 */
bool pongMusicPlayer::IsPlaying(pongMusicType type) const {
    return m_pControl && m_pControl->IsActive() && (type == kPongMusicAny || m_type == type);
}

/**
 * pongMusicPlayer::Update @ 0x821B8680 | size: 0x210
 *
 * In unlockable levels, the right button of the directional pad starts another song at some times.
 */
void pongMusicPlayer::Update() {
    if (m_pControl && !m_pControl->IsActive()) {
        m_pControl = nullptr;
    }

    for (int32_t i = 0; i < kNumPads; ++i) {
        if (GetPressedDirection(g_pInputDataMgr->m_records[i], lbl_82619AF0[i]) != kDirectionRight) {
            continue;
        }
        const pongAudioManager* const pManager = static_cast<const pongAudioManager*>(g_pAudioManager);
        const ShellView* const pShell = static_cast<const ShellView*>(g_pShell);
        if (GetAudioLevel()->m_isUnlockable && pManager->m_isInGame && !pManager->m_isPaused && !pShell->m_unk1ED &&
            !pShell->m_unk1EE && m_type >= kPongMusicUnlockableLow && m_type <= kPongMusicUnlockable) {
            Play(kPongMusicUnlockable, -1);
        }
    }
}
