/**
 * pong_net_message_data.cpp — reading and writing of message contents
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_data.hpp"

#include "platform/platform.h"
#include "rage/debug_log.h"
#include "game/ball/pong_ball.hpp"
#include "anim/pcr_swing.hpp"
#include "game/ball/pong_ball_hit_data.hpp"
#include "game/network/pong_net_gamer_data.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>

using rage::datBitBuffer;


namespace {

void ReadBool(datBitBuffer& buffer, bool& value) {
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    value = bit != 0;
}

void ReadS8AsInt(datBitBuffer& buffer, int32_t& value) {
    int8_t byte = 0;
    buffer.ReadS8(&byte);
    value = byte;
}

} // namespace

// ── netBallHitData ──────────────────────────────────────────────────────────

/** netBallHitData::netBallHitData @ 0x821D5128 | size: 0xA0 */
netBallHitData::netBallHitData() {
    m_qualityAndForces[0] = 1.0f;
    m_qualityAndForces[1] = 0.0f;
    m_qualityAndForces[2] = 0.0f;
    for (float& component : m_spinAxis) {
        component = 0.0f;
    }
    // Only three components of these vectors are set.
    for (float* vector : {m_ballPos, m_paddleVelocity, m_serveHitVelocity, m_serveHitAngularVelocity}) {
        vector[0] = 0.0f;
        vector[1] = 0.0f;
        vector[2] = 0.0f;
    }
    m_postHitSpeed = 0.0f;
    m_gamePace = 0.0f;
    m_elasticity = 1.0f;
    m_extraCornerBounceAngle = 0.0f;
    m_gravity = g_shotGravity;
    m_hitZone = HIT_ZONE_FH;
    m_swingType = pongBallHitData::SWING_NONE;
    m_rallyCount = 0;
    m_servesThisGame = -1;
    m_gameCount = 0;
    m_flags = 0;
}

/** netBallHitData::operator= @ 0x821E6470 | size: 0xFC */
netBallHitData& netBallHitData::operator=(const netBallHitData& other) {
    m_qualityAndForces[0] = other.m_qualityAndForces[0];
    m_qualityAndForces[1] = other.m_qualityAndForces[1];
    m_qualityAndForces[2] = other.m_qualityAndForces[2];
    std::memcpy(m_worldTargetPos, other.m_worldTargetPos, sizeof(m_worldTargetPos));
    m_kickPitchOffset = other.m_kickPitchOffset;
    std::memcpy(m_spinAxis, other.m_spinAxis, sizeof(m_spinAxis));
    std::memcpy(m_spinNetworkingValue, other.m_spinNetworkingValue, sizeof(m_spinNetworkingValue));
    std::memcpy(m_ballPos, other.m_ballPos, sizeof(m_ballPos));
    std::memcpy(m_paddleVelocity, other.m_paddleVelocity, sizeof(m_paddleVelocity));
    m_postHitSpeed = other.m_postHitSpeed;
    m_gamePace = other.m_gamePace;
    m_serveMeterValue = other.m_serveMeterValue;
    m_elasticity = other.m_elasticity;
    m_extraCornerBounceAngle = other.m_extraCornerBounceAngle;
    m_gravity = other.m_gravity;
    m_hitZone = other.m_hitZone;
    m_swingType = other.m_swingType;
    std::memcpy(m_serveHitVelocity, other.m_serveHitVelocity, sizeof(m_serveHitVelocity));
    std::memcpy(m_serveHitAngularVelocity, other.m_serveHitAngularVelocity, sizeof(m_serveHitAngularVelocity));
    m_rallyCount = other.m_rallyCount;
    m_servesThisGame = other.m_servesThisGame;
    m_gameCount = other.m_gameCount;
    m_flags = other.m_flags;
    return *this;
}

const char* const kHitZoneNames[19] = {                  // @ 0x825C7620
    "Push", "FH", "FH_Lunge", "FH_LungeFar", "FH_Slam", "FH_Scoop", "FH_OTT", "FH_SOT",
    "FH_JIT", "BH", "BH_Lunge", "BH_LungeFar", "BH_Slam", "BH_Scoop", "BH_OTT", "BH_SOT",
    "BH_JIT", "SoftPush", "SoftMid",
};
const char* const kSwingTypeNames[12] = {                // @ 0x825C766C
    "None", "Serve", "SoftServe", "Soft", "Block", "Normal", "Special", "Slam", "ITZSlam",
    "ITZ_Partial", "ITZ_Full", "ITZ_Max",
};

/** BallHitData::Print @ 0x821D5AD8 | size: 0x398 */
void netBallHitData::Print() const {
    static const char* const kOutOfRange = "ERROR: OUT OF RANGE";
    // The original also lets swing type 12 through and reads past its table.
    const char* hitZone = m_hitZone < 19 ? kHitZoneNames[m_hitZone] : kOutOfRange;
    const char* swingType = m_swingType < 12 ? kSwingTypeNames[m_swingType] : kOutOfRange;

    rage_DebugLog("BallHitData:\n");
    rage_DebugLog("\tQuality\t\t\t\t\t%f", m_qualityAndForces[0]);
    rage_DebugLog("\tForce\t\t\t\t\t%f", m_qualityAndForces[1]);
    rage_DebugLog("\tHitForce\t\t\t\t\t%f", m_qualityAndForces[2]);
    rage_DebugLog("\tWorldTgtPos\t\t\t\t%f %f %f", m_worldTargetPos[0], m_worldTargetPos[1], m_worldTargetPos[2]);
    rage_DebugLog("\tKickPitchOffset\t\t\t\t%d", m_kickPitchOffset);
    rage_DebugLog("\tBallPos\t\t\t\t\t%f %f %f", m_ballPos[0], m_ballPos[1], m_ballPos[2]);
    rage_DebugLog("\tPaddleVel\t\t\t\t%f %f %f", m_paddleVelocity[0], m_paddleVelocity[1], m_paddleVelocity[2]);
    rage_DebugLog("\tPostHitSpeed\t\t\t\t%f", m_postHitSpeed);
    rage_DebugLog("\tGamePace\t\t\t\t%f", m_gamePace);
    rage_DebugLog("\tElasticity\t\t\t\t\t%f", m_elasticity);
    rage_DebugLog("\tExtraCornerBounceAngle\t\t\t%f", m_extraCornerBounceAngle);
    rage_DebugLog("\tGravity\t\t\t\t\t%f", m_gravity);
    rage_DebugLog("\tHitZone\t\t\t\t\t%s", hitZone);
    rage_DebugLog("\tSwingType\t\t\t\t%s", swingType);
    rage_DebugLog("\tRallyCount\t\t\t\t%d", RallyCount());
    rage_DebugLog("\tServesThisGame\t\t\t%d", ServesThisGame());
    rage_DebugLog("\tgameCount\t\t\t\t%d", GameCount());
    if (IsServe()) {
        rage_DebugLog("\tServeMeterVal\t\t\t\t%f", m_serveMeterValue);
        rage_DebugLog("\tServeHitVel\t\t\t%f %f %f", m_serveHitVelocity[0], m_serveHitVelocity[1], m_serveHitVelocity[2]);
        rage_DebugLog("\tServeHitAngVel\t\t%f %f %f", m_serveHitAngularVelocity[0], m_serveHitAngularVelocity[1], m_serveHitAngularVelocity[2]);
    }
    rage_DebugLog("\t%s", IsServe() ? "Is Serve" : "Not a Serve");
    rage_DebugLog("\t%s", IsFinalized() ? "Is Finalized" : "Not Finalized");
    rage_DebugLog("\tupdate Count\t\t\t\t%d", UpdateCount());
    rage_DebugLog("\tpongBallSpinData.Axis\t\t%f %f %f", m_spinAxis[0], m_spinAxis[1], m_spinAxis[2]);
    rage_DebugLog("\tpongBallSpinData.CalcNetworkingValue\t\t%f %f %f",
                  m_spinNetworkingValue[0], m_spinNetworkingValue[1], m_spinNetworkingValue[2]);
}

// ── netClockTime ────────────────────────────────────────────────────────────

/** netClockTime::Add @ 0x823CEA38 | size: 0x60 */
void netClockTime::Add(float seconds) {
    const float sum = seconds + m_fraction;
    const auto wholeSeconds = static_cast<int32_t>(sum);
    m_seconds += wholeSeconds;
    m_fraction = sum - static_cast<float>(wholeSeconds);
    Normalize();
}

/** netClockTime::Normalize @ 0x823CEAF8 | size: 0x68 */
void netClockTime::Normalize() {
    if (m_seconds > 0 && m_fraction < 0.0f) {
        m_fraction += 1.0f;
        --m_seconds;
    } else if (m_seconds < 0 && m_fraction > 0.0f) {
        m_fraction -= 1.0f;
        ++m_seconds;
    }
}

/**
 * netClockTime::Read @ 0x823CEA98 | size: 0x5C
 *
 * Both values are stored even when the buffer runs out; the original then
 * stores an uninitialised float, zero is used here.
 */
void netClockTime::Read(datBitBuffer& buffer) {
    float fraction = 0.0f;
    buffer.ReadS32(&m_seconds, 32);
    buffer.ReadFloat(&fraction);
    m_fraction = fraction;
}

void netClockTime::Write(datBitBuffer& buffer) const {
    buffer.AppendSigned(m_seconds, 32);
    buffer.AppendFloat(m_fraction);
}

// ── netDataBlock ────────────────────────────────────────────────────────────

// The original trusts the received byte count.
void netDataBlock::Read(datBitBuffer& buffer) {
    buffer.ReadS16(&m_tag);
    buffer.ReadS16(&m_byteCount);
#if !TT_PLATFORM_XBOX360
    if (m_byteCount < 0 || m_byteCount > kMaxBytes) {
        m_byteCount = 0;
        return;
    }
#endif
    buffer.ReadBytes(m_data, m_byteCount);
}

/** netDataBlock::Write @ 0x82390598 | size: 0x70 */
void netDataBlock::Write(datBitBuffer& buffer) const {
    buffer.AppendSigned(m_tag, 16);
    buffer.AppendSigned(m_byteCount, 16);
    buffer.AppendBytes(m_data, m_byteCount);
}

// ── netMatchSetup ───────────────────────────────────────────────────────────

/** netMatchSetup::Read @ 0x82390748 | size: 0xBC */
void netMatchSetup::Read(datBitBuffer& buffer) {
    for (Player& player : m_players) {
        buffer.ReadS8(&player.m_character);
        buffer.ReadS8(&player.m_variation);
    }
    buffer.ReadS8(&m_level);
    buffer.ReadS8(&m_loadingState);
    ReadBool(buffer, m_isHost);
}

/** netMatchSetup::Write @ 0x82390808 | size: 0xB8 */
void netMatchSetup::Write(datBitBuffer& buffer) const {
    for (const Player& player : m_players) {
        buffer.AppendSigned(player.m_character, 8);
        buffer.AppendSigned(player.m_variation, 8);
    }
    buffer.AppendSigned(m_level, 8);
    buffer.AppendSigned(m_loadingState, 8);
    buffer.AppendBool(m_isHost);
}

// ── netMatchState ───────────────────────────────────────────────────────────

/** netMatchState::Read @ 0x82100640 | size: 0x220 */
void netMatchState::Read(datBitBuffer& buffer) {
    ReadS8AsInt(buffer, m_points[0]);
    ReadS8AsInt(buffer, m_points[1]);
    ReadS8AsInt(buffer, m_totalPointsA);
    ReadS8AsInt(buffer, m_totalPointsB);
    int16_t servesThisGame = 0;
    buffer.ReadS16(&servesThisGame);
    m_servesThisGame = servesThisGame;
    ReadS8AsInt(buffer, m_rallyCount);
    ReadS8AsInt(buffer, m_games[0]);
    ReadS8AsInt(buffer, m_games[1]);
#if !TT_PLATFORM_XBOX360
    for (int32_t& games : m_games) {
        games = std::max(games, 0);     // the sum is an index, and only its upper end is checked later
    }
#endif
    for (int32_t& value : m_gamePointsA) {
        ReadS8AsInt(buffer, value);
    }
    for (int32_t& value : m_gamePointsB) {
        ReadS8AsInt(buffer, value);
    }
    ReadBool(buffer, m_isForfeited);
    ReadBool(buffer, m_isConnectionLost);
    ReadBool(buffer, m_isTimeExpired);
    ReadS8AsInt(buffer, m_matchWinner);
    ReadBool(buffer, m_isPointOver);
#if !TT_PLATFORM_XBOX360
    m_matchWinner = std::clamp(m_matchWinner, -1, 1);   // an index later
#endif
}

/** netMatchState::Write @ 0x82100860 | size: 0x318 */
void netMatchState::Write(datBitBuffer& buffer) const {
    const auto writeS8 = [&buffer](int32_t value) {
        buffer.AppendSigned(static_cast<int8_t>(value), 8);
    };
    writeS8(m_points[0]);
    writeS8(m_points[1]);
    writeS8(m_totalPointsA);
    writeS8(m_totalPointsB);
    buffer.AppendSigned(static_cast<int16_t>(m_servesThisGame), 16);
    writeS8(m_rallyCount);
    writeS8(m_games[0]);
    writeS8(m_games[1]);
    for (int32_t value : m_gamePointsA) {
        writeS8(value);
    }
    for (int32_t value : m_gamePointsB) {
        writeS8(value);
    }
    buffer.AppendBool(m_isForfeited);
    buffer.AppendBool(m_isConnectionLost);
    buffer.AppendBool(m_isTimeExpired);
    writeS8(m_matchWinner);
    buffer.AppendBool(m_isPointOver);
}

// ── netScoreEvent ───────────────────────────────────────────────────────────

/** netScoreEvent::Read @ 0x82390608 | size: 0x13C */
void netScoreEvent::Read(datBitBuffer& buffer) {
    buffer.ReadU8(&m_pointWinner, 8);
    buffer.ReadU8(&m_points[0], 8);
    buffer.ReadU8(&m_points[1], 8);
    buffer.ReadS32(&m_reservedAtStart, 32);
    ReadBool(buffer, m_isTimeExpired);
    ReadBool(buffer, m_isLet);
    ReadBool(buffer, m_isReplayChosen);
    ReadBool(buffer, m_isEmoteChosen);
    buffer.ReadS8(&m_emotePlayer);
    buffer.ReadFloat(&m_postPointDelay);
#if !TT_PLATFORM_XBOX360
    if (m_pointWinner > 1) {    // both are indexes later
        m_pointWinner = 0xFF;
    }
    m_emotePlayer = std::clamp<int8_t>(m_emotePlayer, -1, 1);
#endif
}

void netScoreEvent::Write(datBitBuffer& buffer) const {
    buffer.AppendUnsigned(m_pointWinner, 8);
    buffer.AppendUnsigned(m_points[0], 8);
    buffer.AppendUnsigned(m_points[1], 8);
    buffer.AppendSigned(m_reservedAtStart, 32);
    buffer.AppendBool(m_isTimeExpired);
    buffer.AppendBool(m_isLet);
    buffer.AppendBool(m_isReplayChosen);
    buffer.AppendBool(m_isEmoteChosen);
    buffer.AppendSigned(m_emotePlayer, 8);
    buffer.AppendFloat(m_postPointDelay);
}

// ── gamer cache ─────────────────────────────────────────────────────────────

/** netCachedPlayer::Set @ 0x823B3F08 | size: 0xD0 */
void netCachedPlayer::Set(const netGamerId& gamer, const char* name,
                          int32_t sessionPlayer, int32_t character, int32_t variation) {
    m_gamer = gamer;
    int length = 0;
    while (length < static_cast<int>(sizeof(m_name)) - 1 && name[length] != '\0') {
        m_name[length] = name[length];
        ++length;
    }
    m_name[length] = '\0';
    m_sessionPlayer = sessionPlayer;
    m_character = character;
    m_variation = variation;
}

void netPlayerCache::Read(datBitBuffer& buffer) {
    Clear();
    uint32_t received = 0;
    buffer.ReadU32(&received, 8);
    for (; received != 0; --received) {
        netGamerId gamer;
        char name[16] = {};
        int32_t sessionPlayer = 0;
        int32_t character = 0;
        int32_t variation = 0;
        buffer.ReadBytes(&gamer, sizeof(gamer));
        buffer.ReadString(name);
        buffer.ReadS32(&sessionPlayer, 8);
        buffer.ReadS32(&character, 8);
        buffer.ReadS32(&variation, 8);
#if !TT_PLATFORM_XBOX360
        character = KnownCharacter(character, -1);
        variation = KnownVariation(variation, -1);
#endif
        if (m_playerCount < kMaxPlayers) {
            m_players[m_playerCount++].Set(gamer, name, sessionPlayer, character, variation);
        } else {
            rage_DebugLog("Gamer cache is full! Could not add '%s'.", name);
        }
    }
}

void netPlayerCache::Write(datBitBuffer& buffer) const {
    buffer.AppendUnsigned(static_cast<uint32_t>(m_playerCount), 8);
    for (int index = 0; index < m_playerCount; ++index) {
        const netCachedPlayer& player = m_players[index];
        buffer.AppendBytes(&player.m_gamer, sizeof(player.m_gamer));
        buffer.AppendString(player.m_name);
        buffer.AppendSigned(player.m_sessionPlayer, 8);
        buffer.AppendSigned(player.m_character, 8);
        buffer.AppendSigned(player.m_variation, 8);
    }
}

/** netPlayerCache::CopyFrom @ 0x823B3540 | size: 0xA0 */
void netPlayerCache::CopyFrom(const netPlayerCache& other) {
    Clear();
    for (int i = 0; i < other.m_playerCount; ++i) {
        if (m_playerCount < kMaxPlayers) {
            m_players[m_playerCount++] = other.m_players[i];
        } else {
            rage_DebugLog("Gamer cache is full! Could not add '%s'.", other.m_players[i].m_name);
        }
    }
}

/** netPlayerCache::Find @ 0x822F97B8 | size: 0x80 — called by 0x822F65D0 and 0x822F8750 */
const netCachedPlayer* netPlayerCache::Find(const char* gamerId) const {
    for (int i = 0; i < m_playerCount; ++i) {
        if (std::strcmp(gamerId, m_players[i].m_gamer.m_name) == 0) {
            return &m_players[i];
        }
    }
    return nullptr;
}

// ── netCallback ─────────────────────────────────────────────────────────────

/** netCallback::Invoke @ 0x8225FFF8 | size: 0xDC */
void netCallback::Invoke(void* event) const {
    using PlainFunction = void (*)();
    using OneArgumentFunction = void (*)(void*);
    using TwoArgumentFunction = void (*)(void*, void*);
    using ThreeArgumentFunction = void (*)(void*, void*, void*);

    if (m_object != nullptr) {
        switch (m_kind) {
        case kPlain:                reinterpret_cast<OneArgumentFunction>(m_function)(m_object); break;
        case kWithArgument:         reinterpret_cast<TwoArgumentFunction>(m_function)(m_object, m_argument); break;
        case kWithArgumentAndEvent: reinterpret_cast<ThreeArgumentFunction>(m_function)(m_object, m_argument, event); break;
        case kWithEvent:            reinterpret_cast<TwoArgumentFunction>(m_function)(m_object, event); break;
        default: break;
        }
        return;
    }
    switch (m_kind) {
    case kPlain:                reinterpret_cast<PlainFunction>(m_function)(); break;
    case kWithArgument:         reinterpret_cast<OneArgumentFunction>(m_function)(m_argument); break;
    case kWithArgumentAndEvent: reinterpret_cast<TwoArgumentFunction>(m_function)(m_argument, event); break;
    case kWithEvent:            reinterpret_cast<OneArgumentFunction>(m_function)(event); break;
    default: break;
    }
}
