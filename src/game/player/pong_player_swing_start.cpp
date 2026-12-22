/**
 * pong_player_swing_start.cpp — Starting a swing or serve and making its shot final
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_blender.hpp"
#include "pong_hit_timing.hpp"
#include "pong_player_internal.hpp"

#include "game/match/match_score.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/pong_lerp_queue.hpp"
#include "rage/grc_setup_types.h"

#include <cmath>

using namespace pongGuest;

extern void* g_pIntensityMgr;   // @ 0x8271A308
extern void* g_pPongNet;        // @ 0x8271A328
extern uint8_t g_unk8260642E;   // @ 0x8260642E  log the time from the button press to the end of the swing
extern uint8_t g_unk8260642F;   // @ 0x8260642F

extern "C" void* pongPlayer_E000_g(pongPlayer* playerState);       // @ 0x820CE000  pongLerpEntry or null
extern "C" float pongPlayer_8E88_g(void* slots);                   // @ 0x821C8E88
extern void* pongPlayer_1510_g(void* pongNet);                     // @ 0x82391510  the network time as text

extern "C" float fiAsciiTokenizer_2628_g(float angle);             // @ 0x82432628  tan()

// Not decompiled.
extern void pongPlayer_3A68_g(pongPlayer* player, float left, float right, float up, float down);   // @ 0x82193A68

namespace {

constexpr float kStickHoldTime  = 0.65f;            // @ 0x825C8110
constexpr float kFrameTime      = 1.0f / 60.0f;     // @ 0x825CAF0C
constexpr float kFullIntensity  = 10.0f;            // @ 0x825C8098
constexpr float kMeterScale     = 0.001f;           // the meter goes up to 1000
constexpr float kSecondsPerTick = 2.0050125e-08f;   // of the time base

constexpr uint16_t kFlagHasHit      = 0x4000;       // the swing has a point of contact
constexpr uint16_t kFlagFinal       = 0x8000;
constexpr uint16_t kFlagCounted     = 0x0800;       // the bits below it are a count of the changes
constexpr uint16_t kFlagCountMask   = 0x07FF;

/** Swing types from 8 on are the ones that need the meter. */
constexpr int32_t kFirstMeterSwing = 8;

const void* CharacterStats(const pongPlayer* player) {
    return ReadGuestPtr<void>(plrPlayerMgr_GetCharData(g_pGameData, player->m_inputSlotIdx), 0x28);
}

float WholePart(float value) {
    return static_cast<float>(static_cast<int64_t>(static_cast<int32_t>(value)));
}

/** Hit zones that are treated alike; what they have in common is not established. */
bool IsZoneOfGroup(int32_t zone) {
    return zone == 8 || zone == 16 || zone == 2 || zone == 10 || zone == 3 || zone == 11;
}

/** Speed of a shot with that force: 1 without force and for negative force, m_unk104 with all of it. */
float SpeedFactor(float force) {
    const float factor = __builtin_fmaf(MatchSlots()->m_unk104 - 1.0f, std::fabs(force), 1.0f);
    return force < 0.0f ? 1.0f : factor;
}

void LogAnticipation(pongPlayer* player) {
    if (!g_unk8260642E)
        return;
    player->m_anticipationTime = FieldAt<float>(g_pongMatchTiming, 0x30);
    nop_8240E6D0("Player ID %d just reached anticipation at time %f sec", player->m_inputSlotIdx,
                 player->m_anticipationTime);
    nop_8240E6D0("The ellapsed time from button press to anticipation for player%d is %f ms",
                 player->m_inputSlotIdx, std::fabs(player->m_anticipationTime - player->m_buttonPressTime) * 1000.0f);
}

void ClearButtonStrengths(pongPlayer* player) {
    player->m_unk1908 = 0.0f;
    player->m_unk190C = 0.0f;
    player->m_unk1910 = 0.0f;
    player->m_unk1914 = 0.0f;
    player->m_unk19C0 = 0;
    player->m_unk19C1 = 0;
    player->m_unk19C2 = 0;
    player->m_unk19C3 = 0;
}

}  // namespace

/**
 * pongPlayer_StartSwing @ 0x82190ED8 | size: 0x364
 *
 * Lets the player state choose the swing. When it has one, the shot takes the
 * point of contact from it and the time since the last packet is noted for the
 * estimate of the other machine.
 */
void pongPlayer_StartSwing(pongPlayer* player) {
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    player->m_unk1DF = 0;
    player->m_pOpponent->ProcessSwingDecision(&player->m_swingFlags, true, false, nullptr);

    const int32_t result = player->m_pOpponent->m_pPlayerState->m_swingSelectResult;
    if (result != 0) {
        if (result == 5)
            player->m_unk18B9 = 0;
        return;
    }

    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    HitTiming(player)->m_startSwingDelay.AddSample(static_cast<float>(static_cast<double>(ticks)) * kSecondsPerTick);
    nop_8240E6D0("pongPlayer::StartSwing() %s", pongPlayer_1510_g(g_pPongNet));
    pongPlayer_RememberStick(player);
    PostGameMessage(0x3844, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    const pongLerpEntry* hit = static_cast<pongLerpEntry*>(
        pongPlayer_E000_g(reinterpret_cast<pongPlayer*>(player->m_pOpponent->m_pPlayerState)));
    if (hit) {
        shot->m_flags |= kFlagHasHit;
        if (hit->IsHittable() && player->IsLocomotionReady()) {
            shot->m_hitElapsedTime = hit->m_time;
            shot->m_ballPos = hit->m_position;
            vec3 velocity;
            shot->m_paddleVelocity = *pongBlender_GetPaddleVelocity(&velocity, player->m_pOpponent->m_pPlayerState);
            const void* swing = ReadGuestPtr<void>(player->m_pOpponent->m_pPlayerState, 0x78);
            if (swing)
                shot->m_unk150[1] = (FieldAt<uint8_t>(swing, 0x158) & 0x10) != 0;
        }
    }
    if (shot->m_unk150[1] && shot->m_swingType < kFirstMeterSwing) {
        nop_8240E6D0("Attempting Specialty Swing for player: %d", player->m_inputSlotIdx);
        shot->m_swingType = 7;
    }

    if (IsComputerControlled(player)) {
        aiPlayer* ai = static_cast<aiPlayer*>(player->m_pActionState);
        pongPlayer* aiOwner = ai->m_pPlayer;
        ai->m_isSwingPressed = 0;
        if (aiOwner) {
            aiOwner->m_unk1860 = 0;
            aiOwner->m_unk1862 = 0;
        }
    }

    pongPlayer* const creature = player->m_pOpponent;
    if (player->m_unk18B8 && !creature->m_bSwingActive) {
        player->m_unk18B8 = 0;
        creature->SetSwingActiveState(false);
    }
    player->m_unk18B9 = 0;

    if (FieldAt<int32_t>(player->m_pMessageHandler, 0x60) != 1) {
        ShotEntry(player->m_inputSlotIdx)->m_flags &= static_cast<uint16_t>(~(kFlagCounted - 1));
        PostGameMessage(0x380F, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
    }
    player->m_unk19E1 = 1;
    nop_8240E6D0("Swing Pending set to false for player %d", player->m_inputSlotIdx);
}

/**
 * pongPlayer_FinalizeServe @ 0x82191240 | size: 0x3C4
 *
 * Fixes force and speed of a serve from the serve meter, the preparation and
 * the kind of serve, and locks the shot.
 */
void pongPlayer_FinalizeServe(pongPlayer* player) {
    nop_8240E6D0("pongPlayer::FinalizeServe() %s", pongnet::FormatCurrentTime());
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    PostGameMessage(0x0863, 0x40, 0, nullptr);

    pongMatchSlots* const slots = MatchSlots();
    if (IsComputerControlled(player)) {
        aiPlayer* ai = static_cast<aiPlayer*>(player->m_pActionState);
        ai->m_strengthX = 0.0f;
        ai->m_strengthY = 0.0f;
        ai->MixUpAim();
    }

    const float prepared = ClampToRange(WholePart(player->m_unk19C8) * 0.01f, 0.0f, 1.0f);
    const float meterForce = std::fabs(player->m_pServeMeter->m_stoppedValue) == 100.0f ? 0.5f : 0.0f;
    float* const force = &slots->m_unk09C[player->m_inputSlotIdx];
    if (player->m_unk19A8 == 1.0f && shot->m_swingType != 2)
        *force = meterForce + 0.5f;
    else
        *force = __builtin_fmaf(player->m_unk19A8, 0.25f, meterForce);
    *force = prepared * *force;
    *force = ClampToRange(*force, -1.0f, 1.0f);

    const float finalForce = ClampToRange(*force, 0.0f, 1.0f);
    const float pace = ClampToRange(pongPlayer_8E88_g(slots) + finalForce, -1.0f, 1.0f);
    shot->m_gamePace = pace;

    pongBallHitData* const entry = ShotEntry(player->m_inputSlotIdx);
    const vec3& velocity = entry->m_serveHitVelocity;
    const float squared = velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z;
    const float speed = squared == 0.0f ? 0.0f : squared * (1.0f / __builtin_sqrtf(squared));
    entry->m_unk158 = SpeedFactor(pace) * speed;

    alignas(16) vec3 paddleVelocity;
    shot->m_paddleVelocity = *pongBlender_GetPaddleVelocity(&paddleVelocity, player->m_pOpponent->m_pPlayerState);
    shot->m_flags = (shot->m_flags & 0x7000) | kFlagFinal | kFlagCounted;
    shot->Lock();
    PostGameMessage(0x1015, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    player->m_unk18C9 = 0;
    player->m_unk1860 = 0;
    player->m_unk1862 = 0;
    ClearButtonStrengths(player);
    LogAnticipation(player);
    player->m_unk1988 = 0;
}

/**
 * pongPlayer_FinalizeSwing @ 0x82191608 | size: 0x504
 *
 * Fixes aim, spin, force and speed of the shot of a swing and locks it. Does
 * nothing for a shot that is final already.
 */
void pongPlayer_FinalizeSwing(pongPlayer* player) {
    nop_8240E6D0("pongPlayer::FinalizeSwing() %s", pongPlayer_1510_g(g_pPongNet));
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_flags & kFlagFinal)
        return;

    if (IsComputerControlled(player))
        static_cast<aiPlayer*>(player->m_pActionState)->MixUpAim();
    pongPlayer_SpendMeterForSwing(player, shot->m_hitZone);

    const void* stats = CharacterStats(player);
    const bool isShotType3 = shot->m_swingType == 3;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    tracker->UpdateAim(player->m_swingStrengthX, player->m_swingStrengthY, GuestPtr<void>(player->m_unk1C0), FieldAt<float>(stats, 0x9C),
                       player->m_playMode == 4, MatchSlots()->m_side[player->m_inputSlotIdx], isShotType3);
    tracker->ApplyAim(static_cast<const float*>(MatchSlots()->m_pTransform[player->m_inputSlotIdx]) + 12);
    tracker->AddAimError();

    player->m_unk18E4 = 0;
    player->m_unk18E0 = 0.0f;
    const float wayX = player->m_unk1E4 - shot->m_tableTargetPos[0];
    const float wayY = player->m_unk1E8 - shot->m_tableTargetPos[1];
    shot->m_unk140 = std::sqrt(__builtin_fmaf(wayY, wayY, wayX * wayX));

    pongMatchSlots* const slots = MatchSlots();
    float force = ClampToRange(pongMatchSlots_GetHitForce(slots, player->m_inputSlotIdx, 0.0f, player->m_unk1958,
                                                      player->m_unk1888) + shot->m_unk130, 0.0f, 1.0f);
    float speed = shot->m_postHitSpeed;
    if (slots->m_unk14E || slots->m_unk154)
        pongShot_LimitSpeed(g_ballSplashArray + player->m_inputSlotIdx * kShotEntrySize, &speed, &force);

    ShotEntry(player->m_inputSlotIdx)->m_unk158 = SpeedFactor(force) * speed;
    const float pace = pongPlayer_8E88_g(MatchSlots()) + force;
    shot->m_postHitSpeed = speed;
    shot->m_flags |= kFlagFinal;
    shot->m_gamePace = ClampToRange(pace, -1.0f, 1.0f);
    if (shot->m_flags & kFlagCounted)
        shot->m_flags = (shot->m_flags & static_cast<uint16_t>(~kFlagCountMask)) | ((shot->m_flags + 1) & kFlagCountMask);
    else
        shot->m_flags = (shot->m_flags & 0xF000) | kFlagCounted;

    bool hasHit = false;
    const pongLerpEntry* hit = static_cast<pongLerpEntry*>(
        pongPlayer_E000_g(reinterpret_cast<pongPlayer*>(player->m_pOpponent->m_pPlayerState)));
    if (hit) {
        shot->m_flags |= kFlagHasHit;
        if (hit->IsHittable() && player->IsLocomotionReady()) {
            shot->m_hitElapsedTime = hit->m_time;
            shot->m_ballPos = hit->m_position;
            hasHit = true;
        }
    }

    pongPlayer_UpdateTiredness(player, true);
    player->m_unk19E1 = 0;
    shot->Lock();
    shot->m_unk0D0 = 2;
    if (hasHit)
        PostGameMessage(0x1015, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);

    pongSyncRecord* const record = SyncRecord(player);
    player->m_unk1860 = 0;
    player->m_unk1862 = 0;
    player->m_unk1900 = 0.0f;
    ClearButtonStrengths(player);
    record->m_limitA = WholePart(record->m_valueB.m_value);
    if (player->m_unk196C)
        record->RequestCommit(true);
    LogAnticipation(player);
}

/**
 * pongMatchSlots_GetHitForce @ 0x821C9A10 | size: 0x15C (was game_9A10)
 *
 * Stores the force that a swing gets on top of m_unk130 of its shot, and
 * returns it. It depends on the level at +0x1888 of the player and on whether
 * the marks of the slot are set.
 */
float pongMatchSlots_GetHitForce(pongMatchSlots* slots, int32_t slot, float /*unused1*/, float /*unused2*/,
                                 int32_t level) {
    slots->m_unk0A4[slot] = __builtin_fmaf(slots->m_unk118 - slots->m_unk114, 0.0f, slots->m_unk114);
    float* const force = &slots->m_unk09C[slot];
    if (slots->TrackedColumns(0)[2].m_value && slots->TrackedColumns(1)[2].m_value) {
        *force = 0.25f;                     // @ 0x825C8080
        return *force;
    }
    const pongSyncByte* const columns = slots->TrackedColumns(slot);
    if (columns[0].m_value || columns[1].m_value || columns[2].m_value) {
        *force = 0.1f;
        return *force;
    }
    if (level == 2)
        *force = 0.2f;                      // @ 0x825C8084
    else if (level == 1)
        *force = 0.15f;                     // @ 0x825C89EC
    else if (level == 0)
        *force = 0.1f;
    return *force;
}

/**
 * pongShot_LimitSpeed @ 0x82283458 | size: 0x270 (was pongPlayer_3458_g)
 *
 * Works out how far the ball flies to the end of the table when it passes
 * over the target, and keeps the shot from getting there in less than
 * m_unk11C of the match slots. A shot that is too fast loses its force.
 * `header` is the entry of the shot table, 0x30 bytes before the shot.
 */
void pongShot_LimitSpeed(void* header, float* speed, float* force) {
    pongBallHitData* const shot = reinterpret_cast<pongBallHitData*>(static_cast<uint8_t*>(header) + 0x30);
    const vec3 target = shot->m_worldTargetPos;
    const vec3 ball = shot->m_ballPos;
    const vec3 way = { target.x - ball.x, target.y - ball.y, target.z - ball.z, 0.0f };
    const vec3 direction = NormalizeOrZero(way);

    const float halfLength = TableDims()->m_extentZ * 0.5f;
    const float remaining = ClampToRange(halfLength - target.z, 0.0f, halfLength);
    const float cosine = target.z < 0.0f ? -direction.z : direction.z;
    const float angle = static_cast<float>(std::acos(static_cast<double>(cosine)));
    const float extra = fiAsciiTokenizer_2628_g(angle) * remaining;

    const vec3 toEnd = { target.x + direction.x * extra - ball.x, target.y + direction.y * extra - ball.y,
                         target.z + direction.z * extra - ball.z, 0.0f };
    const float squared = toEnd.x * toEnd.x + toEnd.y * toEnd.y + toEnd.z * toEnd.z;
    const float distance = squared == 0.0f ? 0.0f : squared * (1.0f / __builtin_sqrtf(squared));

    const pongMatchSlots* const slots = MatchSlots();
    const float shortestTime = slots->m_unk11C;
    float factor = __builtin_fmaf(slots->m_unk104 - 1.0f, std::fabs(*force), 1.0f);
    if (pongPlayer_8E88_g(g_pGameData) + *force < 0.0f)
        factor = factor > 0.0f ? 1.0f / factor : 1.0f;
    shot->m_unk15C = factor * *speed;

    const float time = 1.0f / (shot->m_unk15C > *speed ? shot->m_unk15C : *speed) * distance;
    if (time < shortestTime) {
        *force = 0.0f;
        shot->m_postHitSpeed = distance / shortestTime;
    }
}

/**
 * pongPlayer_ReadSpinButtons @ 0x82191B10 | size: 0x414 (was pongPlayer_1B10_g)
 *
 * Collects the four spin directions from the buttons 50 to 53 and the right
 * stick of a person, or from what the computer has chosen, and passes them on
 * to the spin of the shot and to the aim.
 */
void pongPlayer_ReadSpinButtons(pongPlayer* player, bool isServe) {
    const int32_t slot = player->m_inputSlotIdx;
    const pongBallHitData* const shot = ShotEntry(slot);
    player->m_unk19C0 = 0;
    player->m_unk19C1 = 0;
    player->m_unk19C2 = 0;
    player->m_unk19C3 = 0;

    float up = 0.0f, down = 0.0f, left = 0.0f, right = 0.0f;
    if (MatchSlots()->m_controlMode[slot] == 1 && !player->m_unk1988 && !pongPlayer_5B60_gen(player)) {
        const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
        // The spin that the shot already has cannot be turned round.
        if (record->IsButtonDown(50) && !(shot->m_spinAxis.x > 0.0f))
            up = 1.0f;
        if (record->IsButtonDown(51) && (!(shot->m_spinAxis.x < 0.0f) || -shot->m_spinAxis.x == 0.0f))
            down = 1.0f;
        if (record->IsButtonDown(52))
            left = 1.0f;
        if (record->IsButtonDown(53))
            right = 1.0f;

        switch (pongPlayer_GetSpinStickDirection(player)) {
        case 1: up = 1.0f; break;
        case 2: right = 1.0f; up = 1.0f; break;
        case 3: right = 1.0f; break;
        case 4: right = 1.0f; down = 1.0f; break;
        case 5: down = 1.0f; break;
        case 6: left = 1.0f; down = 1.0f; break;
        case 7: left = 1.0f; break;
        case 8: left = 1.0f; up = 1.0f; break;
        }
        if (g_unk8260642F) {
            player->m_unk18D0 = left;
            player->m_unk18D4 = right;
            player->m_unk18D8 = up;
            player->m_unk18DC = down;
        }
    } else {
        aiSpin* spin = static_cast<aiPlayer*>(player->m_pActionState)->m_pSpin;
        if (!spin->m_isChosen)
            spin->Choose();
        aiPlayer* ai = static_cast<aiPlayer*>(player->m_pActionState);
        if (isServe) {
            if (ai->m_isSwingPressed) {
                left  = spin->m_presses[3];
                right = spin->m_presses[2];
                up    = spin->m_presses[0];
                down  = spin->m_presses[1];
                player->m_unk18D0 = left;
                player->m_unk18D4 = right;
                player->m_unk18D8 = up;
                player->m_unk18DC = down;
            }
        } else if (ai->m_strengthY < ai->m_strengthX) {
            const float pressed = ai->m_strengthY;
            left  = spin->m_presses[3];
            right = spin->m_presses[2];
            up    = spin->m_presses[0];
            down  = spin->m_presses[1];
            ai->m_strengthY = kFrameTime + pressed;
        }
    }

    if (!isServe && (player->m_swingFlags & 0x01)) {
        if (player->m_swingFlags & 0x08)
            down = 0.0f;
        else if (player->m_swingFlags & 0x10)
            up = 0.0f;
    }

    if (up != 0.0f)
        player->m_unk19C0 = 1;
    if (down != 0.0f)
        player->m_unk19C1 = 1;
    if (left != 0.0f)
        player->m_unk19C2 = 1;
    if (right != 0.0f)
        player->m_unk19C3 = 1;

    if (!isServe) {
        pongPlayer_3A68_g(player, left, right, up, down);
    } else if (player->m_unk19C0 || player->m_unk19C1 || player->m_unk19C2 || player->m_unk19C3) {
        pongPlayer_3A68_g(player, player->m_unk18D0, player->m_unk18D4, player->m_unk18D8, player->m_unk18DC);
    } else {
        player->m_unk19C5 = 1;
        return;
    }
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->MoveBySpin(0, left, right, up, down);
}

/**
 * pongPlayer_UpdateTiredness @ 0x82192AE0 | size: 0x1EC (was game_2AE0)
 *
 * Moves the two values at +0x1954 and +0x1958 after a swing: +0x1960 follows
 * how the intensity of the two players' feelings differs, +0x1964 sinks by an
 * amount that depends on the score. What the values stand for is not
 * established beyond that they weaken the shots.
 */
void pongPlayer_UpdateTiredness(pongPlayer* player, bool hasSwung) {
    const int32_t slot = player->m_inputSlotIdx;
    const MatchScore* score = static_cast<const MatchScore*>(g_pMatchData);
    const float lead = slot == 0
        ? static_cast<float>(static_cast<int64_t>(score->m_points[0])) - static_cast<float>(static_cast<int64_t>(score->m_points[1]))
        : static_cast<float>(static_cast<int64_t>(score->m_points[1])) - static_cast<float>(static_cast<int64_t>(score->m_points[0]));
    const float leadFraction = std::fabs(lead) / static_cast<float>(static_cast<int64_t>(MatchSlots()->m_unk138));

    const float first  = ClampToRange(FieldAt<float>(g_pIntensityMgr, 0x0C + 4 * slot), 0.0f, kFullIntensity);
    const float second = ClampToRange(FieldAt<float>(g_pIntensityMgr, 0x1C + 4 * slot), 0.0f, kFullIntensity);
    const void* stats = CharacterStats(player);
    const float scale = 1.0f / kFullIntensity;
    const float change = __builtin_fmaf(scale, first, -(scale * second));
    player->m_unk1960 = ClampToRange(__builtin_fmaf(change, FieldAt<float>(stats, 0x70), player->m_unk1960), 0.0f, 1.0f);

    const float rested = player->m_unk1964;
    if (player->m_unk1960 > rested) {
        player->m_unk1958 = player->m_unk1960;
        player->m_unk1954 = rested;
    } else if (rested > player->m_unk1960) {
        player->m_unk1954 = player->m_unk1960;
        player->m_unk1958 = rested;
    }

    const float cost = lead > 0.0f ? __builtin_fmaf(leadFraction, 24.0f, 1.0f)
                                   : __builtin_fmaf(-leadFraction, 0.75f, 1.0f);
    if (hasSwung) {
        player->m_unk1964 = __builtin_fmaf(-cost, 0.005f, rested);
        player->m_unk1954 = player->m_unk1964;
    }
}

/**
 * pongPlayer_SpendMeterForSwing @ 0x821937E0 | size: 0x284 (was pongPlayer_37E0_g)
 *
 * Takes the price of a swing in some hit zones off the meter; it depends on
 * how the levels at +0x1888 of the two players differ. What the meter does not
 * have goes to +0x1898. Does nothing once the counter at +0x14 of the match
 * slots is above 0.
 */
void pongPlayer_SpendMeterForSwing(pongPlayer* player, int32_t hitZone) {
    if (MatchSlots()->m_unk014 > 0)
        return;

    const int32_t slot = player->m_inputSlotIdx;
    if (!IsZoneOfGroup(hitZone) || HasTrackedColumn(slot)) {
        if (ShotEntry(slot)->m_swingType == 3 && player->m_focusMeter * kMeterScale <= 0.0f && player->m_unk1888 < 1)
            player->m_unk19D6 = 1;
        return;
    }
    if (player->m_focusMeter * kMeterScale > 0.9999f) {
        player->m_unk19D6 = 1;
        return;
    }

    const pongPlayer* opponent = GetOpponent(player);
    const int32_t difference = opponent ? player->m_unk1888 - opponent->m_unk1888 : 0;
    float price = 180.0f;                   // @ 0x825C8130
    if (difference == -1)
        price = 170.0f;                     // @ 0x825C8134
    else if (difference == -2)
        price = 160.0f;                     // @ 0x825C8124
    else if (difference == 1)
        price = 200.0f;
    else if (difference == 2)
        price = 220.0f;                     // @ 0x825C8118

    const float left = WholePart(player->m_focusMeter) - price;
    if (left < 0.0f) {
        player->m_unk1898 = std::fabs(left);
        price = std::fabs(price - std::fabs(left));
    }
    SyncRecord(player)->LowerValueA(price);
    SyncRecord(player)->RequestCommit(true);
    player->m_unk19D6 = 1;
}

/**
 * pongPlayer_RememberStick @ 0x82196180 | size: 0x140 (was pongPlayer_6180_g)
 *
 * Notes the direction of the left stick of a person when a swing starts, for
 * the change that pongPlayer_62C0_g watches for.
 */
void pongPlayer_RememberStick(pongPlayer* player) {
    const int32_t slot = player->m_inputSlotIdx;
    if (MatchSlots()->m_controlMode[slot] != 1 || player->m_unk198C <= 0)
        return;

    const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
    player->m_unk1970 = ControllerRecord_GetStickValue(record, 30);
    player->m_unk1974 = ControllerRecord_GetStickValue(record, 31);
    player->m_unk19A4 = 0.0f;
    player->m_unk1989 = 1;
    player->m_unk19ED = 0;
    player->m_unk19AC = (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) ? 1.0f : kStickHoldTime;
}
