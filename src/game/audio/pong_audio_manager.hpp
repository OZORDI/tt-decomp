/**
 * pong_audio_manager.hpp — pongAudioManager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/random_order.hpp"
#include "pong_ambience_player.hpp"
#include "pong_announcer.hpp"
#include "pong_audio_tuning.hpp"
#include "pong_control_group.hpp"
#include "pong_message_sink.hpp"
#include "pong_music_player.hpp"
#include "pong_narrator.hpp"
#include "pong_sound_tracker.hpp"
#include "pong_speech_player.hpp"
#include "rage/audio/aud_bank.hpp"
#include "rage/audio/aud_control_pool.hpp"

/** pongAudioManager, 0x348 bytes  [vtable @ 0x8203BB6C] — owns everything that makes sounds in the game. */
class pongAudioManager : public rage::audControlMgr {
public:
    explicit pongAudioManager(bool isEnabled);                          // @ 0x821B3DC8
    ~pongAudioManager() override;                                       // [0] @ 0x821B4648 (deleting: 0x821B3EC8)

    void Init(rage::audHeap* pSampleHeap);                              // @ 0x821B3F18
    void Update() override;                                             // [2] @ 0x821B58A0
    void PauseAll() override;                                           // [3] @ 0x821B5C78
    void ResumeAll() override;                                          // [4] @ 0x821B5C88

    void AddBanks();                                                    // @ 0x821B4C28
    void RemoveBanks();                                                 // @ 0x821B5038
    void PrepareMatch();                                                // @ 0x821B5248
    void LoadMatchBanks();                                              // @ 0x821B5310
    void UnloadMatchBanks(bool wait);                                   // @ 0x821B56F8
    void LoadMenuMusic(bool unused, bool skipSomeSongs);                // @ 0x821B57D8
    void SetListener(const rage::audMatrix& camera);                    // @ 0x821B5A68
    void Reset();                                                       // @ 0x821B5C98

    static void PlayMenuSound(const char* pCue);                        // @ 0x821B5D58
    // Neither of the next two uses this.
    void Play2dSound(const char* pName, rage::audControlGroup* pGroup, uint32_t panTable, float volume,
                     float reverbVolume);                               // @ 0x821B5ED8
    void Play3dSound(const char* pName, rage::audControlGroup* pGroup, const rage::audVector& position,
                     float unusedVolume, int32_t player);               // @ 0x821B5FC0
    static int32_t GetNearerVisiblePlayer();                            // @ 0x821B6498

    void PlayPlayerSound(const char* pName, int32_t player, rage::audControlGroup* pGroup,
                         pongSoundPoint point, float unusedVolume);     // @ 0x821B6118
    void PlayFootstep(int32_t player, float volume, const rage::audVector& velocity,
                      int32_t message);                                 // @ 0x821B61A8

    // The names of the banks, or null if they are not loaded. Inlined in the original.
    const char* GetVoiceBankName(int32_t player) const {
        return m_apVoiceBanks[player == 0 ? 0 : 1] ? m_voiceBankNames[player == 0 ? 0 : 1] : nullptr;
    }
    const char* GetFansBankName(int32_t player) const {
        return m_apFansBanks[player == 0 ? 0 : 1] ? m_fansBankNames[player == 0 ? 0 : 1] : nullptr;
    }
    const char* GetAmbienceBankName() const { return m_pAmbienceBank ? m_ambienceBankName : nullptr; }
    const char* GetLevelBankName() const { return m_pLevelBank ? m_levelBankName : nullptr; }
    const char* GetFootstepBankName() const { return m_pFootstepBank ? m_footstepBankName : nullptr; }

    static constexpr int kBankNameSize = 0x40;

    pongControlGroup*    m_pMusicGroup;               // +0x08  the order is that of pongControlGroupId
    pongControlGroup*    m_pAmbienceGroup;            // +0x0C
    pongControlGroup*    m_pRoomToneGroup;            // +0x10
    pongControlGroup*    m_pSpeechGroup;              // +0x14
    pongControlGroup*    m_pEmoteGroup;               // +0x18
    pongControlGroup*    m_pAnnouncerGroup;           // +0x1C
    pongControlGroup*    m_pNarratorGroup;            // +0x20
    pongControlGroup*    m_pCrowdGroup;               // +0x24
    pongControlGroup*    m_pCalloutGroup;             // +0x28
    pongControlGroup*    m_pBallGroup;                // +0x2C
    pongControlGroup*    m_pFootworkGroup;            // +0x30
    pongControlGroup*    m_pUiGroup;                  // +0x34
    pongControlGroup*    m_pHudGroup;                 // +0x38
    pongControlGroup*    m_pFoleyGroup;               // +0x3C
    pongControlGroup*    m_pRallyEffectsGroup;        // +0x40
    pongControlGroup*    m_pCrowdEffectsGroup;        // +0x44
    rage::audControlPool* m_pControlPool = nullptr;   // +0x48
    bool                 m_isPaused = false;          // +0x4C
    bool                 m_isInFrontend = false;      // +0x4D  no sounds of the players
    bool                 m_isInCharacterView = false;  // +0x4E  the same
    bool                 m_isInReplay = false;        // +0x4F  see g_audIsReplayMix
    bool                 m_onlyVisiblePlayers = false;  // +0x50  after a point: only they make sounds; see also
                                                      //        g_audIsPostPointMix
    bool                 m_isAnticipationCamera = false;  // +0x51
    bool                 m_isInCredits = false;       // +0x52
    bool                 m_isLoading = false;         // +0x53
    bool                 m_isInGame = false;          // +0x54  see g_audIsGameMix
    bool                 m_isPostGameUi = false;      // +0x55  no sounds of the players
    bool                 m_isBeforeGame = false;      // +0x56
    bool                 m_isPostMatchUi = false;     // +0x57
    bool                 m_isTimeWarp = false;        // +0x58  slow motion
    bool                 m_isTimeWarpWithoutCinematic = false;  // +0x59  set with m_isTimeWarp; no reader found
    int32_t              m_reservedAfterTimeWarp = 0;  // +0x5C  purpose unknown
    float                m_reservedBeforeDriverValue = 0.0f;  // +0x60  purpose unknown
    uint32_t             m_reservedDriverValue = 0x21;  // +0x64  sent to the driver with command 0x1014
    audMsgSink*          m_pMessageSink = nullptr;    // +0x68
    int32_t              m_numStaticBanks = 0;        // +0x6C
    int32_t              m_numDynamicBanks = 0;       // +0x70
    char**               m_ppStaticBankNames = nullptr;   // +0x74
    char**               m_ppDynamicBankNames = nullptr;  // +0x78
    const char*          m_pHudBankName = nullptr;    // +0x7C
    randomOrder*         m_pMenuSongs;                // +0x80  numbers of the songs
    pongSpeechPlayer*    m_pSpeechPlayer = nullptr;   // +0x84
    pongAmbiencePlayer*  m_pAmbiencePlayer = nullptr;  // +0x88
    pongMusicPlayer*     m_pMusicPlayer = nullptr;    // +0x8C
    pongAnnouncer*       m_pAnnouncer = nullptr;      // +0x90
    pongNarrator*        m_pNarrator = nullptr;       // +0x94  only during the training, belongs to it
    pongSoundTracker*    m_pSoundTracker;             // +0x98
    rage::audBank*       m_pStageBank = nullptr;      // +0x9C
    rage::audBank*       m_apVoiceBanks[2] = {};      // +0xA0  one per player
    rage::audBank*       m_apFansBanks[2] = {};       // +0xA8  one per player
    rage::audBank*       m_pAmbienceBank = nullptr;   // +0xB0
    rage::audBank*       m_pLevelBank = nullptr;      // +0xB4
    rage::audBank*       m_pFootstepBank = nullptr;   // +0xB8
    rage::audBank*       m_pMenuMusicBank = nullptr;  // +0xBC
    char                 m_stageBankName[kBankNameSize];      // +0xC0
    char                 m_voiceBankNames[2][kBankNameSize];  // +0x100
    char                 m_fansBankNames[2][kBankNameSize];   // +0x180
    char                 m_ambienceBankName[kBankNameSize];   // +0x200
    char                 m_levelBankName[kBankNameSize];      // +0x240
    char                 m_footstepBankName[kBankNameSize];   // +0x280
    char                 m_announcerBankName[kBankNameSize];  // +0x2C0
    char                 m_menuMusicBankName[kBankNameSize];  // +0x300
    float                m_listenerShift = 0.5f;      // +0x340  from the camera towards the player in front of it
    int32_t              m_anticipatedPlayer = -1;   // +0x344  the one in front of the anticipation camera

private:
    using audControlMgr::Init;
};
static_assert(offsetof(pongAudioManager, m_pMessageSink) == 0x68 || sizeof(void*) != 4, "layout");
static_assert(offsetof(pongAudioManager, m_stageBankName) == 0xC0 || sizeof(void*) != 4, "layout");

bool pongAudio_IsPlayerVisible(int32_t player);                         // @ 0x821B6408

/**
 * A place on a circle around the table, except for the side of the camera, and its volume. @ 0x821B65A8
 * No caller uses the distances; the first is 0.3 at least.
 */
void pongAudio_ChooseCrowdPlace(rage::audVector* pPosition, float* pVolume, float* pRaisedDistance, float* pDistance);
