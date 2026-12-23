/**
 * gm_ball_robot.cpp — The robot that serves balls in practice and training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gm_ball_robot.hpp"

#include <cmath>
#include <cstring>

#include "game/audio/pong_audio_manager.hpp"
#include "pong_ball_internal.hpp"
#include "rage/audio/aud_control_pool.hpp"

using namespace pongGuest;

/** A character that belongs to the level. Only what the robot needs. */
struct ambientCharacter {
    struct Clip {
        AnimClip* m_pClip;              // +0x00
        uint8_t   m_unk04[0x7C];        // +0x04
        Clip*     m_pNext;              // +0x80
    };

    uint8_t           m_unk00[0x14];    // +0x00
    const char*       m_pName;          // +0x14
    uint8_t           m_unk18[4];       // +0x18
    AnimSkeleton*     m_pSkeleton;      // +0x1C
    uint8_t           m_unk20[0x74];    // +0x20
    Clip*             m_pClips;         // +0x94
    uint8_t           m_unk98[0x20];    // +0x98
    ambientCharacter* m_pNext;          // +0xB8
};

namespace {

struct AmbientManagerView {
    uint8_t           m_unk00[0x14];    // +0x00
    ambientCharacter* m_pCharacters;    // +0x14
};

ambientCharacter* FindCharacter(ambientCharacter* pCharacter, const char* pName) {
    while (pCharacter != nullptr && std::strcmp(pName, pCharacter->m_pName) != 0) {
        pCharacter = pCharacter->m_pNext;
    }
    return pCharacter;
}

AnimClip* FindClip(const ambientCharacter::Clip* pEntry, const char* pName) {
    for (; pEntry != nullptr; pEntry = pEntry->m_pNext) {
        if (std::strcmp(pName, pEntry->m_pClip->m_name) == 0) {
            return pEntry->m_pClip;
        }
    }
    return nullptr;
}

enum : uint16_t {
    kMessageStop = 0x25,
    kMessageLevelLoaded = 0x817,
    kMessageRobotLaunch = 0x869,
};

constexpr int kUpdateInstance = 11;     // slot of the physics level

float s_turnDuration = 0.5f;            // @ 0x825C9A04

}  // namespace

extern void* g_pAmbientMgr;                     // @ 0x8260668C  see AmbientManagerView
extern void* g_pAudioManager;                   // @ 0x82606410  pongAudioManager
extern void* g_pongMatchTiming;                 // @ 0x8271A2E8  the time is at +0x30

void* AnimSkeletonData_FindBone(void* pSkeletonData, const char* pName, unsigned int unused1,
                                unsigned int unused2);  // @ 0x8214B8D8
void  Matrix_RotateLocalY(phMat44* pMatrix, float angle);           // @ 0x82111EA0
void  pongShot_UpdateElasticity(void* pShot, float meter, int32_t level);   // @ 0x82283F10
void  util_6470(void* pTo, const void* pFrom);          // @ 0x821E6470  assignment of netBallHitData
extern "C" float pongPlayer_8E88_g(void* pMatchSlots);  // @ 0x821C8E88
namespace rage {
void ReleaseSingleton(void* pObject);                   // @ 0x821A9420  destructor of rage::xmlNode
}

// ─────────────────────────────────────────────────────────────────────────────
// Creation
// ─────────────────────────────────────────────────────────────────────────────

/** gmBallRobot::gmBallRobot @ 0x82111F50 | size: 0x158 */
gmBallRobot::gmBallRobot() {
    m_shot.Construct();

    // The end of the table
    const rage::audVector position = {0.0f, TableDims()->m_surfaceY, -(TableDims()->m_extentZ * 0.5f), 0.0f};
    m_motorSound.SetSound("LS_LVL_TRAINING:ROBOPONG_MOTOR_LP");
    audControl_SetGroup(&m_motorSound, static_cast<pongAudioManager*>(g_pAudioManager)->m_pBallGroup);
    m_motorSound.SetReverbVolume(0.8f);
    m_motorSound.SetPosition(position);

    RegisterMessageSink(this, 3);
    Reset();
}

/** gmBallRobot::~gmBallRobot @ 0x821120A8 | size: 0xB8 */
gmBallRobot::~gmBallRobot() {
    delete m_pFrame;
    rage::ReleaseSingleton(&m_shot);
}

/** gmBallRobot::OnMessage @ 0x82112160 | size: 0x20C [slot 1 of pongMessageSink] */
void gmBallRobot::OnMessage(const pongMessage* pMessage) {
    if (pMessage->m_id == kMessageLevelLoaded) {
        if (g_pAmbientMgr == nullptr || m_pCharacter != nullptr) {
            return;
        }
        m_pCharacter = FindCharacter(static_cast<AmbientManagerView*>(g_pAmbientMgr)->m_pCharacters, "robot");
        if (m_pCharacter == nullptr) {
            return;
        }
        m_pSkeleton = m_pCharacter->m_pSkeleton;
        m_pReloadClip = FindClip(m_pCharacter->m_pClips, "robot_reload");
        m_pFrame = new AnimFrame;
        AnimFrame_InitFromClip(m_pFrame, m_pReloadClip);

        const auto* const pBone =
            static_cast<const AnimBone*>(AnimSkeletonData_FindBone(m_pSkeleton->m_data, "launcher00", 0, 0));
        m_pLauncherBone = &m_pSkeleton->m_localBones[pBone->m_index];
        m_pLauncherMatrix = reinterpret_cast<const phMat44*>(m_pSkeleton->m_boneMatrices[pBone->m_index]);
    } else if (pMessage->m_id == kMessageStop) {
        m_isActive = false;
    }
}

/** gmBallRobot::Reset @ 0x82112370 | size: 0x198 */
void gmBallRobot::Reset() {
    m_shot.Reset();
    m_shot.m_quality = 1.0f;
    m_shot.m_force = 0.6f;                              // @ 0x82079B7C
    m_shot.m_hitForce = 1.0f;
    m_shot.m_kickPitchOffset = 0;
    m_shot.m_spinAxis = {};
    m_shot.m_ballPos = {0.0f, 1.0f, -1.475f, 0.0f};     // @ 0x8207A060
    m_shot.m_postHitSpeed = 4.8597698f;                 // @ 0x8207A05C
    m_shot.m_hitZone = 9;
    m_shot.m_swingType = 0;
    m_shot.m_side = 0;
    m_shot.m_tableTargetError = {};
    m_shot.m_tableTargetKick = {};
    m_shot.m_tableTargetPos[0] = 0.0f;
    m_shot.m_tableTargetPos[1] = -0.309217f;            // @ 0x8207A064
    m_shot.m_targetMaxError = 0.0f;
    m_shot.m_flags = (m_shot.m_flags & 0xFF) | 0x8000;
    m_shot.m_gamePace = ClampToRange(pongPlayer_8E88_g(g_pGameData), -1.0f, 1.0f);
    m_shot.m_elasticity = 1.0f;
    m_shot.m_hitElapsedTime = -1.0f;

    m_reloadTime = 0.0f;
    m_isReloading = false;
    m_fromAngle = 0.0f;
    m_toAngle = 0.0f;
    m_turnTime = s_turnDuration;
    m_isActive = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Shots
// ─────────────────────────────────────────────────────────────────────────────

/** gmBallRobot::Update @ 0x82112508 | size: 0xE4 */
void gmBallRobot::Update() {
    constexpr float kBallOffset = 0.057f;               // @ 0x8207A058

    if (m_pCharacter != nullptr) {
        UpdateAnimation();
    }
    // The path of the ball has no points yet, see BallPath_UpdateBall.
    if (FieldAt<int32_t>(ReadGuestPtr<void>(g_pBallPredictManager, 0x14), 0x25A8) != 0) {
        return;
    }
    if (m_isActive) {
        if (m_pCharacter != nullptr) {
            const phVec4& forward = m_pLauncherMatrix->row[2];
            const phVec4& origin = m_pLauncherMatrix->row[3];
            m_shot.m_ballPos = {
                __builtin_fmaf(forward.x, kBallOffset, origin.x),
                __builtin_fmaf(forward.y, kBallOffset, origin.y),
                __builtin_fmaf(forward.z, kBallOffset, origin.z),
                __builtin_fmaf(forward.w, kBallOffset, origin.w),
            };
        }
        void* const pLevel = GuestPtr<void>(g_playerManagerPtr);
        pongBallInstance* const pBall = ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
        pBall->m_position = m_shot.m_ballPos;
        CallVirtual(pLevel, kUpdateInstance, static_cast<uint32_t>(pBall->m_levelIndex));
    }
    ApplyShot();
}

/** gmBallRobot::AimAtTarget @ 0x821125F0 | size: 0x120 */
void gmBallRobot::AimAtTarget() {
    constexpr float kPi = 3.1415927f;                   // @ 0x82079B30
    constexpr float kLargestCosine = 0.99999988f;       // @ 0x82079C50

    m_shot.UpdateWorldTarget(1);
    const vec3 target = m_shot.m_worldTargetPos;
    const float x = target.x - m_pLauncherMatrix->row[3].x;
    const float z = target.z - m_pLauncherMatrix->row[3].z;
    const float distance = std::sqrt(x * x + z * z);

    float angle = 0.0f;
    if (distance != 0.0f) {
        const float cosine = (x * 0.0f + z) / distance;
        if (cosine > kLargestCosine) {
            angle = 0.0f;
        } else if (cosine < -1.0f) {
            angle = kPi;
        } else {
            angle = std::acos(cosine);
        }
    }
    m_toAngle = (target.x >= 0.0f ? 1.0f : -1.0f) * angle;
    m_fromAngle = 0.0f;
    m_turnTime = 0.0f;
    s_turnDuration = 0.3f;                              // @ 0x825C4890, a writable global in the original
}

/** gmBallRobot::Launch @ 0x82112710 | size: 0xDC */
void gmBallRobot::Launch() {
    pongShot& shot = g_playerShots[1];
    shot.m_hit.m_isLockingEnabled = 0;
    shot.m_hit.m_isLocked = 1;
    shot.m_hit.m_hitElapsedTime = FieldAt<float>(g_pongMatchTiming, 0x30);
    shot.m_hit.UpdateWorldTarget(1);
    pongShot_UpdateElasticity(&shot, 0.0f, 0);
    shot.m_hit.m_isLockingEnabled = 1;
    shot.m_hit.m_isLocked = 1;
    shot.m_slot = 1;
    shot.OnHit();

    m_reloadTime = 0.0f;
    m_isReloading = true;
    const pongBallInstance* const pBall = ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
    ReadGuestPtr<pongBallAudio>(pBall, 0x58)->PlayRobotLaunch(&shot.m_hit.m_ballPos);
    PostGameMessage(kMessageRobotLaunch, 0x40, 0, nullptr);

    m_turnTime = 0.0f;
    s_turnDuration = 0.8f;                              // @ 0x8202C4E4
    m_fromAngle = m_toAngle;
    m_toAngle = 0.0f;
}

/** gmBallRobot::ApplyShot @ 0x821127F0 | size: 0x7C */
void gmBallRobot::ApplyShot() const {
    pongBallHitData& hit = g_playerShots[1].m_hit;
    hit.m_isLockingEnabled = 0;
    hit.m_isLocked = 1;
    util_6470(&hit.m_quality, &m_shot.m_quality);       // the members that are sent over the network
    hit.m_tableTargetError = m_shot.m_tableTargetError;
    hit.m_tableTargetKick = m_shot.m_tableTargetKick;
    hit.m_tableTargetPos[0] = m_shot.m_tableTargetPos[0];
    hit.m_tableTargetPos[1] = m_shot.m_tableTargetPos[1];
}

/** Expanded inline in the original. */
bool gmBallRobot::HasTurned() const {
    return m_turnTime == s_turnDuration;
}

/** gmBallRobot::UpdateAnimation @ 0x82112870 | size: 0x154 */
void gmBallRobot::UpdateAnimation() {
    if (m_isReloading) {
        m_reloadTime += g_cm_frameTime;
        if (m_reloadTime >= m_pReloadClip->m_duration) {
            m_reloadTime = m_pReloadClip->m_duration;
            m_isReloading = false;
        }
    }
    AnimClip_Sample(m_pReloadClip, m_reloadTime, m_pFrame, true, true);
    AnimSkeleton_ApplyFrame(m_pSkeleton, m_pFrame);

    float angle = m_toAngle;
    if (m_turnTime < s_turnDuration) {
        m_turnTime += g_cm_frameTime;
        if (m_turnTime >= s_turnDuration) {
            m_turnTime = s_turnDuration;
        } else {
            angle = __builtin_fmaf((m_toAngle - m_fromAngle) / s_turnDuration, m_turnTime, m_fromAngle);
        }
    }
    Matrix_RotateLocalY(reinterpret_cast<phMat44*>(m_pLauncherBone->m_matrix), angle);
    AnimSkeleton_CalcBoneMatrices(m_pSkeleton);
}
