/**
 * pong_serve_meter.cpp — The meter that a serve is loaded with
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * While the button is held the meter goes up and down, faster with every turn.
 * It stops where it is when the button is released.
 */

#include "pong_player_internal.hpp"

#include "game/data/gd_cr_data.hpp"
#include "ui/flash_context.hpp"
#include "ui/hud.hpp"
#include "rage/time_manager.hpp"

#include <cmath>

using namespace pongGuest;

extern int32_t       g_unk825C9A2C;    // @ 0x825C9A2C  1 in training
extern hudFlashBase* g_pMatchHud;      // @ 0x82606610
extern void*         g_pTrainingHud;   // @ 0x82606614
extern int32_t       g_unk8271A834;    // @ 0x8271A834

extern void SinglesNetworkClient_AB80_g(void* trainingHud, float value);           // @ 0x822FAB80
extern void SinglesNetworkClient_SetFloatContextProperty(void* matchHud, float value);  // @ 0x822F1408

// Not decompiled.
extern void pongPlayer_1B10_g(pongPlayer* player, uint8_t unk);                     // @ 0x82191B10
extern void pongPlayer_FinalizeServe(pongPlayer* player);                           // @ 0x82191240
extern void pongPlayer_StartServe(pongPlayer* player);                              // @ 0x82193190
extern void pongPlayer_EF38_g(void* tracker, float strengthX, float strengthY, uint32_t unk1C0, float recordValue,
                              uint8_t inPlayMode4, uint8_t side, uint8_t isShotType3);  // @ 0x8219EF38
extern void pongPlayer_F2A0_g(void* tracker, const void* position);                 // @ 0x8219F2A0
extern bool pongPlayer_47B8_g(void* shotEntry, const vec3* ballPos, const vec3* targetPos, const vec3* angularVelocity,
                              vec3* outVelocity, float meterValue, float unk);      // @ 0x822847B8
extern vec3* game_D978(vec3* out, const void* serveSet, int32_t contact);          // @ 0x820DD978

extern int32_t g_unk82606580;          // @ 0x82606580

namespace {

constexpr float kMaxSpeed      = 2.8f;
constexpr float kFullValue     = 100.0f;
constexpr int   kFillTurns     = 5;
constexpr float kPrepareTime   = 0.5f;          // seconds before a serve may be prepared

double Clamp(double value, double lower, double upper) {
    const double raised = value - lower >= 0.0 ? value : lower;
    return raised - upper >= 0.0 ? upper : raised;
}

/** Characteristics of the player's character. */
const void* CharacterStats(const pongPlayer* player) {
    return ReadGuestPtr<void>(plrPlayerMgr_GetCharData(g_pGameData, player->m_inputSlotIdx), 0x28);
}

/** Contact points of one kind of serve. */
struct ServeSet {
    uint8_t  _pad00[0x10];    // +0x00
    int32_t  m_isLeft;        // +0x10
    uint8_t  _pad14[0x1C];    // +0x14
    uint16_t m_contactCount;  // +0x30
};

/** The first set for the wanted side, null when there is none. */
const ServeSet* FindServeSet(const pongRecoveryState* serve, int32_t isLeft) {
    const uint32_t* const sets = GuestPtr<uint32_t>(FieldAt<uint32_t>(serve, 0x1C));
    const int32_t count = FieldAt<uint16_t>(serve, 0x20);
    for (int32_t i = 0; i < count; ++i) {
        const ServeSet* set = GuestPtr<ServeSet>(sets[i]);
        if (set->m_isLeft == isLeft)
            return set;
    }
    return nullptr;
}

/** Each entry of the shot table follows 0x30 bytes of its own. */
struct ShotEntryHeader {
    int32_t m_playerIndex;    // +0x00
    uint8_t m_isServeReady;   // +0x04  the contact point has been found
    uint8_t m_isServeWanted;  // +0x05  look for it in the next update
};

ShotEntryHeader* ShotHeader(int32_t slot) {
    return reinterpret_cast<ShotEntryHeader*>(g_ballSplashArray + slot * kShotEntrySize);
}

}  // namespace

// ── Meter ───────────────────────────────────────────────────────────────────

static inline float SpeedForTurn(float difficulty, int32_t turnCount) {
    const float base = difficulty * difficulty * 0.22f + 1.05f;           // @ 0x825C8044, 0x82079B74
    const float exponent = static_cast<float>(turnCount) * 1.1f + 1.0f;   // @ 0x825C8050
    return static_cast<float>(pow(static_cast<double>(base), static_cast<double>(exponent)));
}

/** pongServeMeter::GetSpeed @ 0x821A7BF8 | size: 0x68 (was game_7BF8) */
float pongServeMeter::GetSpeed(int32_t turnCount) const {
    return SpeedForTurn(m_difficulty, turnCount);
}

/** pongServeMeter::Update @ 0x821A7C60 | size: 0x1A8 (was pongPlayer_7C60_g) */
void pongServeMeter::Update(bool isFull) {
    if (m_isIdle)
        return;
    m_speed = GetSpeed(m_turnCount);
    m_unk20 = 1;
    m_speed = static_cast<float>(Clamp(m_speed, 0.0, kMaxSpeed));
    m_riseTimeLeft -= m_speed * g_timeManager.m_realFrameTime;

    if (m_riseTimeLeft < 0.0f && m_isRising) {
        m_fallTimeLeft = m_fallTime;
        m_isRising = 0;
        ++m_turnCount;
        if (isFull && !m_stopsWhenFull)
            m_stopsWhenFull = 1;
    }
    if (!m_isRising) {
        m_fallTimeLeft -= m_speed * g_timeManager.m_realFrameTime;
        if (m_fallTimeLeft < 0.0f) {
            m_riseTimeLeft = m_riseTime;
            m_isRising = 1;
            ++m_turnCount;
            if (m_stopsWhenFull)
                Stop();
        }
    }

    const bool isTraining = g_unk825C9A2C == 1;
    const float value = m_stoppedValue == 0.0f && !m_isStopped ? GetValue() : m_stoppedValue;
    if (isTraining)
        SinglesNetworkClient_AB80_g(g_pTrainingHud, value);
    else
        SinglesNetworkClient_SetFloatContextProperty(g_pMatchHud, value);
}

/**
 * pongServeMeter::Stop @ 0x821A7E08 | size: 0x18C (was SinglesNetworkClient_7E08_g)
 *
 * Within one step of the top counts as the top, but not less than 90. The
 * screen is told of a perfect serve when the value is 1, although it goes up
 * to 100.
 */
void pongServeMeter::Stop() {
    if (m_stoppedValue != 0.0f || m_isStopped)
        return;
    const float value = GetValue();
    m_stoppedValue = value;
    const float step = m_speed / m_riseTime * g_timeManager.m_realFrameTime * kFullValue;
    const float tolerance = static_cast<float>(Clamp(step, 0.0, 10.0));
    if (value > kFullValue - tolerance && m_isRising)
        m_stoppedValue = kFullValue;

    m_isStopped = 1;
    if (m_stoppedValue != 1.0f)
        return;
    const bool isTraining = g_unk825C9A2C == 1;
    hudFlashBase* const hud = isTraining ? static_cast<hudFlashBase*>(g_pTrainingHud) : g_pMatchHud;
    const bool isLocked = hud->LockFlash();
    if (FlashVariable* variable = FlashContext_FindVariable(hud->GetFlashContext(), "perfectServe")) {
        variable->m_int  = 1;
        variable->m_type = 3;
    }
    if (isLocked)
        hud->UnlockFlash();
    if (!isTraining)
        --g_unk8271A834;
}

/**
 * pongServeMeter::GetValue @ 0x821A7F98 | size: 0x84 (was pongPlayer_7F98_g)
 *
 * 0 to 100: how much of the rise has passed, or how much of the fall is left.
 */
float pongServeMeter::GetValue() const {
    if (m_isRising) {
        if (!(m_riseTimeLeft > 0.0f) || !(m_riseTime > 0.0f))
            return 0.0f;
        return (m_riseTime - m_riseTimeLeft) / m_riseTime * kFullValue;
    }
    if (!(m_fallTimeLeft > 0.0f) || !(m_fallTime > 0.0f))
        return 0.0f;
    return (1.0f - (m_fallTime - m_fallTimeLeft) / m_fallTime) * kFullValue;
}

// ── Serve of a player at a controller ───────────────────────────────────────

/**
 * pongPlayer_UpdateServeMeter @ 0x8218F6D0 | size: 0x284 (was pongPlayer_F6D0_g)
 *
 * The first call sets how hard the meter is to stop. Later ones raise the power
 * of the serve (+0x19C8, to 100) in the time that the first five rises take.
 */
void pongPlayer_UpdateServeMeter(pongPlayer* player) {
    pongPlayer_1B10_g(player, 1);
    const void* stats = CharacterStats(player);
    pongServeMeter* const meter = player->m_pServeMeter;
    if (!meter->m_isPrepared) {
        if (player->m_unk19C0)
            player->m_unk19A8 = 1.0f - FieldAt<float>(stats, 0x88);
        else if (player->m_unk19C1)
            player->m_unk19A8 = 1.0f - FieldAt<float>(stats, 0x8C);
        else if (player->m_unk19C2)
            player->m_unk19A8 = 1.0f - FieldAt<float>(stats, 0x90);
        else if (player->m_unk19C3)
            player->m_unk19A8 = 1.0f - FieldAt<float>(stats, 0x94);
        meter->m_isPrepared = 1;
        meter->m_difficulty = static_cast<float>(Clamp(1.0f - FieldAt<float>(stats, 0x68), 0.0, 1.0));
    } else {
        meter->m_fillTime = 0.0f;
        for (int turn = 0; turn < kFillTurns; ++turn) {
            const float speed = static_cast<float>(Clamp(SpeedForTurn(meter->m_difficulty, turn), 0.0, kMaxSpeed));
            meter->m_fillTime = __builtin_fmaf(1.0f / speed, meter->m_riseTime, meter->m_fillTime);
        }
        const float step = g_cm_frameTime;
        pongPlayer_99B0_g(&player->m_unk19C8, 100.0f, 100.0f / player->m_pServeMeter->m_fillTime, step);
        pongPlayer_99B0_g(&player->m_unk19D0, 5.0f, 50.0f, step);
        ShotEntry(player->m_inputSlotIdx)->m_unk13C = player->m_unk19C8 * 0.01f;  // @ 0x825C8078
    }
    if (player->m_unk19C0 || player->m_unk19C1 || player->m_unk19C2 || player->m_unk19C3) {
        if (player->m_unk1984 < 5.0f)
            player->m_unk1984 += g_cm_frameTime;
    }
}

/**
 * pongPlayer_UpdateServe @ 0x8218F260 | size: 0x46C (was pongPlayer_F260)
 *
 * After the meter has stopped: half a second later the contact point is looked
 * for, and in the update after that the serve starts. The first contact point
 * from which the ball reaches its target is taken, or else the last one.
 */
void pongPlayer_UpdateServe(pongPlayer* player) {
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    const void* stats = CharacterStats(player);
    if (player->m_unk19CC < kPrepareTime) {
        player->m_unk19CC += g_cm_frameTime;
    } else {
        ShotEntryHeader* const header = ShotHeader(player->m_inputSlotIdx);
        if (!header->m_isServeWanted && !header->m_isServeReady) {
            header->m_isServeWanted = 1;
            const uint8_t isPending = 0;
            pongSync_SetByte(reinterpret_cast<pongSyncByte*>(&player->m_deferredCall), &isPending);
        }
    }
    vec3 angularVelocity;
    pongBallHitData::GetAngularVelocity(&shot->m_spinAxis, &angularVelocity, shot, true);

    if (ShotHeader(player->m_inputSlotIdx)->m_isServeWanted) {
        float force;
        switch (shot->m_swingType) {
        case 10: force = FieldAt<float>(stats, 0x50); break;
        case 9:
        case 8:  force = FieldAt<float>(stats, 0x34); break;
        default: force = FieldAt<float>(stats, 0x18); break;
        }
        shot->m_force = force;
        const float meterValue = player->m_pServeMeter->m_stoppedValue;
        shot->m_serveMeterValue = meterValue;
        shot->m_hitForce = static_cast<float>(Clamp(meterValue, 0.2f, 1.0));

        pongRecoveryState* const serve = player->m_pOpponent->m_pPlayerState->m_pRecoveryState;
        const int32_t isLeft = ShotEntry(player->m_inputSlotIdx)->m_isServeMeterLeft != 0;
        const int32_t contactCount = FindServeSet(serve, isLeft)->m_contactCount;
        int32_t contact = 0;
        bool isFound = false;
        for (int32_t i = 0; i < contactCount && !isFound; ++i) {
            nop_8240E6D0("Trying out serve contact pos %d");
            vec3 result;
            const vec3 local = *game_D978(&result, FindServeSet(serve, isLeft), i);
            const float* place = static_cast<const float*>(MatchSlots()->m_pTransform[player->m_inputSlotIdx]);
            vec3 position;
            position.x = __builtin_fmaf(place[0], local.x, __builtin_fmaf(place[8], local.z, place[4] * local.y)) + place[12];
            position.y = __builtin_fmaf(place[1], local.x, __builtin_fmaf(place[9], local.z, place[5] * local.y)) + place[13];
            position.z = __builtin_fmaf(place[2], local.x, __builtin_fmaf(place[10], local.z, place[6] * local.y)) + place[14];
            position._pad = local._pad;
            shot->m_ballPos = position;

            pongBallHitData* const entry = ShotEntry(player->m_inputSlotIdx);
            vec3 spin, velocity;
            pongBallHitData::GetAngularVelocity(&entry->m_spinAxis, &spin, entry, true);
            g_unk82606580 = 0;
            isFound = pongPlayer_47B8_g(ShotHeader(player->m_inputSlotIdx), &entry->m_ballPos,
                                        &entry->m_worldTargetPos, &spin, &velocity,
                                        entry->m_serveMeterValue, entry->m_unk13C);
            entry->m_serveHitVelocity = velocity;
            entry->m_serveHitAngularVelocity = spin;
            contact = i;
        }
        ShotHeader(player->m_inputSlotIdx)->m_isServeReady = 1;
        ShotHeader(player->m_inputSlotIdx)->m_isServeWanted = 0;
        serve->m_transformIndex = contact;
        return;
    }
    if (ShotHeader(player->m_inputSlotIdx)->m_isServeReady) {
        pongPlayer_FinalizeServe(player);
        pongPlayer_StartServe(player);
        return;
    }

    pongPlayer_EF38_g(player->m_pSwingTracker, player->m_swingStrengthX, player->m_swingStrengthY, player->m_unk1C0,
                      FieldAt<float>(stats, 0x9C), player->m_playMode == 4,
                      MatchSlots()->m_side[player->m_inputSlotIdx], shot->m_swingType == 3);
    pongPlayer_F2A0_g(player->m_pSwingTracker,
                      static_cast<const uint8_t*>(MatchSlots()->m_pTransform[player->m_inputSlotIdx]) + 0x30);
}
