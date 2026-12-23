/**
 * pong_ball_node.cpp — The ball's scene node
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ball_spin.hpp"
#include "ball_splash.hpp"
#include "pong_ball_internal.hpp"

#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"
#include "game/misc/cm_factory_support.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/fx_ball_trail_shader.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/grc_effect.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_field_access.hpp"
#include "physics/ph_world.hpp"
#include "rage/audio/aud_control.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/camera/replay_data.hpp"

#include <algorithm>
#include <cmath>

using namespace pongGuest;

extern uint32_t g_activeBallNodePtr;           // @ 0x82606570
extern uint32_t g_assetManager[];              // @ 0x825D0080  the depth of its folder stack is at +0x600
extern void*    g_phShadowState;               // @ 0x826063C8
extern void*    g_pDrawBucketManager;          // @ 0x826064F4
extern uint32_t g_phFrameIndex;                // @ 0x826065DC  the frame that is being filled
extern void*    g_pLevelDataManager;           // @ 0x8271A310
extern int32_t  g_gameLogicType;               // @ 0x825C9A2C  1 in training, 2 for a spectator
extern uint8_t  g_phBoundTypeDescriptor[];     // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t  lbl_825D2CB8[];                // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t  lbl_825D2CD4[];                // @ 0x825D2CD4  type descriptor of pongBallInstance
extern uint8_t  g_type_phBoundSphere[];        // @ 0x825DE100  type descriptor of rage::phBoundSphere
extern "C" void* g_pShadowMap;                // @ 0x825EB2FC  the ball's visibility of two frames is at +0x440

extern uint8_t  lbl_825C5EC8[];                // @ 0x825C5EC8  options; [0x30] big ball, [0x48] other look of the trails

uint8_t g_ballSoundOffsetEnabled = 0;          // @ 0x8260656D  move the second sound of the ball along X

extern "C" void rage_free(void* memory);           // @ 0x820C00C0
extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key);              // @ 0x821DC2A0  data of the level
struct fiAssetManager;
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);   // @ 0x822E2E60
extern void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                              int isReference);                                           // @ 0x82430978  __RTDynamicCast
extern void game_3860(void* gameState, int unused, const char* caller);              // @ 0x821D3860  clears the ball prediction
struct pongDrawBucketManager;
extern void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);  // @ 0x822278D8
extern void phMat44_TransformPoint(const phMat44* matrix, phVec4* point);            // @ 0x820D2038
extern void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8
extern void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);           // @ 0x820C3BC8
extern void Matrix_Orthonormalize(float* matrix);  // @ 0x820C9220

namespace rage {
void* phInst_Construct(void* object);                                                // @ 0x822C8F70
}

namespace {

constexpr float    kBallRadius         = 0.02f;        // @ 0x825C8138
constexpr float    kMaxAngularSpeed    = 125.66371f;   // @ 0x8207A31C  20 turns in a second
constexpr float    kSphereInertia      = 0.6666667f;   // @ 0x825D4164  of a hollow sphere: 2/3 m r^2

const vec3* AsVector(const phVec4* vector) {
    return reinterpret_cast<const vec3*>(vector);
}

phMat44* AsMatrix(vec3* rows) {
    return reinterpret_cast<phMat44*>(rows);
}

void* Level() {
    return GuestPtr<void>(g_pPhLevel);
}

pongBallInstance* BallInstance() {
    return ReadGuestPtr<pongBallInstance>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

bool IsReplayPlaying() {
    return GuestPtr<gdReplayMgr>(g_pReplayMgr)->m_state == gdReplayMgr::kPlaying;
}

vec3 Cross(const vec3& a, const vec3& b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f };
}

void SetSoundPosition(uint8_t* control, const vec3& position) {
    reinterpret_cast<rage::audControl3d*>(control)->SetPosition(reinterpret_cast<const rage::audVector&>(position));
}

void AddToDrawBucket(pongRenderable* renderable) {
    pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable,
                            FieldAt<uint32_t>(g_pDrawBucketManager, 0x5C));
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

/** IsOfflineMatch @ 0x822823E0 | size: 0x50 (was io_23E0). Not in training either. */
bool IsOfflineMatch() {
    return !g_pGameData->IsOnlineMatch() && g_gameLogicType == 0;
}

/**
 * gmBallNode::~gmBallNode @ 0x82280B18 | size: 0x80
 *
 * Has only the bases to destroy. The entry of the message sink is 0x82282498.
 */
gmBallNode::~gmBallNode() = default;

/** gmBallNode::Draw @ 0x82281CF8 | size: 0x14. The object draws itself, slot 0. */
void gmBallNode::Draw(int bucket) {
    CallVirtual(GuestPtr<void>(m_pObject), 0, static_cast<uint32_t>(bucket));
}

/** The same function as GetTypeName in the original. */
const char* gmBallNode::GetName() const {
    return GetTypeName();
}

/** gmBallNode::GetTypeName @ 0x82280940 | size: 0xC */
const char* gmBallNode::GetTypeName() const {
    return "gmBallNode";  // @ 0x820570A0
}

/**
 * gmBallNode::IsType @ 0x822808E8 | size: 0x58
 *
 * A type id is the address of a variable that holds it.
 */
bool gmBallNode::IsType(uint32_t typeId) const {
    switch (typeId) {
    case 0x825C4954:
    case TYPE_SG_PHYSICAL_OBJECT:
    case TYPE_SG_RM_DRAWABLE:
    case TYPE_SG_NODE:
        return true;
    default:
        return false;
    }
}

/** gmBallNode::RegisterFields @ 0x82280B98 | size: 0x1B0 */
void gmBallNode::RegisterFields() {
    sgPhysicalObject::RegisterFields();
    const auto add = [this](const char* name, void* field, const void* type) {
        RegisterSerializedField(this, name, field, type, 0);
    };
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
 * gmBallNode::Initialize @ 0x82280D48 | size: 0x560
 *
 * Loads the model and the instance through the base class, corrects what the
 * file cannot say about a ball, limits the settings, creates the effects and
 * publishes the pace of the game in the match settings.
 */
void gmBallNode::Initialize() {
    fiAssetManager_PushFolder(reinterpret_cast<fiAssetManager*>(g_assetManager), "$/props");
    m_matrix.row[3].x = 0.0f;
    m_matrix.row[3].y = 4.0f;  // @ 0x825C90BC
    m_matrix.row[3].z = 0.0f;
    sgPhysicalObject::Initialize();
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
        trail = AddressOf(new fxBallTrail);
        GuestPtr<fxTrail>(trail)->SetLook(fxTrailDataMgr::kBallNormal, 0, &g_ballTrailShader);
    }

    m_pShadow = AddressOf(new fxBallShadow);

    fxBallSpin* const spin = new fxBallSpinTex;
    m_pSpinEffect = AddressOf(spin);
    spin->Init();
    GuestPtr<fxBallSpin>(m_pSpinEffect)->SetData(g_ballSpinLooks->m_looks[g_ballSpinLooks->m_currentLook].m_pTexture);

    fxBallSplash2D* const splash = new fxBallSplash2D;
    m_pSplash = AddressOf(splash);
    splash->Reset();
    RegisterMessageSink(splash, 1);
    for (auto& marks : splash->m_frameMarks) {
        for (fxBallSplash2D::Mark& mark : marks)
            mark.m_isActive = 0;
    }
    RegisterMessageSink(this, 35);

    g_activeBallNodePtr = AddressOf(this);
    FieldAt<uint32_t>(ReadGuestPtr<void>(g_phShadowState, 0x08), 0x460) = AddressOf(this);
    FieldAt<int32_t>(GuestPtr<void>(m_pObject), 0x0C) = 2;

    g_pGameData->m_gamePace[0]    = m_gamePace;
    g_pGameData->m_gamePace[1]    = m_gamePace;
    g_pGameData->m_gamePaceFactor   = m_gamePaceFactor;
    g_pGameData->m_gamePaceNormalBias   = m_gamePaceNormalBias;
    g_pGameData->m_gamePaceNetworkBias   = m_gamePaceNetworkBias;
    g_pGameData->m_gamePaceStart = m_gamePaceStart;
    g_pGameData->m_minGamePaceDelta   = m_minGamePaceDelta;
    g_pGameData->m_maxGamePaceDelta   = m_maxGamePaceDelta;
    g_pGameData->m_fastestBallTravelTime   = m_networkFastestBallTravelTime;
    m_ballColorVar = grcEffect::LookupGlobalVar("Ball_Color", true);
}

/**
 * gmBallNode::Terminate @ 0x82281368 | size: 0xA0
 *
 * Clears the pointer to the ball object, frees what the node owns and clears
 * the pointer to the active node. The fields keep their old values.
 */
void gmBallNode::Terminate() {
    *GuestPtr<uint32_t>(g_gameBallStatePtr) = 0;
    for (uint32_t trail : m_pTrails)
        rage_free(GuestPtr<void>(trail));
    rage_free(GuestPtr<void>(m_pShadow));

    delete static_cast<pongMessageSink*>(GuestPtr<fxBallSpin>(m_pSpinEffect));
    delete static_cast<pongMessageSink*>(GuestPtr<fxBallSplash2D>(m_pSplash));
    g_activeBallNodePtr = 0;
}

/** Written out at both places in the original. */
void gmBallNode::ResetEffects() {
    for (uint32_t trail : m_pTrails)
        if (trail != 0)
            GuestPtr<fxTrail>(trail)->Reset();
    if (m_pSpinEffect != 0)
        GuestPtr<fxBallSpin>(m_pSpinEffect)->Reset();
    if (m_pSplash != 0)
        GuestPtr<fxBallSplash2D>(m_pSplash)->Reset();
}

/** gmBallNode::Reset @ 0x82281408 | size: 0x228 */
void gmBallNode::Reset() {
    SetMatrix(m_matrix);
    ResetEffects();
    SetVisible(false);

    auto* const instance = GuestPtr<pongBallInstance>(m_pInstance);
    if (LevelState(Level(), instance->m_levelIndex) == PH_STATE_ACTIVE)
        static_cast<rage::phSimulator*>(g_phSimulatorPtr)->Deactivate(instance->m_levelIndex);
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

    void* const level = xmlNodeStruct_GetChild(g_pLevelDataManager, g_pGameData->m_level);
    grcEffect::SetGlobalVar(m_ballColorVar, FieldAt<FXLConstant>(level, 0x1710));

    const bool isBigBall = IsOfflineMatch() && lbl_825C5EC8[0x30];
    GuestPtr<gmBallNode>(g_activeBallNodePtr)->SetScale(isBigBall ? 5.0f : 1.0f);  // @ 0x8202C504
}

/**
 * gmBallNode::Update @ 0x82281630 | size: 0x5DC
 *
 * During a replay the ball is only placed. Otherwise: keeps the matrix and the
 * velocity, feeds the trails and moves the sounds, the effects and the fade.
 */
void gmBallNode::Update() {
    FieldAt<uint8_t>(g_pShadowMap, g_phFrameIndex + 0x440) = IsVisible();
    if (IsReplayPlaying()) {
        PlaceFromReplay();
        BallPath_CopyForFrame(static_cast<pongLerpCorrection*>(g_pBallPredictManager));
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
        rage_DynamicCast(BallInstance(), 0, lbl_825D2CB8, lbl_825D2CD4, 0));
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
            GuestPtr<fxTrail>(m_pTrails[0])->AddPosition(AsVector(&left), AsVector(&zero));
        }
        if (m_pTrails[1] != 0) {
            alignas(16) phVec4 left  = { kBallRadius, 0.0f, 0.0f, 0.0f };
            alignas(16) phVec4 right = { -0.02f, 0.0f, 0.0f, 0.0f };  // @ 0x8207A320
            phMat44_TransformPoint(&way, &left);
            phMat44_TransformPoint(&way, &right);
            GuestPtr<fxTrail>(m_pTrails[1])->AddPosition(AsVector(&left), AsVector(&right));
        }
    } else {
        CallVirtual<void, const vec3*>(ball, 3, ball->m_matrix);
        for (uint32_t trail : m_pTrails)
            if (trail != 0)
                GuestPtr<fxTrail>(trail)->Reset();
    }

    if (m_pSpinEffect != 0)
        GuestPtr<fxBallSpin>(m_pSpinEffect)->Update();
    if (m_pSplash != 0)
        GuestPtr<fxBallSplash2D>(m_pSplash)->Update();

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
    BallPath_CopyForFrame(static_cast<pongLerpCorrection*>(g_pBallPredictManager));
}

/** gmBallNode::Draw @ 0x82281C10 | size: 0xE8 */
void gmBallNode::Draw() {
    void* const drawable = GuestPtr<void>(m_pObject);
    if (FieldAt<uint32_t>(drawable, 0x60) != 0)
        CallVirtual(drawable, 1);
    if (m_pTrails[0] != 0)
        GuestPtr<fxTrail>(m_pTrails[0])->OnAdded();
    if (m_pShadow != 0) {
        auto* const shadow = GuestPtr<fxBallShadow>(m_pShadow);
        shadow->m_sortKey = 100.0f;
        AddToDrawBucket(shadow);
    }
    if (m_pSpinEffect != 0)
        GuestPtr<fxBallSpin>(m_pSpinEffect)->OnAdded();
    if (m_pSplash != 0) {
        pongRenderable* const splash = GuestPtr<fxBallSplash2D>(m_pSplash);
        splash->m_sortKey = 300.0f;
        AddToDrawBucket(splash);
    }
}

/** gmBallNode::OnMessage @ 0x82281D10 | size: 0x300 */
void gmBallNode::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case 0x23:
    case 0x2803:
    case 0x2802:
    case 0x86B:
        SetVisible(true);
        break;
    case 0x24:
    case 0x2801:
        SetVisible(false);
        break;
    case 0x81E:
    case 0x81F:
        m_resetWhenActive = 1;
        break;
    case 0x821:
        m_resetWhenActive = 0;
        break;
    case 0x29: {  // fade to a value in a time
        float value, duration;
        Message_ReadArguments(message, "ff", &value, &duration);
        m_fadeStart = m_fadeValue;
        m_fadeEnd   = value;
        if (duration <= 0.0f) {
            m_fadeValue = value;
            m_fadeTime  = -1.0f;  // @ 0x825C5938
        } else {
            m_fadeDuration = duration;
            m_fadeTime     = 0.0f;
        }
        break;
    }
    case 0x810:
        Reset();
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

/** gmBallNode::gmBallNode @ 0x822809B8 | size: 0x160 (was ph_09B8) */
gmBallNode::gmBallNode() {
    SetIdentity(m_lastMatrix);
}

/** pongBallInstance::pongBallInstance @ 0x8227F870 | size: 0x120 (was cmOperatorCtor_F870_w) */
pongBallInstance* pongBallInstance::Construct() {
    rage::phInst_Construct(this);
    m_pVtable        = 0x8205700C;
    m_pVtableB       = 0x82057094;
    m_bLogCollisions = 0;
    SetIdentity(m_lastMatrix);
    void* const memory = cmOperatorCtor_Allocate(sizeof(pongBallAudio));
    m_pAudio = memory != nullptr ? AddressOf(static_cast<pongBallAudio*>(memory)->Construct()) : 0;
    m_bAllowActivation = 1;
    RegisterMessageSink(reinterpret_cast<pongMessageSink*>(&m_pVtableB), 0xA3);
    return this;
}

/** gmBallNode::NewInstance @ 0x82282430 | size: 0x68 */
void* gmBallNode::NewInstance() {
    void* memory = cmOperatorCtor_Allocate(sizeof(pongBallInstance));
    return memory != nullptr ? static_cast<pongBallInstance*>(memory)->Construct() : nullptr;
}

/** gmBallNode::SetTrails @ 0x82282010 | size: 0x100 */
void gmBallNode::SetTrails(int32_t power) {
    const int32_t look = IsOfflineMatch() && lbl_825C5EC8[0x48] ? fxTrailDataMgr::kBallComet : fxTrailDataMgr::kBallNormal;
    for (const uint32_t& trail : m_pTrails) {
        if (trail == 0)
            continue;
        GuestPtr<fxTrail>(trail)->SetLook(look, power, &g_ballTrailShader);
        GuestPtr<fxTrail>(trail)->Reset();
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
    FieldAt<vec3>(GuestPtr<void>(m_pObject), 0x70) = { scale, scale, scale, scale };

    void* const archetype = ReadGuestPtr<void>(GuestPtr<void>(m_pInstance), 0x04);
    void* const sphere    = rage_DynamicCast(ReadGuestPtr<void>(archetype, 0x0C), 0, g_phBoundTypeDescriptor,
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
