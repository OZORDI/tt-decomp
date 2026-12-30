/**
 * pong_ball_hit_data.hpp — everything about one shot
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_enum_types.hpp"
#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "platform/layout.h"
#include "rage/debug_log.h"

struct netBallHitData;

/**
 * pongBallHitData  [vtable @ 0x8203E59C]
 *
 * Everything about one shot. The field names marked "XML" are the ones the
 * class registers with the XML reader (see AddValues). The two entries of
 * the table at 0x8261A3D0 belong to the player slots; each follows 0x30 other
 * bytes there.
 */
struct pongBallHitData : public rage::xmlNodeStruct {
    class xmlNodeStructHitZone;
    class xmlNodeStructSwingType;

    /**
     * Values of m_swingType. ITZ: in the zone, with the focus meter. The order is the one that the code uses: a hit in the
     * zone of a slam turns 5 into 6 and 9 and 10 into 11, and only 8 takes the multiplier for a partial meter. The names
     * at 0x825C766C, which only the log and the XML files use, have another order from 6 on.
     */
    enum SwingType : int32_t {
        SWING_NONE = 0,
        SWING_SERVE = 1,
        SWING_SOFT_SERVE = 2,
        SWING_SOFT = 3,
        SWING_BLOCK = 4,
        SWING_NORMAL = 5,
        SWING_SLAM = 6,
        SWING_SPECIAL = 7,
        SWING_ITZ_PARTIAL = 8,       // the first of those that need the meter
        SWING_ITZ_FULL = 9,
        SWING_ITZ_MAX = 10,
        SWING_ITZ_SLAM = 11,
    };

    TT_HOST_ALIGNAS(16) float m_quality;   // +0x010  XML Quality; a netBallHitData begins here
    float    m_force;              // +0x014  XML Force
    float    m_hitForce;           // +0x018  XML HitForce
    uint8_t  m_paddingAfterHitForce[4];  // +0x01C
    vec3     m_worldTargetPos;     // +0x020  XML WorldTgtPos
    int32_t  m_kickPitchOffset;    // +0x030  XML KickPitchOffset, -31 to 31
    uint8_t  m_paddingAfterKickPitchOffset[12];  // +0x034
    vec3     m_spinAxis;           // +0x040  XML SpinAxis
    vec3     m_spinVelocity;       // +0x050  angular velocity for m_spinAxis
    vec3     m_ballPos;            // +0x060  XML BallPos
    vec3     m_paddleVelocity;     // +0x070  XML PaddleVel
    float    m_postHitSpeed;       // +0x080  XML PostHitSpeed
    float    m_gamePace;           // +0x084  XML GamePace
    float    m_serveMeterValue;    // +0x088  XML ServeMeterVal
    float    m_elasticity;         // +0x08C  XML Elasticity
    float    m_extraCornerBounceAngle;  // +0x090  XML ExtraCornerBounceAngle
    float    m_gravity;            // +0x094  XML Gravity
    int32_t  m_hitZone;            // +0x098  XML HitZone
    int32_t  m_swingType;          // +0x09C  XML SwingType, see SwingType
    vec3     m_serveHitVelocity;   // +0x0A0  XML ServeHitVel
    vec3     m_serveHitAngularVelocity;  // +0x0B0  XML ServeHitAngVel
    uint16_t m_rallyCount;         // +0x0C0  +0x18 of the match score when the swing began
    uint16_t m_serveNumber;        // +0x0C2  serves in this game by then
    uint8_t  m_gameNumber;         // +0x0C4  finished games by then
    uint8_t  m_paddingAfterGameNumber;  // +0x0C5
    uint16_t m_flags;              // +0x0C6  see the constants below
    uint8_t  m_paddingAfterFlags[8];  // +0x0C8
    uint32_t m_swingState;         // +0x0D0
    uint8_t  m_isLocked;           // +0x0D4  nothing may be changed
    uint8_t  m_isLockingEnabled;   // +0x0D5
    uint8_t  m_side;               // +0x0D6  court side
    uint8_t  m_isServeMeterLeft;   // +0x0D7  moves the serve meter of the training from x 800 to 700
    uint8_t  m_bUseFixedTarget;    // +0x0D8  take m_fixedTarget instead of m_tableTargetPos
    uint8_t  m_paddingAfterFixedTargetFlag[7];  // +0x0D9
    vec3     m_tableTargetError;   // +0x0E0  XML TableTgtError
    vec3     m_tableTargetKick;    // +0x0F0  XML TableTgtKick
    float    m_tableTargetPos[2];  // +0x100  XML TableTgtPos: X and Z on the table, each in [-0.5, 0.5]
    uint8_t  m_paddingAfterTableTargetPos[8];  // +0x108
    float    m_reservedAfterTableTargetPos[4];  // +0x110  the third is 0.5 at first
    vec3     m_fixedTarget;        // +0x120
    float    m_forceIncrease;      // +0x130
    float    m_hitElapsedTime;     // +0x134  XML HitElapsedTime
    uint32_t m_reservedAfterHitElapsedTime;  // +0x138  only cleared and copied, purpose unknown
    float    m_serveSpinFraction;  // +0x13C
    float    m_aimDistance;        // +0x140  distance between the aim and +0x1E4 of the player
    float    m_targetMaxError;     // +0x144  XML TgtMaxError
    float    m_maxPitch;           // +0x148  1.134464 (65 degrees) at first
    float    m_pitch;              // +0x14C
    uint8_t  m_isAimPushed;        // +0x150  the spin of the incoming ball moves the aim
    uint8_t  m_isSpecialtySwing;   // +0x151
    uint8_t  m_isFocusShot;        // +0x152
    uint8_t  m_paddingAfterFocusShot;  // +0x153
    float    m_distanceFactor;     // +0x154
    float    m_finalSpeed;         // +0x158
    float    m_pacedSpeed;         // +0x15C
    uint8_t  m_isNetHit;           // +0x160
    uint8_t  m_paddingAfterNetHit[15];  // +0x161

    pongBallHitData();                           // @ 0x821D5E70
    pongBallHitData(const pongBallHitData& other);  // @ 0x821E6318
    pongBallHitData& operator=(const pongBallHitData& other);  // @ 0x821D3FC8
    /** The members from +0x10 to +0xC8, which are sent over the network. */
    netBallHitData& SentData() { return *reinterpret_cast<netBallHitData*>(&m_quality); }
    const netBallHitData& SentData() const { return *reinterpret_cast<const netBallHitData*>(&m_quality); }

    // Written out at every place in the original; the texts are its own.
    void Lock() {
        if (m_isLockingEnabled)
            m_isLocked = 1;
        else
            rage_DebugLog("Cannot Lock when Lock is not enabled");
    }
    void Unlock() {
        if (m_isLockingEnabled)
            m_isLocked = 0;
        else
            rage_DebugLog("Cannot Lock when Unlock is not enabled");
    }

    static constexpr uint16_t kFlagServe  = 0x1000;  // XML IsServe
    // The low bits count how often something was repeated, see pongPlayer_AimSwing.
    static constexpr uint16_t kCountMask  = 0x07FF;
    static constexpr uint16_t kFlagCounts = 0x0800;
    static constexpr uint16_t kFlagLoaded = 0x6000;  // set after loading, meaning not established

    /** Direction of the stronger axis of m_spinAxis. Names from the table of gdUnlockConditionFinalHitData::xmlNodeStructSpinType, 0x825C760C. */
    enum SpinType {
        SPIN_TOP = 0,    // about -x; also no spin
        SPIN_BACK = 1,   // about +x
        SPIN_LEFT = 2,   // about +y
        SPIN_RIGHT = 3,  // about -y
    };

    // pong_ball_hit_data.cpp
    void Reset();                                // @ 0x821D5F70
    SpinType GetSpinType() const;      // @ 0x821D5998
    /** The highest speed of a shot without spin, by the kind of swing, before the factors of its height and distance. Named by its use. */
    float GetFastestSpeed() const;               // @ 0x821D5938
    /** Angular velocity of the ball for a spin of the given strength; world space with `alongShot`. @ 0x821D5010 */
    static void GetAngularVelocity(const vec3* spinAxis, vec3* outVelocity, const pongBallHitData* shot,
                                   bool alongShot);
    /** Turns a spin given relative to the way of the shot into world space. @ 0x82282E70 */
    void TurnAlongShot(vec3* spin) const;
    /** Takes the spin from how far four buttons are pressed: +Y, -Y, -X, +X. @ 0x821D6360 */
    void SetSpin(const float presses[4]);
    /** Adds to the spin, up to a length of `most`. The least length is always 0. @ 0x821D63E8 */
    void AddSpin(const float presses[4], float least, float most);
    void PostLoadProperties() override;          // [2]  @ 0x821D6900
    bool IsType(uint32_t typeId) const override; // [20] @ 0x821D65C0
    void AddValues() override;              // [21] @ 0x821D6608
    const char* GetTypeName() const override;    // [22] @ 0x821D65B0

    // pong_player_shot.cpp
    vec3 GetTargetPosition(uint8_t ignoreFixedTarget) const;      // @ 0x821D6470
    void UpdateWorldTarget(uint8_t ignoreFixedTarget);            // @ 0x821D62A8
    void UpdateWorldTargetWithoutKick();                          // @ 0x821D6308
    void UpdateGravity(float inputPower);                         // @ 0x821D6100

private:
    /** Everything but the vtable and the padding. Written out in both places of the original. */
    void CopyMembers(const pongBallHitData& other);
};
XML_ENUM_FIELD_TYPE(pongBallHitData::xmlNodeStructHitZone, g_hitZoneFieldType, 19);  // @ 0x825CB3E0, vtable @ 0x8203E600
XML_ENUM_FIELD_TYPE(pongBallHitData::xmlNodeStructSwingType, g_swingTypeFieldType, 12);  // @ 0x825CB3E4, vtable @ 0x8203E628
static_assert(sizeof(void*) != 4 || sizeof(pongBallHitData) == 0x170, "pongBallHitData size");
static_assert(sizeof(void*) != 4 || offsetof(pongBallHitData, m_flags) == 0xC6, "pongBallHitData layout");
static_assert(sizeof(void*) != 4 || offsetof(pongBallHitData, m_targetMaxError) == 0x144, "pongBallHitData layout");
