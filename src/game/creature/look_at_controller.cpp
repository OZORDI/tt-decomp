/**
 * look_at_controller.cpp - pongLookAtController, what a creature looks at
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * During a rally that is the ball. Before it the creature looks at its
 * opponent, or, with a LookAtWanderer, at changing points around it.
 */

#include "creature_internal.hpp"
#include "creature_slots.hpp"
#include "look_at_driver.hpp"
#include "pong_creature.hpp"

#include "game/network/pong_net_message_data.hpp"
#include "rage/data/resource_map.hpp"

#include <cmath>
#include <new>

struct pongPlayerState;
int pongBlender_D738(pongPlayerState* blender);  // @ 0x820CD738  whether the creature walks

extern "C" int   SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);  // @ 0x8225E408
extern "C" float g_cm_frameTime;                 // @ 0x825CAEC0

extern void*       g_pPlayerMgr;                 // @ 0x82606430  MatchPlayerTable
extern uint32_t    g_gameBallStatePtr;           // @ 0x8271A2F4  guest address of a pointer to the ball
extern uint8_t     lbl_8261A3D0[];               // @ 0x8261A3D0  netPlayerHitRecord of each player
extern uint32_t    g_unk825CAEE0;                // @ 0x825CAEE0  number of the update
extern uint32_t    g_locomotionRngState[2];      // @ 0x825CA2B8  value, carry
extern const char* g_optionDebugHeadIk[4];       // @ 0x825C9FBC  [1] is the value
extern const char* g_optionDebugHeadXy[4];       // @ 0x825C9FD0

phVec4  g_lookAtPoint = {0.0f, 0.0f, 0.0f, 0.0f};  // @ 0x82606950  for LookAtWanderer::MODE_POINT
int32_t g_lookAtPointPlayer = 0;                   // @ 0x82606338  the player who would look at a point given now

namespace {

enum LookAtMessage {
    MESSAGE_SERVE_HIT          = 0x820,
    MESSAGE_UNK821             = 0x821,
    MESSAGE_UNK823             = 0x823,
    MESSAGE_POINT_LEFT         = 0x82D,  // the judge points to a side
    MESSAGE_POINT_RIGHT        = 0x82E,
    MESSAGE_UNK845             = 0x845,  // the players take their places for a serve
    MESSAGE_SWING_ANTICIPATION = 0x1009,
    MESSAGE_SWING_ENDED        = 0x100B,
    MESSAGE_SERVE_STANCE       = 0x101B,  // the server crouches
    MESSAGE_SERVE_STANCE_ENDED = 0x101C,
    MESSAGE_CALLOUT            = 0x180D,  // "fff": where it comes from
};

/** How long a wanderer stays in each mode: shortest and longest time in seconds. @ 0x825C9D08 */
constexpr float kDurations[LookAtWanderer::MODE_COUNT][2] = {
    {2.5f, 3.5f}, {0.75f, 1.5f}, {0.75f, 1.5f}, {0.75f, 1.5f}, {1.5f, 2.0f},
};

/** The next number of the generator. Expanded inline in the original. */
uint32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_locomotionRngState[0]) * 0x5CDCFAA7u + g_locomotionRngState[1];
    g_locomotionRngState[0] = static_cast<uint32_t>(product);
    g_locomotionRngState[1] = static_cast<uint32_t>(product >> 32);
    return g_locomotionRngState[0];
}

/** From 0 to 1, without 1. */
float NextRandomFraction() {
    return static_cast<float>(NextRandom() & 0x7FFFFF) * 1.1920929e-07f;  // @ 0x82079E68
}

const MatchPlayer* GetPlayer(uint32_t playerIndex) {
    return static_cast<const MatchPlayerTable*>(g_pPlayerMgr)->GetPlayer(playerIndex);
}

const phMat44& GetBallMatrix() {
    const uint32_t ball = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
    return *reinterpret_cast<const phMat44*>(static_cast<uintptr_t>(ball + 0x10));
}

const phMat44& GetHeadMatrix(const MatchPlayer* player) {
    const pongCreature* const creature = player->m_creature;
    return reinterpret_cast<const phMat44*>(creature->m_skeleton->m_boneMatrices)[creature->m_headBone->m_index];
}

bool IsForPlayer(const pongMessage* message, int32_t playerIndex) {
    return playerIndex == SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 0);
}

/**
 * Center of what a wanderer looks at.
 * @ 0x820D23A8 | size: 0x264
 */
void GetMainTarget(phMat44* out, int32_t mode, bool isBallTarget, int32_t playerIndex, bool isAllowed) {
    const MatchPlayer* const opponent = GetPlayer(playerIndex ^ 1);
    if (!isAllowed) {
        if (isBallTarget) {
            *out = GetBallMatrix();
            return;
        }
        if (opponent != nullptr) {
            *out = GetHeadMatrix(opponent);
            return;
        }
    }

    if (mode == LookAtWanderer::MODE_POINT) {
        *out = {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, g_lookAtPoint}};
    } else if (mode == LookAtWanderer::MODE_MAIN_TARGET && isBallTarget) {
        *out = GetBallMatrix();
    } else if (opponent != nullptr) {
        *out = GetHeadMatrix(opponent);
    } else {
        *out = {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.5f, 0.0f}}};
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// LookAtWanderer
// ---------------------------------------------------------------------------

void LookAtWanderer::ChooseDuration() {
    const float (&range)[2] = kDurations[m_mode];
    m_timeLeft = (range[1] - range[0]) * NextRandomFraction() + range[0];
}

void LookAtWanderer::Reset() {
    m_isActive = false;
    m_isAllowed = false;
    m_isCrouched = false;
    m_isBallTarget = false;
    m_position = {0.0f, 0.0f, 0.0f, 0.0f};
    m_mode = MODE_MAIN_TARGET;
    m_timeLeft = 0.0f;
}

/** LookAtWanderer::Start @ 0x820D2200 | size: 0xD4 */
void LookAtWanderer::Start(bool isCrouched) {
    m_isCrouched = isCrouched;
    m_isActive = true;
    m_isBallTarget = false;

    phMat44 center;
    GetMainTarget(&center, MODE_MAIN_TARGET, m_isBallTarget, m_playerIndex, m_isAllowed);
    m_position = center.row[3];
    m_mode = MODE_MAIN_TARGET;
    ChooseDuration();
}

/** LookAtWanderer::LookAtPoint @ 0x820D22D8 | size: 0xD0 */
void LookAtWanderer::LookAtPoint() {
    if (!m_isActive) {
        return;
    }
    phMat44 center;
    GetMainTarget(&center, MODE_POINT, m_isBallTarget, m_playerIndex, m_isAllowed);
    m_position = center.row[3];
    m_mode = MODE_POINT;
    ChooseDuration();
}

/** LookAtWanderer::Update @ 0x820D2610 | size: 0x120 (was game_2610) */
void LookAtWanderer::Update() {
    if (m_timeLeft > 0.0f) {
        m_timeLeft -= g_cm_frameTime;
        if (m_timeLeft <= 0.0f) {
            m_mode = ChoosePosition(&m_position, ChooseNextMode(m_mode));
            ChooseDuration();
        }
    }
    if (m_mode == MODE_MAIN_TARGET) {
        phMat44 center;
        GetMainTarget(&center, MODE_MAIN_TARGET, m_isBallTarget, m_playerIndex, m_isAllowed);
        m_position = center.row[3];
    }
}

/** LookAtWanderer::ChooseNextMode @ 0x820D2730 | size: 0xF8 */
int32_t LookAtWanderer::ChooseNextMode(int32_t mode) const {
    if (!m_isAllowed) {
        return MODE_MAIN_TARGET;
    }
    const float random = NextRandomFraction();
    switch (mode) {
    case MODE_MAIN_TARGET:
        if (m_isBallTarget) {
            return MODE_MAIN_TARGET;
        }
        return m_isCrouched ? MODE_NEAR : MODE_AROUND;
    case MODE_AROUND:
        return !m_isCrouched && random <= 0.333f ? MODE_AROUND_MORE : MODE_MAIN_TARGET;  // a variable @ 0x825C89E8
    default:
        return MODE_MAIN_TARGET;
    }
}

/** LookAtWanderer::ChoosePosition @ 0x820D2828 | size: 0xB4. Returns the mode. */
int32_t LookAtWanderer::ChoosePosition(phVec4* out, int32_t mode) const {
    phMat44 center;
    GetMainTarget(&center, mode, m_isBallTarget, m_playerIndex, m_isAllowed);
    switch (mode) {
    case MODE_MAIN_TARGET:
    case MODE_POINT:
        *out = center.row[3];
        break;
    case MODE_AROUND:
    case MODE_AROUND_MORE:
        ChoosePointAround(out, &center, 10.0f, 2.0f);
        break;
    case MODE_NEAR:
        ChoosePointAround(out, &center, 10.0f, 0.25f);
        break;
    }
    return mode;
}

/**
 * LookAtWanderer::ChoosePointAround @ 0x820D20B8 | size: 0x144
 *
 * A point on a rectangle in the xy plane of a matrix. The original does not
 * read the width, which is always 10.
 */
void LookAtWanderer::ChoosePointAround(phVec4* out, const phMat44* center, float /*width*/, float height) const {
    const float lowest = height * -0.5f;
    const float x = NextRandomFraction() * 10.0f - 5.0f;
    const float y = (height * 0.5f - lowest) * NextRandomFraction() + lowest;
    *out = phTransformPoint(*center, {x, y, 0.0f, 0.0f});
}

// ---------------------------------------------------------------------------
// LookAtReactions
// ---------------------------------------------------------------------------

/** LookAtReactions::Update @ 0x820D2AA0 | size: 0x2CC (was game_2AA0) */
void LookAtReactions::Update(pongLookAtController* controller) {
    if ((g_unk825CAEE0 & 1) == 0) {
        g_lookAtPointPlayer = static_cast<int32_t>(NextRandom() & 0x7FFFFFFF) % 2;
    }

    const MatchPlayer* const player = GetPlayer(m_playerIndex);
    const bool isWalking =
        player != nullptr && player->m_creature != nullptr &&
        (pongBlender_D738(static_cast<pongPlayerState*>(player->m_creature->m_animBlock)) & 0xFF) != 0;

    switch (m_mode) {
    case MODE_OPPONENT:
        if (controller->m_wanderer == nullptr) {
            if (const MatchPlayer* const opponent = GetPlayer(m_playerIndex ^ 1)) {
                controller->m_target.m_position = GetHeadMatrix(opponent).row[3];
                controller->m_target.m_isNew = true;
            }
        }
        if (isWalking || (m_isServing && m_isCrouched)) {
            controller->m_driver->FadeOut();
            m_mode = MODE_FADED_OUT;
        }
        break;

    case MODE_FADED_OUT:
        if (!isWalking && !(m_isServing && m_isCrouched)) {
            controller->m_driver->FadeIn();
            m_mode = MODE_OPPONENT;
        }
        break;

    case MODE_BALL:
        if (player != nullptr) {
            // The head stops when the ball passes it.
            const phVec4 ball = GetBallMatrix().row[3];
            const phVec4 head = GetHeadMatrix(player).row[3];
            const bool isOnThisSide = ball.z * head.z > 0.0f;
            const bool isBehind = std::fabs(ball.z) > std::fabs(head.z);
            if (!m_isServing && isOnThisSide && isBehind) {
                g_lookAtSpeedScale = 0.0f;
            } else {
                controller->m_target.m_position = ball;
            }
        }
        break;
    }
}

/** LookAtReactions::OnMessage @ 0x820D2D70 | size: 0x624 (was ref_fi_2D70) */
void LookAtReactions::OnMessage(pongLookAtController* controller, const pongMessage* message) {
    pongLookAtDriver* const driver = controller->m_driver;
    LookAtWanderer* const wanderer = controller->m_wanderer;

    switch (message->m_id) {
    case MESSAGE_UNK821:
        break;

    case MESSAGE_SERVE_HIT:
        driver->UseCrouchedPoses();
        if (wanderer != nullptr) {
            g_lookAtSpeedScale = 1.0f;
            wanderer->m_isActive = false;
        }
        m_mode = MODE_BALL;
        controller->m_target.m_position = GetBallMatrix().row[3];
        controller->m_target.m_isNew = true;
        break;

    case MESSAGE_UNK845:
        m_isServing =
            static_cast<const uint8_t*>(GetPlayer(m_playerIndex)->m_creature->m_animBlock)[0x13] != 0;  // see pongBlender_PrepareServe
        if (!driver->IsActive()) {
            driver->Start(true);
            m_mode = MODE_OPPONENT;
        }
        m_isCrouched = !m_isServing;
        if (m_isServing) {
            driver->UseUprightPoses();
        } else {
            driver->UseCrouchedPoses();
        }
        if (wanderer != nullptr) {
            if (g_optionDebugHeadIk[1] == nullptr && g_optionDebugHeadXy[1] == nullptr) {
                g_lookAtSpeedScale = 0.5f;
                wanderer->m_isAllowed = true;
                wanderer->Start(!m_isServing);
            } else {
                wanderer->m_isActive = false;
            }
        }
        break;

    case MESSAGE_SERVE_STANCE:
        if (IsForPlayer(message, m_playerIndex)) {
            m_isCrouched = true;
            driver->UseCrouchedPoses();
            if (wanderer != nullptr) {
                wanderer->m_isCrouched = true;
                wanderer->m_isBallTarget = true;
            }
        }
        break;

    case MESSAGE_SERVE_STANCE_ENDED:
        if (IsForPlayer(message, m_playerIndex)) {
            m_isCrouched = false;
            driver->UseUprightPoses();
            if (wanderer != nullptr) {
                wanderer->m_isCrouched = false;
                wanderer->m_isBallTarget = false;
            }
        }
        break;

    case MESSAGE_UNK823:
    case MESSAGE_POINT_LEFT:
    case MESSAGE_POINT_RIGHT:
        m_mode = MODE_OFF;
        m_isServing = false;
        driver->Stop();
        m_isCrouched = false;
        driver->UseUprightPoses();
        if (wanderer != nullptr) {
            wanderer->m_isActive = false;
        }
        break;

    case MESSAGE_SWING_ANTICIPATION:
        if (IsForPlayer(message, m_playerIndex)) {
            const int hitter = SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1);
            switch (reinterpret_cast<const netPlayerHitRecord*>(lbl_8261A3D0)[hitter].m_hit.m_unk88) {
            case 2:   // forehand lunge
            case 3:   // forehand far lunge
            case 4:   // forehand slam
            case 10:  // the same for the backhand
            case 11:
            case 12:
                driver->Interrupt();
                driver->FadeOut();
                break;
            }
        }
        break;

    case MESSAGE_SWING_ENDED:
        if (IsForPlayer(message, m_playerIndex) && driver->IsInterrupted()) {
            driver->ClearInterrupt();
            driver->FadeIn();
        }
        break;

    case MESSAGE_CALLOUT:
        if (g_lookAtPointPlayer == m_playerIndex && m_mode == MODE_OPPONENT &&
            static_cast<const CreatureSlots*>(g_pGameData)->m_players[m_playerIndex].m_unk00 == 0) {
            Message_ReadArguments(message, "fff", &g_lookAtPoint.x, &g_lookAtPoint.y, &g_lookAtPoint.z);
            g_lookAtPoint.y = 2.0f;
            if (wanderer != nullptr) {
                wanderer->LookAtPoint();
            }
        }
        break;
    }

    // The original does not check that there is a wanderer.
    if (static_cast<const CreatureSlots*>(g_pGameData)->m_players[m_playerIndex].m_unk00 != 0) {
        controller->m_wanderer->m_isAllowed = false;
    }
}

// ---------------------------------------------------------------------------
// pongLookAtController
// ---------------------------------------------------------------------------

/** pongLookAtController(map), expanded inline in 0x820C8698 (size: 0xDC) */
pongLookAtController::pongLookAtController(const rage::ResourceMap& map) {
    m_reactions.m_playerIndex = -1;
    m_reactions.m_mode = LookAtReactions::MODE_OFF;
    m_reactions.m_isServing = false;
    m_reactions.m_isCrouched = false;
    rage::Relocate(m_driver, map);
    rage::Relocate(m_wanderer, map);
}

void pongLookAtController::Reset() {
    m_driver->Reset();
    m_reactions.m_mode = LookAtReactions::MODE_OFF;
    m_reactions.m_isServing = false;
    m_reactions.m_isCrouched = false;
    m_target.m_position = {0.0f, 0.0f, 0.0f, 0.0f};
    m_target.m_isNew = true;
    if (m_wanderer != nullptr) {
        m_wanderer->Reset();
    }
}

/** pongLookAtController::OnMessage @ 0x820D28E0 | size: 0x10 [vtable slot 1] */
void pongLookAtController::OnMessage(const pongMessage* message) {
    m_reactions.OnMessage(this, message);
}

/** pongLookAtController::UpdateBody @ 0x820D2950 | size: 0xEC (was game_2950) */
void pongLookAtController::UpdateBody() {
    m_reactions.Update(this);
    if (g_optionDebugHeadIk[1] == nullptr && g_optionDebugHeadXy[1] == nullptr && m_wanderer != nullptr &&
        m_wanderer->m_isActive) {
        m_wanderer->Update();
        m_target.m_position = m_wanderer->m_position;
    }
    if (m_driver->IsActive()) {
        m_driver->UpdateBody(&m_target);
    }
}

/** pongLookAtController::UpdateFace @ 0x820D2A40 | size: 0x60 (was game_2A40) */
void pongLookAtController::UpdateFace() {
    if (m_driver->IsActive()) {
        m_driver->UpdateFace(&m_target);
    }
}

/** pongLookAtController::ApplyToFrame @ 0x820D28F0 | size: 0x5C (was game_28F0) */
void pongLookAtController::ApplyToFrame(AnimFrame* frame, bool isFace) {
    if (m_driver->IsActive()) {
        m_driver->ApplyToFrame(frame, isFace);
    }
}
