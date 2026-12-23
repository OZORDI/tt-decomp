/**
 * pong_ball_node.cpp — The ball's scene node
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ball_internal.hpp"

#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"
#include "game/misc/cm_factory_support.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/fx_effects.hpp"
#include "graphics/grc_effect.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/audio/aud_control.hpp"

#include <algorithm>
#include <cmath>

using namespace pongGuest;

extern uint32_t g_activeBallNodePtr;           // @ 0x82606570
extern uint32_t g_assetManager[];              // @ 0x825D0080  the depth of its folder stack is at +0x600
extern uint32_t g_messageSinkCount;            // @ 0x825F3864
extern void*    g_messageSinks[256];           // @ 0x825F3868
extern uint32_t g_messageSinkGroups[256];      // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[64];      // @ 0x825F3A68
extern void*    g_phShadowState;               // @ 0x826063C8
extern void*    g_pDrawBucketManager;          // @ 0x826064F4
extern uint32_t g_phFrameIndex;                // @ 0x826065DC  the frame that is being filled
extern void*    g_pLevelDataManager;           // @ 0x8271A310
extern float    lbl_82606740[];                // @ 0x82606740  origin
extern uint8_t  g_unk82630710[];               // @ 0x82630710  argument for the trails
extern int32_t  lbl_825C9A2C;                  // @ 0x825C9A2C  1 in training, 2 for a spectator
extern uint8_t  lbl_825D2C78[];                // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t  lbl_825D2CB8[];                // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t  lbl_825D2CD4[];                // @ 0x825D2CD4  type descriptor of pongBallInstance
extern uint8_t  g_type_phBoundSphere[];        // @ 0x825DE100  type descriptor of rage::phBoundSphere
extern "C" void* g_pShadowMap;                // @ 0x825EB2FC  the ball's visibility of two frames is at +0x440

extern uint8_t  lbl_825C5EC8[];                // @ 0x825C5EC8  options; [0x30] big ball, [0x48] other look of the trails

uint8_t g_ballSoundOffsetEnabled = 0;          // @ 0x8260656D  move the second sound of the ball along X
void*   g_ballSpinLooks = nullptr;             // @ 0x8271A7F8  index at +0x2C, entries of 12 bytes from +0x00

extern "C" void rage_free(void* memory);           // @ 0x820C00C0
extern void gmBallNode_DestructBase(void* node);  // @ 0x823D90A0  destructor of the base class
extern void sgRMDrawable_RegisterFields(void* self);                                  // @ 0x823D8F18
extern void lvlTableTop_vfn_23(void* node);        // @ 0x823D9160  slot 23 of the base class
extern "C" void atFactory_GetFactory(void* pathStack, const char* folder);           // @ 0x822E2E60  pushes a folder
extern void* rlEvent_Init(void* object, int offset, void* fromType, void* toType,
                          int isReference);                                           // @ 0x82430978  __RTDynamicCast
extern void game_3860(void* gameState, int unused, const char* caller);              // @ 0x821D3860  clears the ball prediction
extern void* pg_C2A0_g(void* levelDataManager, int level);                           // @ 0x821DC2A0  data of the level
extern void game_4B60(void* simulator, uint32_t levelIndex);                         // @ 0x822C4B60  deactivates an instance
extern void rage_3E10(void* ballPredictManager);   // @ 0x821D3E10  keeps the predictions for the frame
struct pongDrawBucketManager;
extern void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);  // @ 0x822278D8
extern pongBallInstance* cmOperatorCtor_F870_w(void* memory);                        // @ 0x8227F870  constructor
extern void phMat44_TransformPoint(const phMat44* matrix, phVec4* point);            // @ 0x820D2038
extern void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);           // @ 0x820C3BC8
extern void Matrix_Orthonormalize(float* matrix);  // @ 0x820C9220

namespace {

constexpr uint32_t kTrailSize          = 0xB4D0;
constexpr float    kBallRadius         = 0.02f;        // @ 0x825C8138
constexpr float    kMaxAngularSpeed    = 125.66371f;   // @ 0x8207A31C  20 turns in a second
constexpr float    kSphereInertia      = 0.6666667f;   // @ 0x825D4164  of a hollow sphere: 2/3 m r^2

/** What pongRenderable's constructor stores. */
struct Renderable {
    uint32_t m_pVtable;            // +0x00
    float    m_sortKey;            // +0x04
    uint32_t m_unk08;              // +0x08
    int32_t  m_unk0C;              // +0x0C

    void Construct(uint32_t vtable) {
        m_pVtable = vtable;
        m_sortKey = 0.0f;
        m_unk08   = 0;
        m_unk0C   = -1;
    }
};

/** Sizes and times of a mark of the ball. Width and height. */
struct BallSplashLook {
    uint8_t _pad00[0x40];          // +0x00
    float   m_start[2];            // +0x40
    float   m_end[2];              // +0x48
    float   m_topspinEnd[2];       // +0x50
    float   m_topspinTime;         // +0x58  seconds
    float   m_time;                // +0x5C
    uint8_t _pad60[0x10];          // +0x60
};
static_assert(sizeof(BallSplashLook) == 0x70, "BallSplashLook size");
extern BallSplashLook g_ballSplashLooks[2];    // @ 0x82630730

/** fxBallSplash2D  [vtables @ 0x82057198, 0x820571A8 (+0x04)] */
struct BallSplash {
    /** A picture on the table (0) or before the net (1) that turns around. Empty at first. */
    struct Mark {
        uint8_t  m_isActive;       // +0x00
        uint8_t  _pad01[3];        // +0x01
        float    m_corners[4][2];  // +0x04  0, -1000 at first
        uint8_t  _pad24[0x0C];     // +0x24
        float    m_position[3];    // +0x30  0, -1000, 1000 at first
        uint8_t  _pad3C[4];        // +0x3C
        float    m_age;            // +0x40  seconds
        float    m_startAngle;     // +0x44
        float    m_turn;           // +0x48  angle that is added until the end
        uint8_t  _pad4C[4];        // +0x4C
    };
    struct Drop {
        uint8_t  m_unk00;          // +0x00
        uint8_t  _pad01[0x4F];     // +0x01
    };

    uint32_t   m_pVtable;          // +0x000
    Renderable m_renderable;       // +0x004
    uint8_t    _pad014[0x0C];      // +0x014
    Mark       m_marks[2];         // +0x020
    Drop       m_drops[4];         // +0x0C0
    uint8_t    _pad200[0x40];      // +0x200

    BallSplash* Reset();           // @ 0x82389BD8
    void Update();                 // @ 0x82389FD8
};
static_assert(sizeof(BallSplash::Mark) == 0x50, "BallSplash::Mark size");
static_assert(sizeof(BallSplash) == 0x240, "BallSplash size");

uint32_t AddressOf(const void* object) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
}

phMat44* AsMatrix(vec3* rows) {
    return reinterpret_cast<phMat44*>(rows);
}

void* Level() {
    return GuestPtr<void>(g_playerManagerPtr);
}

pongBallInstance* BallInstance() {
    return ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

bool IsReplayPlaying() {
    return FieldAt<int32_t>(GuestPtr<void>(g_pReplayMgr), 0x68CF0) == 1;
}

vec3 Cross(const vec3& a, const vec3& b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f };
}

void SetSoundPosition(uint8_t* control, const vec3& position) {
    reinterpret_cast<rage::audControl3d*>(control)->SetPosition(reinterpret_cast<const rage::audVector&>(position));
}

void AddToDrawBucket(Renderable* renderable) {
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable,
                            FieldAt<uint32_t>(g_pDrawBucketManager, 0x5C));
}

void AddMessageSink(void* sink, uint32_t group) {
    g_messageSinkTargets[g_messageSinkCount] = 0x80;
    g_messageSinks[g_messageSinkCount]       = sink;
    g_messageSinkGroups[g_messageSinkCount]  = group;
    ++g_messageSinkCount;
}

/** The last component of the rotation rows stays as it is. */
void SetIdentity(vec3 (&matrix)[4]) {
    for (int row = 0; row < 3; ++row) {
        matrix[row].x = row == 0 ? 1.0f : 0.0f;
        matrix[row].y = row == 1 ? 1.0f : 0.0f;
        matrix[row].z = row == 2 ? 1.0f : 0.0f;
    }
    matrix[3] = {};
}

}  // namespace

/** Neither watched nor in training; the first test is not established. io_23E0 @ 0x822823E0 | size: 0x50 */
bool io_23E0() {
    return static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) == 0 && lbl_825C9A2C == 0;
}

/** fxBallSplash2D::Reset @ 0x82389BD8 | size: 0x74 */
BallSplash* BallSplash::Reset() {
    for (Mark& mark : m_marks) {
        mark.m_isActive = 0;
        for (float (&corner)[2] : mark.m_corners) {
            corner[0] = 0.0f;
            corner[1] = -1000.0f;
        }
        mark.m_position[0] = 0.0f;
        mark.m_position[1] = -1000.0f;
        mark.m_position[2] = 1000.0f;
        mark.m_age        = 0.0f;
        mark.m_startAngle = 0.0f;
        mark.m_turn       = 0.0f;
    }
    return this;
}

/**
 * fxBallSplash2D::Update @ 0x82389FD8 | size: 0x350 (was phBoundCapsule_9FD8_g)
 *
 * Turns and resizes the two marks. The first one plays its size and angle
 * backwards. A ball with topspin has other sizes and times.
 */
void BallSplash::Update() {
    if (ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0) == nullptr)
        return;
    alignas(16) vec3 velocity = *reinterpret_cast<const vec3*>(lbl_82606740);
    alignas(16) vec3 spin     = *reinterpret_cast<const vec3*>(lbl_82606740);
    if (!ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14)->GetNextVelocity(&velocity, &spin))
        return;

    const bool isTopspin = (velocity.z > 0.0f && spin.x > 0.0f) || (velocity.z < 0.0f && spin.x < 0.0f);
    for (int i = 0; i < 2; ++i) {
        Mark& mark = m_marks[i];
        const BallSplashLook& look = g_ballSplashLooks[i];
        if (!mark.m_isActive)
            continue;
        if (FieldAt<int32_t>(GuestPtr<void>(g_pReplayMgr), 0x68CF0) == 1)
            mark.m_isActive = 0;
        mark.m_age += g_cm_frameTime;
        const float duration = isTopspin ? look.m_topspinTime : look.m_time;
        if (mark.m_age >= duration)
            mark.m_isActive = 0;
        if (!mark.m_isActive)
            continue;

        float part = duration > 0.0f ? mark.m_age / duration : 1.0f;
        if (i == 0)
            part = 1.0f - part;
        const float (&end)[2] = isTopspin ? look.m_topspinEnd : look.m_end;
        const float height = ((end[1] - look.m_start[1]) * part + look.m_start[1]) * 0.5f;
        const float width  = ((end[0] - look.m_start[0]) * part + look.m_start[0]) * 0.5f;
        mark.m_corners[0][0] = -width;
        mark.m_corners[0][1] = -height;
        mark.m_corners[1][0] = -width;
        mark.m_corners[1][1] = height;
        mark.m_corners[2][0] = width;
        mark.m_corners[2][1] = -height;
        mark.m_corners[3][0] = width;
        mark.m_corners[3][1] = height;

        constexpr float kFullTurn = 6.2831855f;
        float angle = mark.m_turn * part + mark.m_startAngle;
        if (angle > kFullTurn)
            angle -= kFullTurn;
        for (float (&corner)[2] : mark.m_corners) {
            const float x = corner[0], y = corner[1];
            const float cosine = static_cast<float>(cos(angle));
            const float sine   = static_cast<float>(sin(angle));
            corner[0] = cosine * x - sine * y + mark.m_position[0];
            corner[1] = cosine * y + sine * x + (i == 0 ? mark.m_position[1] : mark.m_position[2]);
        }
    }
}

/**
 * fxBallTrail_Construct @ 0x822812A8 | size: 0x5C
 *
 * The first half is the constructor of fxTrail, inlined.
 */
void* fxBallTrail_Construct(void* memory) {
    static_cast<Renderable*>(memory)->Construct(0x8206ACDC);
    FieldAt<uint32_t>(memory, 0x3C28) = 0;
    FieldAt<uint32_t>(memory, 0x3C2C) = 0;
    static_cast<fxBallTrail*>(memory)->fxBallTrail::Reset();
    FieldAt<uint32_t>(memory, 0) = 0x820571B8;
    return memory;
}

/** Deleting destructor of the base of fxBallSpin and fxBallSpinTex. rage_1308 @ 0x82281308 | size: 0x5C */
void* fxBallSpin_ScalarDtor(void* spin, uint32_t flags) {
    FieldAt<uint32_t>(spin, 0x10) = 0x82027B34;
    if (flags & 1)
        rage_free(spin);
    return spin;
}

/** Destructor entry for the base at +0x10. fxBallSpinTex_rtti_72CC_0 @ 0x822824A0 | size: 0x8 */
void* fxBallSpin_DtorThunk(void* base, uint32_t flags) {
    return fxBallSpin_ScalarDtor(static_cast<uint8_t*>(base) - 0x10, flags);
}

/** gmBallNode::DeletingDestructor @ 0x82280B18 | size: 0x80 */
gmBallNode* gmBallNode::DeletingDestructor(int flags) {
    m_pVtable  = 0x820571DC;
    m_pVtableB = 0x82057288;
    m_pVtableC = 0x82027B34;  // the original first stores the class's own vtable here
    gmBallNode_DestructBase(this);
    if (flags & 1)
        rage_free(this);
    return this;
}

/** Destructor entry for the base at +0x80. gmBallNode_SecondaryDtorThunk @ 0x82282498 | size: 0x8 */
gmBallNode* gmBallNode_SecondaryDtorThunk(void* baseC, int flags) {
    return reinterpret_cast<gmBallNode*>(static_cast<uint8_t*>(baseC) - 0x80)->DeletingDestructor(flags);
}

/**
 * gmBallNode_TertiaryDtorThunk @ 0x82281CF8 | size: 0x14
 *
 * Slot 0 of the vtable at +0x60. Calls slot 0 of the object at +0x1C of that
 * base with whatever the caller passed as further arguments.
 */
void gmBallNode_TertiaryDtorThunk(void* baseB, uint32_t argument) {
    CallVirtual(ReadGuestPtr<void>(baseB, 0x1C), 0, argument);
}

/** gmBallNode::GetTypeName @ 0x82280940 | size: 0xC */
const char* gmBallNode::GetTypeName() {
    return "gmBallNode";  // @ 0x820570A0
}

/**
 * gmBallNode::IsType @ 0x822808E8 | size: 0x58
 *
 * A type id is the address of a variable that holds it. The first is this
 * class's or a base class's, as are the others; which is which is not known.
 */
bool gmBallNode::IsType(uint32_t typeId) {
    switch (typeId) {
    case 0x825C4954:
    case 0x825C2D74:
    case 0x825C2D78:
    case 0x825C93D0:
        return true;
    default:
        return false;
    }
}

/** gmBallNode::RegisterFields @ 0x82280B98 | size: 0x1B0 */
void gmBallNode::RegisterFields() {
    sgRMDrawable_RegisterFields(this);
    const auto add = [this](const char* name, void* field, const void* type) {
        RegisterSerializedField(this, name, field, type, 0);
    };
    add("Fixed", &m_isFixed, &g_boolFieldType);
    add("PopFlyMinHeight", &m_popFlyMinHeight, &g_floatFieldType);
    add("Scale", &m_scale, &g_floatFieldType);
    add("VisualSpinScale", &m_visualSpinScale, &g_floatFieldType);
    add("GamePace", &m_gamePace, &g_floatFieldType);
    add("GamePaceFactor", &m_gamePaceFactor, &g_floatFieldType);
    add("GamePaceNormalBias", &m_gamePaceNormalBias, &g_floatFieldType);
    add("GamePaceNetworkBias", &m_gamePaceNetworkBias, &g_floatFieldType);
    add("GamePaceStart", &m_gamePaceStart, &g_xmlType_Int);
    add("MinGamePaceDelta", &m_minGamePaceDelta, &g_floatFieldType);
    add("MaxGamePaceDelta", &m_maxGamePaceDelta, &g_floatFieldType);
    add("ServeTimeout", &m_serveTimeout, &g_floatFieldType);
    add("NetworkFastestBallTravelTime", &m_networkFastestBallTravelTime, &g_floatFieldType);
}

/**
 * gmBallNode::Load @ 0x82280D48 | size: 0x560
 *
 * Loads the model and the instance through the base class, corrects what the
 * file cannot say about a ball, limits the settings, creates the effects and
 * publishes the pace of the game in the match settings.
 */
void gmBallNode::Load() {
    atFactory_GetFactory(g_assetManager, "$/props");
    m_matrix[3].x = 0.0f;
    m_matrix[3].y = 4.0f;  // @ 0x825C90BC
    m_matrix[3].z = 0.0f;
    lvlTableTop_vfn_23(this);
    --g_assetManager[0x600 / 4];

    void* const instance  = GuestPtr<void>(m_pInstance);
    void* const archetype = ReadGuestPtr<void>(instance, 0x04);
    FieldAt<int32_t>(archetype, 0x10) = 2;
    FieldAt<int32_t>(archetype, 0x14) = -1;
    const float mass   = CallVirtual<float>(archetype, 7);
    const float radius = FieldAt<float>(ReadGuestPtr<void>(archetype, 0x0C), 0x08);
    const float moment = mass * radius * radius * kSphereInertia;
    alignas(16) const float inertia[3] = { moment, moment, moment };
    CallVirtual<void, const float*>(archetype, 14, inertia);

    // The original does not test for null here.
    ActiveCollider(ReadGuestPtr<void>(g_phSimulatorPtr, 0x04), GuestPtr<pongBallInstance>(m_pInstance)->m_levelIndex)
        ->m_maxAngularSpeed = kMaxAngularSpeed;

    *GuestPtr<uint32_t>(g_gameBallStatePtr) = m_pInstance;
    m_isLoaded = 1;
    m_scale    = ClampToRange(m_scale, 0.1f, 10.0f);
    SetScale(m_scale);
    m_popFlyMinHeight = ClampToRange(m_popFlyMinHeight, 0.0f, 10.0f);

    for (uint32_t& trail : m_pTrails) {
        void* memory = cmOperatorCtor_Allocate(kTrailSize);
        trail = AddressOf(memory != nullptr ? fxBallTrail_Construct(memory) : nullptr);
        CallVirtual(GuestPtr<void>(trail), 3, 0, 0, g_unk82630710);
    }

    auto* shadow = static_cast<Renderable*>(cmOperatorCtor_Allocate(sizeof(Renderable)));
    if (shadow != nullptr)
        shadow->Construct(0x82057188);
    m_pShadow = AddressOf(shadow);

    void* spin = cmOperatorCtor_Allocate(0x1A0);
    if (spin != nullptr) {  // constructor of fxBallSpin, then of fxBallSpinTex
        static_cast<Renderable*>(spin)->Construct(0x8206B3B0);
        FieldAt<uint32_t>(spin, 0x10) = 0x8206B3D0;
        FieldAt<uint8_t>(spin, 0x18)  = 1;
        FieldAt<uint8_t>(spin, 0x19)  = 1;
        FieldAt<float>(spin, 0x1C)    = 1.0f;
        FieldAt<float>(spin, 0x20)    = 1.0f;
        FieldAt<float>(spin, 0x24)    = 1.0f;
        for (uint32_t offset = 0xB0; offset <= 0x100; offset += 0x10)
            FieldAt<vec3>(spin, offset) = {};
        FieldAt<uint32_t>(spin, 0x00) = 0x820572A8;
        FieldAt<uint32_t>(spin, 0x10) = 0x820572CC;
    }
    m_pSpinEffect = AddressOf(spin);
    CallVirtual(spin, 2);
    const int32_t look = FieldAt<int32_t>(g_ballSpinLooks, 0x2C);
    CallVirtual(GuestPtr<void>(m_pSpinEffect), 4,
                FieldAt<uint32_t>(static_cast<uint8_t*>(g_ballSpinLooks) + look * 12, 0x08));

    auto* splash = static_cast<BallSplash*>(cmOperatorCtor_Allocate(sizeof(BallSplash)));
    if (splash != nullptr) {
        splash->m_pVtable = 0x82057198;
        splash->m_renderable.Construct(0x820571A8);
        splash = splash->Reset();
    }
    m_pSplash = AddressOf(splash);
    splash    = splash->Reset();
    AddMessageSink(splash, 1);
    for (BallSplash::Drop& drop : splash->m_drops)
        drop.m_unk00 = 0;
    AddMessageSink(&m_pVtableC, 35);

    g_activeBallNodePtr = AddressOf(this);
    FieldAt<uint32_t>(ReadGuestPtr<void>(g_phShadowState, 0x08), 0x460) = AddressOf(this);
    FieldAt<int32_t>(GuestPtr<void>(m_pDrawable), 0x0C) = 2;

    FieldAt<float>(g_pGameData, 0x9C)    = m_gamePace;
    FieldAt<float>(g_pGameData, 0xA0)    = m_gamePace;
    FieldAt<float>(g_pGameData, 0x104)   = m_gamePaceFactor;
    FieldAt<float>(g_pGameData, 0x108)   = m_gamePaceNormalBias;
    FieldAt<float>(g_pGameData, 0x10C)   = m_gamePaceNetworkBias;
    FieldAt<int32_t>(g_pGameData, 0x110) = m_gamePaceStart;
    FieldAt<float>(g_pGameData, 0x114)   = m_minGamePaceDelta;
    FieldAt<float>(g_pGameData, 0x118)   = m_maxGamePaceDelta;
    FieldAt<float>(g_pGameData, 0x11C)   = m_networkFastestBallTravelTime;
    m_ballColorVar = grcEffect::LookupGlobalVar("Ball_Color", true);
}

/**
 * gmBallNode::Unload @ 0x82281368 | size: 0xA0
 *
 * Clears the pointer to the ball object, frees what the node owns and clears
 * the pointer to the active node. The fields keep their old values.
 */
void gmBallNode::Unload() {
    *GuestPtr<uint32_t>(g_gameBallStatePtr) = 0;
    for (uint32_t trail : m_pTrails)
        rage_free(GuestPtr<void>(trail));
    rage_free(GuestPtr<void>(m_pShadow));

    if (m_pSpinEffect != 0)
        CallVirtual(GuestPtr<void>(m_pSpinEffect + 0x10), 0, 1);
    if (m_pSplash != 0)
        CallVirtual(GuestPtr<void>(m_pSplash), 0, 1);
    g_activeBallNodePtr = 0;
}

/** Written out at both places in the original. */
void gmBallNode::ResetEffects() {
    for (uint32_t trail : m_pTrails)
        if (trail != 0)
            CallVirtual(GuestPtr<void>(trail), 2);
    if (m_pSpinEffect != 0)
        CallVirtual(GuestPtr<void>(m_pSpinEffect), 3);
    if (m_pSplash != 0)
        GuestPtr<BallSplash>(m_pSplash)->Reset();
}

/** gmBallNode::Reset @ 0x82281408 | size: 0x228 */
void gmBallNode::Reset() {
    CallVirtual<void, const vec3*>(this, 32, m_matrix);
    ResetEffects();
    CallVirtual(this, 35, 0);

    auto* const instance = GuestPtr<pongBallInstance>(m_pInstance);
    if (LevelState(Level(), instance->m_levelIndex) == PH_STATE_ACTIVE)
        game_4B60(g_phSimulatorPtr, instance->m_levelIndex);
    FieldAt<uint32_t>(GuestPtr<void>(instance->m_pArchetype), 0x14) = 0;
    instance->m_bAllowActivation = 1;
    if (instance->m_pAudio != 0)
        GuestPtr<pongBallAudio>(instance->m_pAudio)->m_contactFrame = 0;
    game_3860(g_pBallPredictManager, 1, "gmBallNode::Reset");

    m_fadeEnd      = 1.0f;
    m_fadeStart    = 1.0f;
    m_fadeValue    = 1.0f;
    m_fadeDuration = 0.0f;
    m_fadeTime     = -1.0f;  // @ 0x825C5938

    void* const level = pg_C2A0_g(g_pLevelDataManager, FieldAt<int32_t>(g_pGameData, 0x28));
    grcEffect::SetGlobalVar(m_ballColorVar, FieldAt<FXLConstant>(level, 0x1710));

    const bool isBigBall = io_23E0() && lbl_825C5EC8[0x30];
    GuestPtr<gmBallNode>(g_activeBallNodePtr)->SetScale(isBigBall ? 5.0f : 1.0f);  // @ 0x8202C504
}

/**
 * gmBallNode::Update @ 0x82281630 | size: 0x5DC
 *
 * During a replay the ball is only placed. Otherwise: keeps the matrix and the
 * velocity, feeds the trails and moves the sounds, the effects and the fade.
 */
void gmBallNode::Update() {
    FieldAt<uint8_t>(g_pShadowMap, g_phFrameIndex + 0x440) = CallVirtual<uint8_t>(this, 34);
    if (IsReplayPlaying()) {
        PlaceFromReplay();
        rage_3E10(g_pBallPredictManager);
        return;
    }

    auto* instance = GuestPtr<pongBallInstance>(m_pInstance);
    const float perSecond = 1.0f / g_cm_frameTime;
    const vec3& now  = instance->m_position;
    const vec3& last = m_lastMatrix[3];
    m_velocity = { (now.x - last.x) * perSecond, (now.y - last.y) * perSecond,
                   (now.z - last.z) * perSecond, (now._pad - last._pad) * perSecond };
    for (int row = 0; row < 3; ++row)
        m_lastMatrix[row] = instance->m_matrix[row];
    m_lastMatrix[3] = instance->m_position;

    if (ActiveCollider(ReadGuestPtr<void>(g_phSimulatorPtr, 0x04), instance->m_levelIndex) != nullptr
        && m_resetWhenActive)
        ResetEffects();

    auto* const ball = static_cast<pongBallInstance*>(
        rlEvent_Init(BallInstance(), 0, lbl_825D2CB8, lbl_825D2CD4, 0));
    if (FieldAt<int32_t>(ReadGuestPtr<void>(g_pBallPredictManager, 0x14), 0x25A8) > 0) {
        const vec3 before = GuestPtr<pongBallInstance>(m_pInstance)->m_position;
        BallPath_UpdateBall();
        const vec3 after = GuestPtr<pongBallInstance>(m_pInstance)->m_position;

        // A matrix that looks along the way of this frame.
        static const phMat44 kIdentity = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f },
                                             { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f } } };
        alignas(16) phMat44 way = ball != nullptr ? *AsMatrix(ball->m_matrix) : kIdentity;
        const vec3 forward = NormalizeOrZero(
            { after.x - before.x, after.y - before.y, after.z - before.z, 0.0f });
        const vec3 side = NormalizeOrZero(Cross({ 0.0f, 1.0f, 0.0f, 0.0f }, forward));
        const vec3 down = NormalizeOrZero(Cross(side, forward));
        way.row[0] = { side.x, side.y, side.z, 0.0f };
        way.row[1] = { down.x, down.y, down.z, 0.0f };
        way.row[2] = { forward.x, forward.y, forward.z, 0.0f };

        if (m_pTrails[0] != 0) {
            alignas(16) phVec4 left  = {};
            alignas(16) phVec4 right = {};
            phMat44_TransformPoint(&way, &left);
            phMat44_TransformPoint(&way, &right);
            alignas(16) const phVec4 zero = {};
            CallVirtual<void, const phVec4*, const phVec4*>(GuestPtr<void>(m_pTrails[0]), 4, &left, &zero);
        }
        if (m_pTrails[1] != 0) {
            alignas(16) phVec4 left  = { kBallRadius, 0.0f, 0.0f, 0.0f };
            alignas(16) phVec4 right = { -0.02f, 0.0f, 0.0f, 0.0f };  // @ 0x8207A320
            phMat44_TransformPoint(&way, &left);
            phMat44_TransformPoint(&way, &right);
            CallVirtual<void, const phVec4*, const phVec4*>(GuestPtr<void>(m_pTrails[1]), 4, &left, &right);
        }
    } else {
        CallVirtual<void, const vec3*>(ball, 3, ball->m_matrix);
        for (uint32_t trail : m_pTrails)
            if (trail != 0)
                CallVirtual(GuestPtr<void>(trail), 2);
    }

    if (m_pSpinEffect != 0)
        CallVirtual(GuestPtr<void>(m_pSpinEffect), 5);
    if (m_pSplash != 0)
        GuestPtr<BallSplash>(m_pSplash)->Update();

    const pongBallInstance* const sounding = BallInstance();
    if (sounding->m_pAudio != 0) {
        auto* const audio = GuestPtr<pongBallAudio>(sounding->m_pAudio);
        if (audio->m_unk338)
            SetSoundPosition(audio->m_rollSound, sounding->m_position);
        if (g_ballSoundOffsetEnabled) {
            alignas(16) vec3 position = sounding->m_position;
            position.x += audio->m_spinOffset;
            SetSoundPosition(audio->m_spinSound, position);
        } else {
            SetSoundPosition(audio->m_spinSound, sounding->m_position);
        }
    }

    if (m_fadeTime >= 0.0f) {
        m_fadeTime += g_cm_frameTime;
        if (m_fadeTime > m_fadeDuration) {
            m_fadeValue = m_fadeEnd;
            m_fadeTime  = -1.0f;  // @ 0x825C5938
        } else {
            m_fadeValue = (m_fadeEnd - m_fadeStart) / m_fadeDuration * m_fadeTime + m_fadeStart;
        }
    }
    rage_3E10(g_pBallPredictManager);
}

/** gmBallNode::Draw @ 0x82281C10 | size: 0xE8 */
void gmBallNode::Draw() {
    void* const drawable = GuestPtr<void>(m_pDrawable);
    if (FieldAt<uint32_t>(drawable, 0x60) != 0)
        CallVirtual(drawable, 1);
    if (m_pTrails[0] != 0)
        CallVirtual(GuestPtr<void>(m_pTrails[0]), 1);
    if (m_pShadow != 0) {
        auto* const shadow = GuestPtr<Renderable>(m_pShadow);
        shadow->m_sortKey = 100.0f;
        AddToDrawBucket(shadow);
    }
    if (m_pSpinEffect != 0)
        CallVirtual(GuestPtr<void>(m_pSpinEffect), 1);
    if (m_pSplash != 0) {
        Renderable* const splash = &GuestPtr<BallSplash>(m_pSplash)->m_renderable;
        splash->m_sortKey = 300.0f;
        AddToDrawBucket(splash);
    }
}

/**
 * gmBallNode::HandleMessage @ 0x82281D10 | size: 0x300
 *
 * Slot 1 of the vtable at +0x80.
 */
void gmBallNode::HandleMessage(void* baseC, const uint16_t* message) {
    auto* const node = reinterpret_cast<gmBallNode*>(static_cast<uint8_t*>(baseC) - 0x80);
    switch (*message) {
    case 0x23:
    case 0x2803:
    case 0x2802:
    case 0x86B:
        CallVirtual(node, 35, 1);
        break;
    case 0x24:
    case 0x2801:
        CallVirtual(node, 35, 0);
        break;
    case 0x81E:
    case 0x81F:
        node->m_resetWhenActive = 1;
        break;
    case 0x821:
        node->m_resetWhenActive = 0;
        break;
    case 0x29: {  // fade to a value in a time
        float value, duration;
        Message_ReadArguments(reinterpret_cast<const pongMessage*>(message), "ff", &value, &duration);
        node->m_fadeStart = node->m_fadeValue;
        node->m_fadeEnd   = value;
        if (duration <= 0.0f) {
            node->m_fadeValue = value;
            node->m_fadeTime  = -1.0f;  // @ 0x825C5938
        } else {
            node->m_fadeDuration = duration;
            node->m_fadeTime     = 0.0f;
        }
        break;
    }
    case 0x810:
        CallVirtual(node, 25);
        break;
    case 1:
        ++FieldAt<int32_t>(g_pBallPredictManager, 0x2C);
        break;
    case 2:
        ++FieldAt<int32_t>(g_pBallPredictManager, 0x30);
        break;
    default:
        break;
    }
}

/** The base class of gmBallNode, a scene node that is also a renderable. @ 0x8223FA58 | size: 0xC0 (was ph_ctor_FA58) */
void gmBallNode_ConstructBase(gmBallNode* node) {
    FieldAt<uint32_t>(node, 0x04) = 0;
    FieldAt<uint32_t>(node, 0x08) = 0;
    FieldAt<uint32_t>(node, 0x0C) = 0;
    FieldAt<uint32_t>(node, 0x50) = 0;
    FieldAt<uint32_t>(node, 0x54) = 0;
    SetIdentity(node->m_matrix);
    FieldAt<float>(node, 0x64)    = 0.0f;
    FieldAt<uint32_t>(node, 0x68) = 0;
    FieldAt<int32_t>(node, 0x6C)  = -1;
    node->m_pVtable  = 0x8204F35C;
    node->m_pVtableB = 0x8204F408;
    node->m_isFixed  = 0;
    FieldAt<uint8_t>(node, 0x71)  = 1;
    FieldAt<uint8_t>(node, 0x72)  = 0;
    node->m_pInstance = 0;
    FieldAt<uint32_t>(node, 0x78) = 0;
    node->m_pDrawable = 0;
}

/** gmBallNode::gmBallNode @ 0x822809B8 | size: 0x160 (was ph_09B8) */
gmBallNode* gmBallNode::Construct() {
    gmBallNode_ConstructBase(this);
    m_popFlyMinHeight = 1.0f;
    m_scale           = 1.0f;
    m_isLoaded        = 1;
    m_resetWhenActive = 1;
    m_visualSpinScale = 1.0f;
    m_pVtable         = 0x820571DC;
    m_pVtableB        = 0x82057288;
    m_pVtableC        = 0x82057298;
    m_pTrails[0]      = 0;
    m_pTrails[1]      = 0;
    m_pShadow         = 0;
    m_pSpinEffect     = 0;
    m_pSplash         = 0;
    m_fadeValue       = 1.0f;
    m_fadeStart       = 1.0f;
    m_fadeEnd         = 1.0f;
    m_fadeDuration    = 0.0f;
    m_fadeTime        = -1.0f;  // @ 0x825C5938
    _padE4[0]         = 0;
    _padE4[1]         = 0;
    _padE4[2]         = 0;
    m_gamePace            = 0.0f;
    m_gamePaceFactor      = 2.0f;
    m_gamePaceNormalBias  = -0.6f;
    m_gamePaceNetworkBias = -0.6f;
    m_ballColorVar        = 0;
    m_gamePaceStart       = 5;
    m_minGamePaceDelta    = 0.0f;
    m_maxGamePaceDelta    = 0.1f;
    m_serveTimeout        = 10.0f;                // @ 0x825C8A50
    m_networkFastestBallTravelTime = 0.2f;        // @ 0x825C8084
    SetIdentity(m_lastMatrix);
    m_velocity = {};
    return this;
}

/** gmBallNode::CreateInstance @ 0x82282430 | size: 0x68 */
pongBallInstance* gmBallNode::CreateInstance() {
    void* memory = cmOperatorCtor_Allocate(sizeof(pongBallInstance));
    return memory != nullptr ? cmOperatorCtor_F870_w(memory) : nullptr;
}

/** gmBallNode::SetTrails @ 0x82282010 | size: 0x100 */
void gmBallNode::SetTrails(int32_t color) {
    const int32_t look = io_23E0() && lbl_825C5EC8[0x48] ? 2 : 0;
    for (const uint32_t& trail : m_pTrails) {
        if (trail == 0)
            continue;
        CallVirtual(GuestPtr<void>(trail), 3, look, color, g_unk82630710);
        CallVirtual(GuestPtr<void>(trail), 2);
    }
}

/** gmBallNode::PlaceFromReplay @ 0x82282110 | size: 0x130 */
void gmBallNode::PlaceFromReplay() {
    void* const replay = GuestPtr<void>(g_pReplayMgr);
    alignas(16) vec3 matrix[4];
    const vec3* const old = GuestPtr<pongBallInstance>(m_pInstance)->m_matrix;
    for (int row = 0; row < 3; ++row)
        matrix[row] = old[row];
    matrix[3] = FieldAt<vec3>(replay, 0xE900);
    SpinMatrix(FieldAt<float>(replay, 0x68CE4) - FieldAt<float>(replay, 0x68CE8),
               &FieldAt<vec3>(replay, 0xE910), matrix);

    auto* const instance = GuestPtr<pongBallInstance>(m_pInstance);
    CallVirtual<void, const vec3*>(instance, 3, instance->m_matrix);
    vec3* const rows = GuestPtr<pongBallInstance>(m_pInstance)->m_matrix;
    for (int row = 0; row < 4; ++row)
        rows[row] = matrix[row];
    CallVirtual<void, uint32_t>(Level(), 11, GuestPtr<pongBallInstance>(m_pInstance)->m_levelIndex);
}

/** gmBallNode::SpinMatrix @ 0x82282240 | size: 0xD4 */
void gmBallNode::SpinMatrix(float time, const vec3* angularVelocity, vec3* matrix) {
    const float scale = m_visualSpinScale * time;
    const vec3  turn  = { angularVelocity->x * scale, angularVelocity->y * scale,
                          angularVelocity->z * scale, angularVelocity->_pad * scale };
    const float squared = turn.x * turn.x + turn.y * turn.y + turn.z * turn.z;
    if (!(squared > 1.1754944e-38f))
        return;
    const float angle   = sqrtf(squared);
    const float inverse = 1.0f / angle;
    alignas(16) const vec3 axis = { turn.x * inverse, turn.y * inverse, turn.z * inverse, turn._pad * inverse };
    alignas(16) phMat44 rotation;
    Matrix_FromUnitAxisAngle(&rotation, &axis.x, angle);
    Matrix_MultiplyColumns(AsMatrix(matrix), &rotation);
    Matrix_Orthonormalize(&matrix->x);
}

/** gmBallNode::SetScale @ 0x82282318 | size: 0xC8 */
void gmBallNode::SetScale(float scale) {
    FieldAt<vec3>(GuestPtr<void>(m_pDrawable), 0x70) = { scale, scale, scale, scale };

    void* const archetype = ReadGuestPtr<void>(GuestPtr<void>(m_pInstance), 0x04);
    void* const sphere    = rlEvent_Init(ReadGuestPtr<void>(archetype, 0x0C), 0, lbl_825D2C78,
                                         g_type_phBoundSphere, 0);
    if (sphere != nullptr) {
        const float radius = scale * kBallRadius;
        FieldAt<float>(sphere, 0x08) = radius;
        FieldAt<vec3>(sphere, 0x70)  = { radius, radius, radius, radius };
        CallVirtual(sphere, 37);
    }
    if (m_isLoaded)
        m_scale = scale;
}
