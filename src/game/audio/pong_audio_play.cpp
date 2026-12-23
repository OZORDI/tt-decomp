/**
 * pong_audio_play.cpp — pongAudioManager: the listener and single sounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../camera/inline_cinematics.hpp"
#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "rage/sys_param.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern "C" const float g_identityMatrix[16];             // @ 0x825CB800
extern "C" uint32_t g_frameNumber;                       // @ 0x825CAEE0  number of the frame
extern "C" uint32_t g_phFrameCounter;                    // @ 0x825C4898  frame being drawn
extern "C" int32_t g_gameLogicType;                      // @ 0x825C9A2C
extern void* g_pCameraMgr;                               // @ 0x8260641C
extern void* g_pInlineCinematics;                        // @ 0x82606424


/** Part of the class in game/camera/camera_viewport.hpp. */
class cameraViewport {
public:
    int IsSphereVisible(float x, float y, float z, float radius, float* pDepth) const;  // @ 0x82153BF8

private:
    uint8_t m_unk000[0x390];
};

extern sysParam g_forceSpectator;  // @ 0x825D1768
rage::audMatrix g_audListenerMatrix;                              // @ 0x82619880

static constexpr float kPlayer3dMinimumDistance = 150.0f;
static constexpr float kPlayer3dMaximumDistance = 151.0f;

static rage::audVector AddScaled(const rage::audVector& base, const rage::audVector& direction, float scale) {
    return {direction.x * scale + base.x, direction.y * scale + base.y, direction.z * scale + base.z,
            direction.w * scale + base.w};
}

static const pongAudioManager* GetManager() {
    return static_cast<const pongAudioManager*>(g_pAudioManager);
}

/**
 * pongAudioManager::SetListener @ 0x821B5A68 | size: 0x210
 *
 * The listener is not at the camera, but nearer to the table or to the player in front of the camera.
 */
void pongAudioManager::SetListener(const rage::audMatrix& camera) {
    constexpr uint32_t kQuietNan = 0x7FC00000;
    constexpr uint32_t kNegativeQuietNan = 0xFFC00001;

    const rage::audMatrix* pCamera = &camera;
    uint32_t bits;
    std::memcpy(&bits, &camera, sizeof(bits));
    if (bits == kQuietNan || bits == kNegativeQuietNan) {
        rage_DebugLog("CAMERADATA.GetCameraMtx() returned an invalid matrix (%s).  Someone please fix this!",
                      bits == kQuietNan ? "a.x = QNaN" : "a.x = -QNaN");
        pCamera = reinterpret_cast<const rage::audMatrix*>(g_identityMatrix);
    }

    rage::audMatrix listener = *pCamera;
    const rage::audVector cameraPosition = listener.m_position;
    if (g_gameLogicType != 2 && !g_forceSpectator.IsSet()) {
        const rage::audVector& backwards = listener.m_aAxes[2];
        const auto* const pActiveCamera = static_cast<const pongAudioCameraView*>(g_pMatchConfig);
        if (static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->IsRunning()) {
            listener.m_position = AddScaled(cameraPosition, backwards, 1.0f);
        } else if (pActiveCamera->m_isBehindPlayer) {
            const rage::audVector& mouth = GetAudioPlayer(GetAudioMatch()->m_unk40 ^ pActiveCamera->m_unk05)->m_mouth;
            const rage::audVector offset = AddScaled(mouth, cameraPosition, -1.0f);
            listener.m_position = AddScaled(cameraPosition, offset, m_listenerShift);
        } else {
            listener.m_position = AddScaled(cameraPosition, backwards, 2.0f);
        }
    }
    g_audListenerMatrix = listener;
    rage::audListener::Add(listener, &cameraPosition);
}

/**
 * pongAudioManager::PlayMenuSound @ 0x821B5D58 | size: 0x17C
 *
 * For the Flash movies. A file name extension is ignored. An asterisk at the end puts the sound into the group of the
 * HUD.
 */
void pongAudioManager::PlayMenuSound(const char* pCue) {
    char aSound[0x40];
    rage::audControlGroup* pGroup = GetManager()->m_pUiGroup;
    snprintf(aSound, sizeof(aSound), "%s:%s", GetManager()->m_pHudBankName, pCue);
    if (char* const pExtension = std::strstr(aSound, ".")) {
        *pExtension = '\0';
    }
    char& last = aSound[std::strlen(aSound) - 1];
    if (last == '*') {
        last = '\0';
        pGroup = GetManager()->m_pHudGroup;
    }

    uint32_t driverValue = 0;
    if (std::strstr(aSound, "MENU_SCROLL_ANNOUNCER")) {
        driverValue = 2;
    } else if (std::strstr(aSound, "MENU_SCROLL_CROWD")) {
        driverValue = 7;
    } else if (std::strstr(aSound, "MENU_SCROLL_MUSIC")) {
        if (GetManager()->m_pMusicPlayer->IsPlaying(kPongMusicFrontend)) {
            return;
        }
        driverValue = 5;
    } else if (std::strstr(aSound, "MENU_SCROLL_SPEECH")) {
        driverValue = 1;
    }
    rage_DebugLog("[FLASH TRIGGERING SOUND] \"%s\" (frame %d)", pCue, g_frameNumber);
    static_cast<pongAudioManager*>(g_pAudioManager)->Play2dSound(aSound, pGroup, driverValue, 1.0f, 0.0f);
}

/** pongAudioManager::Play2dSound @ 0x821B5ED8 | size: 0xE4 */
void pongAudioManager::Play2dSound(const char* pName, rage::audControlGroup* pGroup, uint32_t unk38, float volume,
                                   float reverbVolume) {
    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    rage::audControl* const pControl = pPool ? pPool->Get(false, true) : nullptr;
    if (!pControl) {
        return;
    }
    if (!pControl->SetSound(pName)) {
        rage_DebugLog("Play2dSound: Unable to find sound %s", pName);
        return;
    }
    pControl->m_unk38 = unk38;
    audControl_SetGroup(pControl, pGroup);
    audControl_SetVolume(pControl, volume);
    pControl->SetReverbVolume(reverbVolume);
    pControl->Play();
}

/** pongAudioManager::Play3dSound @ 0x821B5FC0 | size: 0x154 — player is -1 for sounds that belong to nobody. */
void pongAudioManager::Play3dSound(const char* pName, rage::audControlGroup* pGroup, const rage::audVector& position,
                                   float unusedVolume, int32_t player) {
    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    auto* const pControl = pPool ? static_cast<rage::audControl3d*>(pPool->Get(true, true)) : nullptr;
    if (!pControl) {
        rage_DebugLog("Play3dSound: Unable to allocate 3d control for %s", pName);
        return;
    }
    if (!pControl->SetSound(pName)) {
        rage_DebugLog("Play3dSound: Unable to find sound %s", pName);
        return;
    }
    audControl_SetGroup(pControl, pGroup);
    pControl->SetPosition(position);
    audControl_SetVolume(pControl, player != -1 && IsFarFromCamera(player) ? 0.5f : 1.0f);
    pControl->SetDistances(kPlayer3dMinimumDistance, kPlayer3dMaximumDistance);
    pControl->Play();
}

/** pongAudioManager::PlayPlayerSound @ 0x821B6118 | size: 0x90 — a sound that moves along with a player. */
void pongAudioManager::PlayPlayerSound(const char* pName, int32_t player, rage::audControlGroup* pGroup,
                                       pongSoundPoint point, float unusedVolume) {
    if (m_isInFrontend || m_isInCharacterView || m_isPostGameUi) {
        return;
    }
    if (!m_onlyVisiblePlayers || pongAudio_IsPlayerVisible(player)) {
        m_pSoundTracker->Play(pName, pGroup, player, point, 1.0f);
    }
}

/** Length by the reciprocal square root, 0 for a vector without length. Inlined in the original. */
static float GetLength(const rage::audVector& vector) {
    const float square = vector.x * vector.x + vector.y * vector.y + vector.z * vector.z;
    return square > 0.0f ? square * (1.0f / std::sqrt(square)) : 0.0f;
}

/** pongAudioManager::PlayFootstep @ 0x821B61A8 | size: 0x25C — the volume only matters for walking. */
void pongAudioManager::PlayFootstep(int32_t player, float volume, const rage::audVector& velocity,
                                    int32_t message) {
    constexpr int32_t kMessageRun = 0x180E;
    constexpr int32_t kMessageWalk = 0x180F;
    constexpr int32_t kMessageStomp = 0x1810;
    constexpr int32_t kMessageSidestep = 0x1812;
    constexpr int32_t kMessageIdle = 0x1813;
    constexpr float kSlowestSpeed = 0.0001f;

    if (m_isInFrontend || m_isInCharacterView || m_isPostGameUi ||
        (m_onlyVisiblePlayers && !pongAudio_IsPlayerVisible(player))) {
        return;
    }

    const char* pFormat;
    switch (message) {
        case kMessageRun:
            pFormat = "%s:RUN";
            break;
        case kMessageWalk: {
            const float speed = GetLength(velocity);
            volume = speed > kSlowestSpeed && speed <= 1.0f ? LimitToUnit(speed * volume) : 1.0f;
            pFormat = "%s:WALK";
            break;
        }
        case kMessageSidestep:
            pFormat = "%s:SIDESTEP";
            break;
        case kMessageStomp:
            pFormat = "%s:STOMP";
            break;
        case kMessageIdle:
            pFormat = "%s:IDLE";
            break;
        default:
            pFormat = "%s:SCUFF";
            break;
    }
    char aSound[0x80];
    snprintf(aSound, sizeof(aSound), pFormat, GetFootstepBankName());
    if (m_pSoundTracker->Play(aSound, m_pFootworkGroup, player, kPongSoundFeet, volume) && message == kMessageStomp) {
        static_cast<pongAudioManager*>(g_pAudioManager)->Play2dSound(aSound, m_pFootworkGroup, 3, 0.8f, 0.0f);
    }
}

/** @ 0x821B6408 | size: 0x90 */
bool pongAudio_IsPlayerVisible(int32_t player) {
    constexpr float kRadius = 0.5f;

    struct CameraManagerView {
        uint8_t         m_unk00[0x18];
        cameraViewport* m_pViewports;  // +0x18  one per frame
    };
    const cameraViewport* const pViewport =
        &static_cast<const CameraManagerView*>(g_pCameraMgr)->m_pViewports[g_phFrameCounter];
    const auto* const pCreature = GetAudioMatch()->m_apCreatures[player];
    if (!pCreature || !pViewport) {
        return false;
    }
    const rage::audVector& position = pCreature->m_position;
    return pViewport->IsSphereVisible(position.x, position.y, position.z, kRadius, nullptr) != 0;
}

static float GetSquaredDistanceToListener(const rage::audVector& position) {
    const rage::audVector& listener = g_audListenerMatrix.m_position;
    const float x = listener.x - position.x;
    const float y = listener.y - position.y;
    const float z = listener.z - position.z;
    return x * x + y * y + z * z;
}

/** pongAudioManager::GetNearerVisiblePlayer @ 0x821B6498 | size: 0x110 — -1 if no player can be seen. */
int32_t pongAudioManager::GetNearerVisiblePlayer() const {
    const bool isVisible0 = pongAudio_IsPlayerVisible(0);
    const bool isVisible1 = pongAudio_IsPlayerVisible(1);
    if (isVisible0 && isVisible1) {
        const pongAudioMatchView* const pMatch = GetAudioMatch();
        const float distance0 = GetSquaredDistanceToListener(pMatch->m_apCreatures[0]->m_position);
        const float distance1 = GetSquaredDistanceToListener(pMatch->m_apCreatures[1]->m_position);
        return distance0 < distance1 ? 0 : 1;
    }
    if (isVisible0) {
        return 0;
    }
    return isVisible1 ? 1 : -1;
}

/** @ 0x821B65A8 | size: 0x1A0 */
void pongAudio_ChooseCrowdPlace(rage::audVector* pPosition, float* pVolume, float* pUnk, float* pDistance) {
    constexpr int32_t kFirstDirection = 45;     // degrees
    constexpr int32_t kNumDirections = 271;
    constexpr float kDegree = 0.0174532924f;
    constexpr float kRadius = 10.0f;
    constexpr float kNearest = 0.25f;
    constexpr float kLowestUnk = 0.3f;          // @ 0x825C4890

    const float angle = static_cast<float>(NextRandom() % kNumDirections + kFirstDirection) * kDegree;
    pPosition->x = static_cast<float>(std::sin(static_cast<double>(angle))) * kRadius;
    pPosition->y = 0.0f * kRadius;
    pPosition->z = -static_cast<float>(std::cos(static_cast<double>(angle))) * kRadius;
    pPosition->w *= kRadius;  // the original multiplies the whole vector

    const float distance = static_cast<float>(NextRandom() & 0x7FFFFF) * 5.96046448e-08f + kNearest;  // up to 0.75
    const float raised = distance >= kLowestUnk ? distance : kLowestUnk;
    *pVolume = LimitToUnit(1.0f - distance);
    *pUnk = raised >= 1.0f ? 1.0f : raised;
    *pDistance = distance;
}
