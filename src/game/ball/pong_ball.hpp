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

#include "game/ball/pong_ball_hit_data.hpp"
#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "physics/ph_inst.hpp"
#include "platform/layout.h"
#include "rage/data/dat_base.hpp"
#include "scene/sg_physical.hpp"
#include "rage/debug_log.h"

class pongBallAudio;
struct pongImpactList;

// gdBallPredictManager  [vtable @ 0x8203DF30] is in game/pong_lerp_queue.hpp.

struct pongBallInstance;

/**
 * gmBallNode  [vtables @ 0x820571DC, 0x82057288 (+0x60), 0x82057298 (+0x80)]
 *
 * The ball in the scene: its settings, its physics instance and its effects.
 * Also a renderable (+0x60) and a message sink (+0x80).
 */
struct gmBallNode : sgPhysicalObject, msgMsgSink {
    float    m_popFlyMinHeight = 1.0f;                  // +0x84  XML PopFlyMinHeight
    uint8_t  m_isLoaded = 1;                            // +0x88
    uint8_t  m_paddingAfterLoaded[3];                   // +0x89
    float    m_scale = 1.0f;                            // +0x8C  XML Scale
    float    m_visualSpinScale = 1.0f;                  // +0x90  XML VisualSpinScale
    float    m_fadeValue = 1.0f;                        // +0x94  moves from m_fadeStart to m_fadeEnd = 1.0f; what it scales is not established
    float    m_fadeStart = 1.0f;                        // +0x98
    float    m_fadeEnd = 1.0f;                          // +0x9C
    float    m_fadeDuration = 0.0f;                     // +0xA0
    float    m_fadeTime = -1.0f;                        // +0xA4  -1 when not fading
    uint8_t  m_resetWhenActive = 1;                     // +0xA8  clear the effects as long as the ball has a collider
    uint8_t  m_paddingAfterResetFlag[3];                // +0xA9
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
    uint8_t  m_reservedFlags[3] = {};                   // +0xE4  purpose unknown
    uint8_t  m_paddingAfterReservedFlags[9];            // +0xE7
    vec3     m_lastMatrix[4];                           // +0xF0  matrix of the instance at the last update
    vec3     m_velocity = {};                           // +0x130  distance to the update before, by the frame time
    uint32_t m_ballColorVar = 0;                        // +0x140  global shader parameter "Ball_Color"
    uint8_t  m_paddingAfterColorVar[0x0C];              // +0x144

    gmBallNode();                                // @ 0x822809B8
    ~gmBallNode() override;                      // [0]  @ 0x82280B18
    const char* GetName() const override;        // [19] @ 0x82280940
    bool IsType(uint32_t typeId) const override; // [20] @ 0x822808E8
    void AddValues() override;              // [21] @ 0x82280B98
    const char* GetTypeName() const override;    // [22] @ 0x82280940
    void Initialize() override;                  // [23] @ 0x82280D48
    void Terminate() override;                   // [24] @ 0x82281368
    void Reset() override;                       // [25] @ 0x82281408
    void Update() override;                      // [27] @ 0x82281630
    void Draw() override;                        // [29] @ 0x82281C10
    void* NewInstance() override;                // [37] @ 0x82282430
    void Render(int bucket) override;              // [0] of the renderable    @ 0x82281CF8
    void Process(const pongMessage* message) override;  // [1] of the message sink  @ 0x82281D10

    void SetTrails(int32_t power);               // @ 0x82282010
    void PlaceFromReplay();                      // @ 0x82282110
    void SpinMatrix(float time, const vec3* angularVelocity, vec3* matrix);  // @ 0x82282240
    void SetScale(float scale);                  // @ 0x82282318
    void ResetEffects();
};
static_assert(sizeof(void*) != 4 || sizeof(gmBallNode) == 0x150, "gmBallNode size");

struct netBallHitData;

/** What a simulated flight met on its way. Filled by pongBallHit::Simulate, which sets only what happens. */
struct pongShotFlight {
    vec3    m_bounce;              // +0x00  where a serve meets the table for the first time
    vec3    m_edgeEntry;           // +0x10  the last place beside the table before the ball came in under it
    float   m_peakHeight;          // +0x20  greatest Y
    float   m_netHeight;           // +0x24  Y where it met the net
    uint8_t m_isBounceGood;        // +0x28  the first bounce is on the half of the server
    uint8_t m_isUnderTable;        // +0x29  m_edgeEntry is set and the ball did not come up again
    uint8_t m_hitsNet;             // +0x2A
    uint8_t m_paddingAfterHitsNet[5];  // +0x2B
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
    uint8_t m_paddingAfterHitsNet[2];  // +0x2A
    float   m_score;               // +0x2C
    float   m_pitch;               // +0x30  angle that the search began with
    uint8_t m_paddingAfterPitch[12];  // +0x34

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

/**
 * pongBallHit  [vtable @ 0x820573A8]
 *
 * The shot of a player, from the plan to the flight of the ball. There is one for each
 * player slot, in the table at 0x8261A3D0. What the members without a name are for is
 * not established; their values are those that the program sets at its start.
 */
struct pongBallHit : rage::datBase {
    uint8_t m_isServeReady;        // +0x04  the contact point has been found
    uint8_t m_isServeWanted;       // +0x05  look for it in the next update
    uint8_t m_paddingAfterServeFlags[2];  // +0x06
    float   m_reservedAfterServeFlags = 0.75f;  // +0x08  purpose unknown
    alignas(16) float m_reservedValues[3] = {0.25f, 0.25f, 0.25f};  // +0x10  purpose unknown
    uint8_t m_paddingAfterReservedValues[4];  // +0x1C
    float   m_reservedAfterValues = 1e-4f;  // +0x20  purpose unknown
    uint8_t m_reservedFlag = 1;    // +0x24  purpose unknown
    uint8_t m_allowsSoftShot = 1;  // +0x25  read by pongPlayer_ChooseSwingType; named by its use
    uint8_t m_paddingAfterReservedFlags[2];  // +0x26
    int32_t m_slot;                // +0x28
    uint8_t m_paddingAfterSlot[4];  // +0x2C
    pongBallHitData m_hit;         // +0x30

    // pong_ball_flight.cpp
    pongBallHit();
    ~pongBallHit() override;                                         // [0] @ 0x822824A8
    void OnHit();                                                    // @ 0x82282758
    bool Launch(float time, bool unused, bool keepsQueue, bool isHit);      // @ 0x822827E8
    /** Unlocks the shot, replaces what is sent of it and locks it again. The name is ours. */
    void SetHit(const netBallHitData& hit);                          // @ 0x82287040
    /**
     * Takes a hit that the other machine has sent and moves the ball accordingly, within `mergeTime` seconds
     * if `isBlended` is set. False if the hit is known or if the ball could not be launched. The name is ours.
     */
    bool MergeHit(float mergeTime, const netBallHitData& hit, bool isBlended);  // @ 0x82282A50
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

    // pong_shot_speed.cpp
    /** Lowers `speed` and `force` for a ball that would reach the end of the table too soon. @ 0x82283458 */
    void LimitSpeed(float* speed, float* force);
    void UpdateSpeed(float meter, int32_t level);                    // @ 0x822836C8
    void UpdateElasticity(float meter, int32_t level);               // @ 0x82283F10

    // pong_shot_search.cpp
    bool FindServe(const vec3* ball, const vec3* target, const vec3* spin, vec3* outVelocity, float meter,
                   float spinFraction);                              // @ 0x822847B8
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
TT_ASSERT_SIZE(pongBallHit, 0x1A0);
/* On every machine: messages take the hit from here (SentData). */
static_assert(offsetof(pongBallHit, m_allowsSoftShot) == 0x25 && offsetof(pongBallHit, m_hit) == 0x30, "pongBallHit layout");
extern pongBallHit g_playerShots[2];               // @ 0x8261A3D0, by player index
int32_t pongBallHit_GetSpinOctant(const vec3* spin, const vec3* velocity);  // @ 0x821D61A8
float pongBallHit_GetSpinPower(const vec3* spin, const vec3* velocity);  // @ 0x82282508
static_assert(sizeof(void*) != 4 || offsetof(pongServeSearch, m_from) == 0x1100, "pongServeSearch layout");

/** Scales a vector so that its length is between the limits; zero becomes {0, minimum, 0}. @ 0x821D4EA0 */
void Vector_ClampLength(vec3* vector, float minimum, float maximum);

/** What the ball hit, as named by the log strings of ClassifyCollision. */
enum pongBallCollision {
    BALL_HIT_PADDLE_A = 0,  // paddle on the side of player 0
    BALL_HIT_PADDLE_B = 1,
    BALL_HIT_TABLE    = 2,
    BALL_HIT_NET      = 3,
    BALL_HIT_PLAYER   = 4,
    BALL_HIT_UNKNOWN  = 5,
};

/** Base class of pongBallInstance in the original, which has no table for it. What it declares itself is not known. */
struct pongInstance : rage::phInst {};

/**
 * pongBallInstance  [vtables @ 0x8205700C, 0x82057094 (+0x50)]
 *
 * The physics instance of the ball.
 */
struct pongBallInstance : pongInstance, msgMsgSink {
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

    void Process(const pongMessage* message) override;   // [1] of the vtable at +0x50 @ 0x822803F0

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

    // +0x50 is the vtable of msgMsgSink.
    uint8_t  m_bLogCollisions;     // +0x54
    uint8_t  m_bAllowActivation;   // +0x55
    uint8_t  m_paddingAfterAllowActivation[2];  // +0x56
    pongBallAudio* m_pAudio;       // +0x58  owned
    uint8_t  m_paddingAfterAudio[4];  // +0x5C
    phMat44  m_lastMatrix;         // +0x60  ActivateBall takes the velocity from its distance to the position
    vec3     m_angularVelocity;    // +0xA0  of the predicted path
    vec3     m_lastAngularVelocity;  // +0xB0
    uint32_t m_tableHitFrame[2];   // +0xC0  frame of the last table hit on the side of each player
    uint32_t m_netHitFrame;        // +0xC8  frame of the last hit on the net
    uint8_t  m_paddingAfterNetHitFrame[4];  // +0xCC
};
PH_CHECK_OFFSET32(pongBallInstance, m_bLogCollisions, 0x54);
PH_CHECK_OFFSET32(pongBallInstance, m_lastMatrix, 0x60);
PH_CHECK_OFFSET32(pongBallInstance, m_tableHitFrame, 0xC0);
static_assert(sizeof(void*) != 4 || sizeof(pongBallInstance) == 0xD0, "pongBallInstance size");

extern const float g_shotGravity;  // @ 0x825C7600  = -11.85f
extern pongBallInstance** g_gameBallStatePtr;  // @ 0x8271A2F4  points to a pointer to the ball
extern int32_t g_currentInputSlot;  // @ 0x82606578  slot of the player who hit the ball last
extern gmBallNode* g_activeBallNodePtr;  // @ 0x82606570  a gmBallNode
extern float g_ballHitTime;  // @ 0x8260657C
extern float g_lastBallHitTime;  // @ 0x82606574  time from which ball samples are kept, see 0x82282A50
