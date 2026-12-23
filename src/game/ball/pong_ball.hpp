/**
 * pong_ball.hpp — Ball, shot data, ball robot and paddle declarations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Except for gmBallNode and pongBallInstance the classes whose fields are known keep their PPC32
 * layout: vtables and pointers are 32-bit guest addresses and methods are not
 * virtual. The slot numbers in the comments are those of the original vtables.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "physics/ph_inst.hpp"
#include "scene/sg_physical.hpp"

struct pongImpactList;

// gdBallPredictManager  [vtable @ 0x8203DF30] is pongLerpCorrection in game/pong_lerp_queue.hpp.

struct pongBallInstance;

/**
 * gmBallNode  [vtables @ 0x820571DC, 0x82057288 (+0x60), 0x82057298 (+0x80)]
 *
 * The ball in the scene: its settings, its physics instance and its effects.
 * Also a renderable (+0x60) and a message sink (+0x80).
 */
struct gmBallNode : sgPhysicalObject, pongMessageSink {
    float    m_popFlyMinHeight = 1.0f;                  // +0x84  XML PopFlyMinHeight
    uint8_t  m_isLoaded = 1;                            // +0x88
    uint8_t  _pad89[3];                                 // +0x89
    float    m_scale = 1.0f;                            // +0x8C  XML Scale
    float    m_visualSpinScale = 1.0f;                  // +0x90  XML VisualSpinScale
    float    m_fadeValue = 1.0f;                        // +0x94  moves from m_fadeStart to m_fadeEnd = 1.0f; what it scales is not established
    float    m_fadeStart = 1.0f;                        // +0x98
    float    m_fadeEnd = 1.0f;                          // +0x9C
    float    m_fadeDuration = 0.0f;                     // +0xA0
    float    m_fadeTime = -1.0f;                        // +0xA4  -1 when not fading
    uint8_t  m_resetWhenActive = 1;                     // +0xA8  clear the effects as long as the ball has a collider
    uint8_t  _padA9[3];                                 // +0xA9
    uint32_t m_pTrails[2] = {};                         // +0xAC  fxBallTrail
    uint32_t m_pShadow = 0;                             // +0xB4  fxBallShadow
    uint32_t m_pSpinEffect = 0;                         // +0xB8  fxBallSpinTex
    uint32_t m_pSplash = 0;                             // +0xBC  fxBallSplash2D
    float    m_gamePace = 0.0f;                         // +0xC0  XML GamePace, as the names of the next eight
    float    m_gamePaceFactor = 2.0f;                   // +0xC4
    float    m_gamePaceNormalBias = -0.6f;              // +0xC8
    float    m_gamePaceNetworkBias = -0.6f;             // +0xCC
    int32_t  m_gamePaceStart = 5;                       // +0xD0
    float    m_minGamePaceDelta = 0.0f;                 // +0xD4
    float    m_maxGamePaceDelta = 0.1f;                 // +0xD8
    float    m_serveTimeout = 10.0f;                    // +0xDC
    float    m_networkFastestBallTravelTime = 0.2f;     // +0xE0
    uint8_t  m_unkE4[3] = {};                           // +0xE4
    uint8_t  _padE7[9];                                 // +0xE7
    vec3     m_lastMatrix[4];                           // +0xF0  matrix of the instance at the last update
    vec3     m_velocity = {};                           // +0x130  distance to the update before, by the frame time
    uint32_t m_ballColorVar = 0;                        // +0x140  global shader parameter "Ball_Color"
    uint8_t  _pad144[0x0C];                             // +0x144

    gmBallNode();                                // @ 0x822809B8
    ~gmBallNode() override;                      // [0]  @ 0x82280B18
    const char* GetName() const override;        // [19] @ 0x82280940
    bool IsType(uint32_t typeId) const override; // [20] @ 0x822808E8
    void RegisterFields() override;              // [21] @ 0x82280B98
    const char* GetTypeName() const override;    // [22] @ 0x82280940
    void Initialize() override;                  // [23] @ 0x82280D48
    void Terminate() override;                   // [24] @ 0x82281368
    void Reset() override;                       // [25] @ 0x82281408
    void Update() override;                      // [27] @ 0x82281630
    void Draw() override;                        // [29] @ 0x82281C10
    void* NewInstance() override;                // [37] @ 0x82282430
    void Draw(int bucket) override;              // [0] of the renderable    @ 0x82281CF8
    void OnMessage(const pongMessage* message) override;  // [1] of the message sink  @ 0x82281D10

    void SetTrails(int32_t power);               // @ 0x82282010
    void PlaceFromReplay();                      // @ 0x82282110
    void SpinMatrix(float time, const vec3* angularVelocity, vec3* matrix);  // @ 0x82282240
    void SetScale(float scale);                  // @ 0x82282318
    void ResetEffects();
};
static_assert(sizeof(void*) != 4 || sizeof(gmBallNode) == 0x150, "gmBallNode size");

/** pongBallAudio  [vtable @ 0x82057CDC] */
struct alignas(16) pongBallAudio {
    uint32_t m_pVtable;            // +0x000
    uint8_t  _pad004[0x0C];        // +0x004
    uint8_t  m_impactSound[0xA0];  // +0x010  audControl3d, as are the other sounds except for m_focusSound
    uint8_t  m_paddleSound[0xA0];  // +0x0B0
    uint8_t  m_focusSound[0x50];   // +0x150  audControl: replaces m_paddleSound for the focused player
    uint8_t  m_rollSound[0xA0];    // +0x1A0  many contacts one after the other
    uint8_t  m_spinSound[0xA0];    // +0x240
    float    m_minimumDistance;    // +0x2E0  of all sounds but the spin
    float    m_maximumDistance;    // +0x2E4
    float    m_spinMinimumDistance;  // +0x2E8
    float    m_spinMaximumDistance;  // +0x2EC
    float    m_spinRolloff;        // +0x2F0
    float    m_smashImpact;        // +0x2F4  1/10000 of it is the least impact for this sound, as for the next two
    float    m_hardImpact;         // +0x2F8
    float    m_mediumImpact;       // +0x2FC
    float    m_unk300;             // +0x300
    float    m_unk304;             // +0x304
    float    m_unk308;             // +0x308
    float    m_unk30C;             // +0x30C
    float    m_playerImpact;       // +0x310  1/10000 of it is the least impact for the loud player cue
    float    m_spinOffset;         // +0x314  along X, from the ball to the sound of its spin
    int32_t  m_itemCount;          // +0x318
    uint32_t m_pItems;             // +0x31C  array of owned strings: names of the materials, from ballsounds.list
    int32_t  m_highContacts;       // +0x320  above the table: contacts right after the last one
    uint8_t  m_isRolling;          // +0x324
    uint8_t  _pad325[3];           // +0x325
    int32_t  m_tableContacts;      // +0x328  since the last contact with something else
    int32_t  m_contactFrame;       // +0x32C  last contact with the table or the level
    uint32_t m_netFrame;           // +0x330  last contact with the net
    uint32_t m_playerFrame;        // +0x334  last contact with a player
    uint8_t  m_unk338;             // +0x338

    pongBallAudio* Construct();            // @ 0x8228A7D8
    pongBallAudio* ScalarDtor(int flags);  // [0] @ 0x8228ABE0
    void Destruct();                       // @ 0x8228AC30
    /** Plays the sound of a contact; `collision` is a pongBallCollision. False if there is none. */
    bool PreImpact(float impactSquared, int32_t collision, const vec3* position, int32_t material);  // @ 0x8228AD58
    void PlayPaddle(const vec3* position, int32_t slot);                    // @ 0x8228B6D0
    void PlayRobotLaunch(const vec3* position);                             // @ 0x8228BC88
    void PlaceSpin(int32_t slot, const vec3* position, bool isAfterLaunch);  // @ 0x8228BD58
};
static_assert(offsetof(pongBallAudio, m_playerImpact) == 0x310, "pongBallAudio layout");
static_assert(offsetof(pongBallAudio, m_unk338) == 0x338, "pongBallAudio layout");
static_assert(sizeof(pongBallAudio) == 0x340, "pongBallAudio size");

struct netBallHitData;

/** pongBallHit  [vtable @ 0x820573A8] */
struct pongBallHit {
    uint32_t m_pVtable;            // +0x00
    uint8_t  _pad04[0x2C];         // +0x04
    uint8_t  m_node[4];            // +0x30  embedded rage::xmlNode, size not established

    pongBallHit* DeletingDestructor(int flags);  // [0] @ 0x822824A8
};

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0  logging, empty in release

/**
 * pongBallHitData  [vtable @ 0x8203E59C]
 *
 * Everything about one shot. The field names marked "XML" are the ones the
 * class registers with the XML reader (see RegisterFields). The two entries of
 * the table at 0x8261A3D0 belong to the player slots; each follows 0x30 other
 * bytes there.
 */
struct pongBallHitData {
    uint32_t m_pVtable;            // +0x000
    uint8_t  _pad004[12];          // +0x004
    float    m_quality;            // +0x010  XML Quality
    float    m_force;              // +0x014  XML Force
    float    m_hitForce;           // +0x018  XML HitForce
    uint8_t  _pad01C[4];           // +0x01C
    vec3     m_worldTargetPos;     // +0x020  XML WorldTgtPos
    int32_t  m_kickPitchOffset;    // +0x030  XML KickPitchOffset, -31 to 31
    uint8_t  _pad034[12];          // +0x034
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
    int32_t  m_swingType;          // +0x09C  XML SwingType
    vec3     m_serveHitVelocity;   // +0x0A0  XML ServeHitVel
    vec3     m_serveHitAngularVelocity;  // +0x0B0  XML ServeHitAngVel
    uint16_t m_unk0C0;             // +0x0C0  +0x18 of the match score when the swing began
    uint16_t m_serveNumber;        // +0x0C2  serves in this game by then
    uint8_t  m_gameNumber;         // +0x0C4  finished games by then
    uint8_t  _pad0C5;              // +0x0C5
    uint16_t m_flags;              // +0x0C6  see the constants below
    uint8_t  _pad0C8[8];           // +0x0C8
    uint32_t m_unk0D0;             // +0x0D0
    uint8_t  m_isLocked;           // +0x0D4  nothing may be changed
    uint8_t  m_isLockingEnabled;   // +0x0D5
    uint8_t  m_side;               // +0x0D6  court side
    uint8_t  m_isServeMeterLeft;   // +0x0D7  g_bServeMeterLeft for player 0
    uint8_t  m_bUseFixedTarget;    // +0x0D8  take m_fixedTarget instead of m_tableTargetPos
    uint8_t  _pad0D9[7];           // +0x0D9
    vec3     m_tableTargetError;   // +0x0E0  XML TableTgtError
    vec3     m_tableTargetKick;    // +0x0F0  XML TableTgtKick
    float    m_tableTargetPos[2];  // +0x100  XML TableTgtPos: X and Z on the table, each in [-0.5, 0.5]
    uint8_t  _pad108[8];           // +0x108
    float    m_unk110[4];          // +0x110  the third is 0.5 at first
    vec3     m_fixedTarget;        // +0x120
    float    m_unk130;             // +0x130
    float    m_hitElapsedTime;     // +0x134  XML HitElapsedTime
    uint32_t m_unk138;             // +0x138
    float    m_unk13C;             // +0x13C
    float    m_unk140;             // +0x140  distance between the aim and +0x1E4 of the player
    float    m_targetMaxError;     // +0x144  XML TgtMaxError
    float    m_unk148;             // +0x148  1.134464 (65 degrees) at first
    float    m_unk14C;             // +0x14C
    uint8_t  m_unk150[3];          // +0x150
    uint8_t  _pad153;              // +0x153
    float    m_unk154;             // +0x154
    float    m_unk158;             // +0x158
    float    m_unk15C;             // +0x15C
    uint8_t  m_unk160;             // +0x160
    uint8_t  _pad161[15];          // +0x161

    pongBallHitData() = default;
    /** The members from +0x10 to +0xC8, which are sent over the network. */
    netBallHitData& SentData() { return *reinterpret_cast<netBallHitData*>(&m_quality); }
    const netBallHitData& SentData() const { return *reinterpret_cast<const netBallHitData*>(&m_quality); }
    pongBallHitData(const pongBallHitData& other);  // @ 0x821E6318
    pongBallHitData* Construct();                // @ 0x821D5E70
    pongBallHitData* CopyFrom(const pongBallHitData& other);  // @ 0x821D3FC8

    // Written out at every place in the original; the texts are its own.
    void Lock() {
        if (m_isLockingEnabled)
            m_isLocked = 1;
        else
            nop_8240E6D0("Cannot Lock when Lock is not enabled");
    }
    void Unlock() {
        if (m_isLockingEnabled)
            m_isLocked = 0;
        else
            nop_8240E6D0("Cannot Lock when Unlock is not enabled");
    }

    static constexpr uint16_t kFlagServe  = 0x1000;  // XML IsServe
    // The low bits count how often something was repeated, see pongPlayer_AimSwing.
    static constexpr uint16_t kCountMask  = 0x07FF;
    static constexpr uint16_t kFlagCounts = 0x0800;
    static constexpr uint16_t kFlagLoaded = 0x6000;  // set after loading, meaning not established

    /** Direction of the stronger axis of m_spinAxis. */
    enum SpinDirection {
        SPIN_NEGATIVE_X = 0,  // also no spin
        SPIN_POSITIVE_X = 1,
        SPIN_POSITIVE_Y = 2,
        SPIN_NEGATIVE_Y = 3,
    };

    // pong_ball_hit_data.cpp
    void Reset();                                // @ 0x821D5F70
    SpinDirection GetSpinDirection() const;      // @ 0x821D5998
    float Get5938() const;                       // @ 0x821D5938  7.5, 9.5 or 10 by the kind of swing
    /** Angular velocity of the ball for a spin of the given strength; world space with `alongShot`. @ 0x821D5010 */
    static void GetAngularVelocity(const vec3* spinAxis, vec3* outVelocity, const pongBallHitData* shot,
                                   bool alongShot);
    /** Turns a spin given relative to the way of the shot into world space. @ 0x82282E70 */
    void TurnAlongShot(vec3* spin) const;
    /** Takes the spin from how far four buttons are pressed: +Y, -Y, -X, +X. @ 0x821D6360 */
    void SetSpin(const float presses[4]);
    /** Adds to the spin, up to a length of `most`. The least length is always 0. @ 0x821D63E8 */
    void AddSpin(const float presses[4], float least, float most);
    void OnFieldsLoaded();                       // [2]  @ 0x821D6900
    bool IsType(uint32_t typeId);                // [20] @ 0x821D65C0
    void RegisterFields();                       // [21] @ 0x821D6608
    const char* GetKey();                        // [22] @ 0x821D65B0

    // pong_player_shot.cpp
    vec3 GetTargetPosition(uint8_t ignoreFixedTarget) const;      // @ 0x821D6470
    void UpdateWorldTarget(uint8_t ignoreFixedTarget);            // @ 0x821D62A8
    void UpdateWorldTargetWithoutKick();                          // @ 0x821D6308
    void UpdateGravity(float inputPower);                         // @ 0x821D6100
};
static_assert(sizeof(pongBallHitData) == 0x170, "pongBallHitData size");
static_assert(offsetof(pongBallHitData, m_flags) == 0xC6, "pongBallHitData layout");
static_assert(offsetof(pongBallHitData, m_targetMaxError) == 0x144, "pongBallHitData layout");

/** What a simulated flight met on its way. Filled by pongShot::Simulate, which sets only what happens. */
struct pongShotFlight {
    vec3    m_bounce;              // +0x00  where a serve meets the table for the first time
    vec3    m_edgeEntry;           // +0x10  where the ball came in under the table from beside it
    float   m_peakHeight;          // +0x20  greatest Y
    float   m_netHeight;           // +0x24  Y where it met the net
    uint8_t m_isBounceGood;        // +0x28  the first bounce is on the half of the server
    uint8_t m_isUnderTable;        // +0x29  m_edgeEntry is set and the ball did not come up again
    uint8_t m_hitsNet;             // +0x2A
    uint8_t _pad2B[5];             // +0x2B
};
static_assert(sizeof(pongShotFlight) == 0x30, "pongShotFlight size");

/** One way to play a shot. */
struct pongShotCandidate {
    vec3    m_velocity;            // +0x00  after the hit
    vec3    m_target;              // +0x10  where to aim to get closer to what was wanted
    float   m_peakHeight;          // +0x20
    float   m_netHeight;           // +0x24
    uint8_t m_isGood;              // +0x28
    uint8_t m_hitsNet;             // +0x29
    uint8_t _pad2A[2];             // +0x2A
    float   m_score;               // +0x2C
    float   m_pitch;               // +0x30  angle that the search began with
    uint8_t _pad34[12];            // +0x34

    bool IsNearMiss() const;       // @ 0x82285170
};
static_assert(sizeof(pongShotCandidate) == 0x40, "pongShotCandidate size");

/** Angles to try and what comes out of them. */
struct pongPitchSweep {
    pongShotCandidate m_candidates[32];  // +0x000
    float   m_from;                // +0x800
    float   m_to;                  // +0x804
    float   m_step;                // +0x808
    int32_t m_count;               // +0x80C
};

struct pongServeSearch {
    enum { kNumWanted = 0, kNumFaults = 1 };
    pongShotCandidate  m_candidates[2][32];  // +0x0000
    pongShotCandidate* m_sorted[2][32];      // +0x1000  by falling score
    float   m_from;                // +0x1100
    float   m_to;                  // +0x1104
    float   m_step;                // +0x1108
    int32_t m_count;               // +0x110C
};

/** Entry of the shot table at 0x8261A3D0, one for each player slot. */
struct pongShot {
    uint8_t _pad00[4];             // +0x00
    uint8_t m_isServeReady;        // +0x04  the contact point has been found
    uint8_t m_isServeWanted;       // +0x05  look for it in the next update
    uint8_t _pad06[0x1F];          // +0x06
    uint8_t m_unk25;               // +0x25
    uint8_t _pad26[2];             // +0x26
    int32_t m_slot;                // +0x28
    uint8_t _pad2C[4];             // +0x2C
    pongBallHitData m_hit;         // +0x30

    // pong_ball_flight.cpp
    void OnHit();                                                    // @ 0x82282758
    bool Launch(float time, bool unused, bool keepsQueue, bool isHit);      // @ 0x822827E8
    void PostSpinMessage() const;                                    // @ 0x82282C50
    vec3 GetAcceleration(const vec3* velocity, const vec3* spin) const;   // @ 0x822832D0
    void Bounce(const vec3* normal, vec3* position, vec3* velocity, vec3* spin, float radius,
                float friction, float restitution) const;            // @ 0x822830E0
    /** Flies the ball to the table; a serve goes on to the second bounce. @ 0x82284078 */
    void Simulate(const vec3* ball, const vec3* velocity, const vec3* spin, const vec3* target, bool isServe,
                  vec3* outEnd, bool checksTarget, pongShotFlight* flight) const;
    bool ComputePostHitVelocity(const vec3* ball, const vec3* target, float speed, const vec3* spin, bool isServe,
                                vec3* outVelocity, bool isDirect, bool checksTarget, float pitch,
                                pongShotCandidate* candidate) const;  // @ 0x822860D8

    // pong_shot_search.cpp
    bool FindServe(const vec3* ball, const vec3* target, const vec3* spin, vec3* outVelocity, float meter,
                   float unk);                                       // @ 0x822847B8
    bool FindVelocity(const vec3* ball, const vec3* target, const vec3* spin, vec3* outVelocity,
                      float speed);                                  // @ 0x822851D0
    int32_t SweepServes(const vec3* ball, const vec3* target, const vec3* spin, pongServeSearch* search,
                        bool isForFault, bool followsTarget) const;  // @ 0x822856F0
    int32_t SweepFaults(const vec3* ball, vec3* target, const vec3* spin, pongServeSearch* search,
                        bool unused) const;                          // @ 0x822858D0
    void SweepPitch(const vec3* ball, const vec3* target, float speed, const vec3* spin, pongPitchSweep* sweep,
                    bool goesUp) const;                              // @ 0x82285A70
    bool RateServe(pongShotCandidate* candidate) const;              // @ 0x82285C88
    bool RateFault(pongShotCandidate* candidate) const;              // @ 0x82285D58
    void InsertServe(pongShotCandidate* candidate, int32_t count, pongServeSearch* search) const;  // @ 0x82285E98
    void InsertFault(pongShotCandidate* candidate, int32_t count, pongServeSearch* search) const;  // @ 0x82285FB8
};
static_assert(sizeof(pongShot) == 0x1A0, "pongShot size");
extern "C" pongShot g_playerShots[2];           // @ 0x8261A3D0, also seen as netPlayerHitRecord
float pongShot_GetSpinPower(const vec3* spin, const vec3* velocity);  // @ 0x82282508
static_assert(sizeof(void*) != 4 || offsetof(pongServeSearch, m_from) == 0x1100, "pongServeSearch layout");

/** Scales a vector so that its length is between the limits; zero becomes {0, minimum, 0}. @ 0x821D4EA0 */
void Vector_ClampLength(vec3* vector, float minimum, float maximum);

// XML nodes for the enum types of HitZone and SwingType, declared only:
// xmlNodeStructHitZone slots 5 @ 0x821D6930 and 6 @ 0x821D6940,
// xmlNodeStructSwingType slot 5 @ 0x821D6948.

/** What the ball hit, as named by the log strings of ClassifyCollision. */
enum pongBallCollision {
    BALL_HIT_PADDLE_A = 0,  // paddle on the side of player 0
    BALL_HIT_PADDLE_B = 1,
    BALL_HIT_TABLE    = 2,
    BALL_HIT_NET      = 3,
    BALL_HIT_PLAYER   = 4,
    BALL_HIT_UNKNOWN  = 5,
};

/**
 * pongBallInstance  [vtables @ 0x8205700C, 0x82057094 (+0x50)]
 *
 * The physics instance of the ball.
 */
struct pongBallInstance : rage::phInst, pongMessageSink {
    pongBallInstance();                                    // @ 0x8227F870
    ~pongBallInstance() override;                          // [0]  @ 0x8227F990
    int32_t GetType() const override { return 4; }         // [1]  shared
    phMat44* GetLastMatrix() override { return &m_lastMatrix; }                      // [2]  @ 0x82280028
    void SetLastMatrix(const phMat44* matrix) override { m_lastMatrix = *matrix; }   // [3]  @ 0x82280030
    void GetVelocity(phVec4* out) override;                // [4]  @ 0x8227FF38
    void GetAngVelocity(phVec4* out) override;             // [5]  @ 0x8227FFB0
    void OnImpacts(rage::phImpactList* impactList, rage::phInst* other) override;    // [24] @ 0x8227FA48
    rage::phInst* PrepareForActivation(uint32_t* outCollider, const rage::phImpactList* impacts,
                                       const rage::phImpact* impact,
                                       const rage::phContact* contacts) override;    // [30] @ 0x8227FA28

    void OnMessage(const pongMessage* message) override;   // [1] of the vtable at +0x50 @ 0x822803F0

    pongBallCollision ClassifyCollision(uint32_t otherTypeFlags, int32_t otherPart,
                                        const vec3* direction);  // @ 0x82280070
    void HandleNetCollision();                             // @ 0x8227FDB0
    void ActivateBall(pongImpactList* impacts);            // @ 0x822801B8

    /** The matrices as rows of the game's vector type; the last one is the position. */
    vec3*       Rows() { return reinterpret_cast<vec3*>(m_matrix.row); }
    const vec3* Rows() const { return reinterpret_cast<const vec3*>(m_matrix.row); }
    vec3*       LastRows() { return reinterpret_cast<vec3*>(m_lastMatrix.row); }
    vec3&       Position() { return Rows()[3]; }
    const vec3& Position() const { return Rows()[3]; }

    // +0x50 is the vtable of pongMessageSink.
    uint8_t  m_bLogCollisions;     // +0x54
    uint8_t  m_bAllowActivation;   // +0x55
    uint8_t  _pad56[2];            // +0x56
    uint32_t m_pAudio;             // +0x58  pongBallAudio, owned
    uint8_t  _pad5C[4];            // +0x5C
    phMat44  m_lastMatrix;         // +0x60  ActivateBall takes the velocity from its distance to the position
    vec3     m_angularVelocity;    // +0xA0  of the predicted path
    vec3     m_lastAngularVelocity;  // +0xB0
    uint32_t m_tableHitFrame[2];   // +0xC0  frame of the last table hit on the side of each player
    uint32_t m_netHitFrame;        // +0xC8  frame of the last hit on the net
    uint8_t  _padCC[4];            // +0xCC
};
PH_CHECK_OFFSET32(pongBallInstance, m_bLogCollisions, 0x54);
PH_CHECK_OFFSET32(pongBallInstance, m_lastMatrix, 0x60);
PH_CHECK_OFFSET32(pongBallInstance, m_tableHitFrame, 0xC0);
static_assert(sizeof(void*) != 4 || sizeof(pongBallInstance) == 0xD0, "pongBallInstance size");
