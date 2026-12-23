/**
 * pong_net_message_data.cpp — reading and writing of message contents
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message_data.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>

using rage::netBitBuffer;

extern "C" void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
extern const float g_floatConstant4;                       // @ 0x825C7600 = -11.85f

namespace {

void ReadBool(netBitBuffer& buffer, bool& value) {
    uint32_t bit = 0;
    buffer.ReadU32(&bit, 1);
    value = bit != 0;
}

void ReadS8AsInt(netBitBuffer& buffer, int32_t& value) {
    int8_t byte = 0;
    buffer.ReadS8(&byte);
    value = byte;
}

} // namespace

// ── netBallHitData ──────────────────────────────────────────────────────────

/** netBallHitData::netBallHitData @ 0x821D5128 | size: 0xA0 */
netBallHitData::netBallHitData() {
    m_vec00[0] = 1.0f;
    m_vec00[1] = 0.0f;
    m_vec00[2] = 0.0f;
    for (float& component : m_vec30) {
        component = 0.0f;
    }
    // Only three components of these vectors are set.
    for (float* vector : {m_vec50, m_vec60, m_vec90, m_vecA0}) {
        vector[0] = 0.0f;
        vector[1] = 0.0f;
        vector[2] = 0.0f;
    }
    m_unk70 = 0.0f;
    m_unk74 = 0.0f;
    m_unk7C = 1.0f;
    m_unk80 = 0.0f;
    m_unk84 = g_floatConstant4;
    m_unk88 = 1;
    m_unk8C = 0;
    m_unkB0 = 0;
    m_unkB2 = -1;
    m_unkB4 = 0;
    m_flags = 0;
}

/** netBallHitData::operator= @ 0x821E6470 | size: 0xFC (was util_6470) */
netBallHitData& netBallHitData::operator=(const netBallHitData& other) {
    m_vec00[0] = other.m_vec00[0];
    m_vec00[1] = other.m_vec00[1];
    m_vec00[2] = other.m_vec00[2];
    std::memcpy(m_vec10, other.m_vec10, sizeof(m_vec10));
    m_unk20 = other.m_unk20;
    std::memcpy(m_vec30, other.m_vec30, sizeof(m_vec30));
    std::memcpy(m_vec40, other.m_vec40, sizeof(m_vec40));
    std::memcpy(m_vec50, other.m_vec50, sizeof(m_vec50));
    std::memcpy(m_vec60, other.m_vec60, sizeof(m_vec60));
    m_unk70 = other.m_unk70;
    m_unk74 = other.m_unk74;
    m_unk78 = other.m_unk78;
    m_unk7C = other.m_unk7C;
    m_unk80 = other.m_unk80;
    m_unk84 = other.m_unk84;
    m_unk88 = other.m_unk88;
    m_unk8C = other.m_unk8C;
    std::memcpy(m_vec90, other.m_vec90, sizeof(m_vec90));
    std::memcpy(m_vecA0, other.m_vecA0, sizeof(m_vecA0));
    m_unkB0 = other.m_unkB0;
    m_unkB2 = other.m_unkB2;
    m_unkB4 = other.m_unkB4;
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
    const char* hitZone = m_unk88 < 19 ? kHitZoneNames[m_unk88] : kOutOfRange;
    const char* swingType = m_unk8C < 12 ? kSwingTypeNames[m_unk8C] : kOutOfRange;

    nop_8240E6D0("BallHitData:\n");
    nop_8240E6D0("\tQuality\t\t\t\t\t%f", m_vec00[0]);
    nop_8240E6D0("\tForce\t\t\t\t\t%f", m_vec00[1]);
    nop_8240E6D0("\tHitForce\t\t\t\t\t%f", m_vec00[2]);
    nop_8240E6D0("\tWorldTgtPos\t\t\t\t%f %f %f", m_vec10[0], m_vec10[1], m_vec10[2]);
    nop_8240E6D0("\tKickPitchOffset\t\t\t\t%d", m_unk20);
    nop_8240E6D0("\tBallPos\t\t\t\t\t%f %f %f", m_vec50[0], m_vec50[1], m_vec50[2]);
    nop_8240E6D0("\tPaddleVel\t\t\t\t%f %f %f", m_vec60[0], m_vec60[1], m_vec60[2]);
    nop_8240E6D0("\tPostHitSpeed\t\t\t\t%f", m_unk70);
    nop_8240E6D0("\tGamePace\t\t\t\t%f", m_unk74);
    nop_8240E6D0("\tElasticity\t\t\t\t\t%f", m_unk7C);
    nop_8240E6D0("\tExtraCornerBounceAngle\t\t\t%f", m_unk80);
    nop_8240E6D0("\tGravity\t\t\t\t\t%f", m_unk84);
    nop_8240E6D0("\tHitZone\t\t\t\t\t%s", hitZone);
    nop_8240E6D0("\tSwingType\t\t\t\t%s", swingType);
    nop_8240E6D0("\tRallyCount\t\t\t\t%d", RallyCount());
    nop_8240E6D0("\tServesThisGame\t\t\t%d", ServesThisGame());
    nop_8240E6D0("\tgameCount\t\t\t\t%d", GameCount());
    if (IsServe()) {
        nop_8240E6D0("\tServeMeterVal\t\t\t\t%f", m_unk78);
        nop_8240E6D0("\tServeHitVel\t\t\t%f %f %f", m_vec90[0], m_vec90[1], m_vec90[2]);
        nop_8240E6D0("\tServeHitAngVel\t\t%f %f %f", m_vecA0[0], m_vecA0[1], m_vecA0[2]);
    }
    nop_8240E6D0("\t%s", IsServe() ? "Is Serve" : "Not a Serve");
    nop_8240E6D0("\t%s", IsFinalized() ? "Is Finalized" : "Not Finalized");
    nop_8240E6D0("\tupdate Count\t\t\t\t%d", UpdateCount());
    nop_8240E6D0("\tpongBallSpinData.Axis\t\t%f %f %f", m_vec30[0], m_vec30[1], m_vec30[2]);
    nop_8240E6D0("\tpongBallSpinData.CalcNetworkingValue\t\t%f %f %f",
                 m_vec40[0], m_vec40[1], m_vec40[2]);
}

// ── netPlayerHitRecord ──────────────────────────────────────────────────────

/**
 * netPlayerHitRecord::SetHit @ 0x82287040 | size: 0x88
 */
void netPlayerHitRecord::SetHit(const netBallHitData& hit) {
    if (m_isLockingEnabled) {
        m_isLocked = false;
    } else {
        nop_8240E6D0("Cannot Lock when Unlock is not enabled");
    }
    m_hit = hit;
    if (m_isLockingEnabled) {
        m_isLocked = true;
    } else {
        nop_8240E6D0("Cannot Lock when Lock is not enabled");
    }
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
void netClockTime::Read(netBitBuffer& buffer) {
    float fraction = 0.0f;
    buffer.ReadS32(&m_seconds, 32);
    buffer.ReadFloat(&fraction);
    m_fraction = fraction;
}

void netClockTime::Write(netBitBuffer& buffer) const {
    buffer.AppendSigned(m_seconds, 32);
    buffer.AppendFloat(m_fraction);
}

// ── netDataBlock ────────────────────────────────────────────────────────────

// The original trusts the received byte count as well.
void netDataBlock::Read(netBitBuffer& buffer) {
    buffer.ReadS16(&m_tag);
    buffer.ReadS16(&m_byteCount);
    buffer.ReadBytes(m_data, m_byteCount);
}

/** netDataBlock::Write @ 0x82390598 | size: 0x70 */
void netDataBlock::Write(netBitBuffer& buffer) const {
    buffer.AppendSigned(m_tag, 16);
    buffer.AppendSigned(m_byteCount, 16);
    buffer.AppendBytes(m_data, m_byteCount);
}

// ── netMatchSetup ───────────────────────────────────────────────────────────

/** netMatchSetup::Read @ 0x82390748 | size: 0xBC */
void netMatchSetup::Read(netBitBuffer& buffer) {
    for (Player& player : m_players) {
        buffer.ReadS8(&player.m_character);
        buffer.ReadS8(&player.m_unk01);
    }
    buffer.ReadS8(&m_level);
    buffer.ReadS8(&m_unk05);
    ReadBool(buffer, m_isHost);
}

/** netMatchSetup::Write @ 0x82390808 | size: 0xB8 */
void netMatchSetup::Write(netBitBuffer& buffer) const {
    for (const Player& player : m_players) {
        buffer.AppendSigned(player.m_character, 8);
        buffer.AppendSigned(player.m_unk01, 8);
    }
    buffer.AppendSigned(m_level, 8);
    buffer.AppendSigned(m_unk05, 8);
    buffer.AppendBool(m_isHost);
}

// ── netMatchState ───────────────────────────────────────────────────────────

/** netMatchState::Read @ 0x82100640 | size: 0x220 */
void netMatchState::Read(netBitBuffer& buffer) {
    ReadS8AsInt(buffer, m_points[0]);
    ReadS8AsInt(buffer, m_points[1]);
    ReadS8AsInt(buffer, m_unk08);
    ReadS8AsInt(buffer, m_unk0C);
    int16_t servesThisGame = 0;
    buffer.ReadS16(&servesThisGame);
    m_servesThisGame = servesThisGame;
    ReadS8AsInt(buffer, m_unk14);
    ReadS8AsInt(buffer, m_games[0]);
    ReadS8AsInt(buffer, m_games[1]);
    for (int32_t& value : m_unk20) {
        ReadS8AsInt(buffer, value);
    }
    for (int32_t& value : m_unk40) {
        ReadS8AsInt(buffer, value);
    }
    ReadBool(buffer, m_unk60);
    ReadBool(buffer, m_unk61);
    ReadBool(buffer, m_unk62);
    ReadS8AsInt(buffer, m_unk64);
    ReadBool(buffer, m_unk68);
}

/** netMatchState::Write @ 0x82100860 | size: 0x318 */
void netMatchState::Write(netBitBuffer& buffer) const {
    const auto writeS8 = [&buffer](int32_t value) {
        buffer.AppendSigned(static_cast<int8_t>(value), 8);
    };
    writeS8(m_points[0]);
    writeS8(m_points[1]);
    writeS8(m_unk08);
    writeS8(m_unk0C);
    buffer.AppendSigned(static_cast<int16_t>(m_servesThisGame), 16);
    writeS8(m_unk14);
    writeS8(m_games[0]);
    writeS8(m_games[1]);
    for (int32_t value : m_unk20) {
        writeS8(value);
    }
    for (int32_t value : m_unk40) {
        writeS8(value);
    }
    buffer.AppendBool(m_unk60);
    buffer.AppendBool(m_unk61);
    buffer.AppendBool(m_unk62);
    writeS8(m_unk64);
    buffer.AppendBool(m_unk68);
}

// ── netScoreEvent ───────────────────────────────────────────────────────────

/** netScoreEvent::Read @ 0x82390608 | size: 0x13C */
void netScoreEvent::Read(netBitBuffer& buffer) {
    buffer.ReadU8(&m_pointWinner, 8);
    buffer.ReadU8(&m_points[0], 8);
    buffer.ReadU8(&m_points[1], 8);
    buffer.ReadS32(&m_unk00, 32);
    ReadBool(buffer, m_isTimeExpired);
    ReadBool(buffer, m_isLet);
    ReadBool(buffer, m_isReplayChosen);
    ReadBool(buffer, m_isEmoteChosen);
    buffer.ReadS8(&m_emotePlayer);
    buffer.ReadFloat(&m_postPointDelay);
}

void netScoreEvent::Write(netBitBuffer& buffer) const {
    buffer.AppendUnsigned(m_pointWinner, 8);
    buffer.AppendUnsigned(m_points[0], 8);
    buffer.AppendUnsigned(m_points[1], 8);
    buffer.AppendSigned(m_unk00, 32);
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
                          int32_t unk28, int32_t character, int32_t variation) {
    m_gamer = gamer;
    int length = 0;
    while (length < static_cast<int>(sizeof(m_name)) - 1 && name[length] != '\0') {
        m_name[length] = name[length];
        ++length;
    }
    m_name[length] = '\0';
    m_unk28 = unk28;
    m_character = character;
    m_variation = variation;
}

void netPlayerCache::Read(netBitBuffer& buffer) {
    m_playerCount = 0;
    uint32_t received = 0;
    buffer.ReadU32(&received, 8);
    for (; received != 0; --received) {
        netGamerId gamer;
        char name[16] = {};
        int32_t unk28 = 0;
        int32_t character = 0;
        int32_t variation = 0;
        buffer.ReadBytes(&gamer, sizeof(gamer));
        buffer.ReadString(name);
        buffer.ReadS32(&unk28, 8);
        buffer.ReadS32(&character, 8);
        buffer.ReadS32(&variation, 8);
        if (m_playerCount < kMaxPlayers) {
            m_players[m_playerCount++].Set(gamer, name, unk28, character, variation);
        } else {
            nop_8240E6D0("Gamer cache is full! Could not add '%s'.", name);
        }
    }
}

void netPlayerCache::Write(netBitBuffer& buffer) const {
    buffer.AppendUnsigned(static_cast<uint32_t>(m_playerCount), 8);
    for (int index = 0; index < m_playerCount; ++index) {
        const netCachedPlayer& player = m_players[index];
        buffer.AppendBytes(&player.m_gamer, sizeof(player.m_gamer));
        buffer.AppendString(player.m_name);
        buffer.AppendSigned(player.m_unk28, 8);
        buffer.AppendSigned(player.m_character, 8);
        buffer.AppendSigned(player.m_variation, 8);
    }
}

/** netPlayerCache::CopyFrom @ 0x823B3540 | size: 0xA0 */
void netPlayerCache::CopyFrom(const netPlayerCache& other) {
    m_playerCount = 0;
    for (int i = 0; i < other.m_playerCount; ++i) {
        if (m_playerCount < kMaxPlayers) {
            m_players[m_playerCount++] = other.m_players[i];
        } else {
            nop_8240E6D0("Gamer cache is full! Could not add '%s'.", other.m_players[i].m_name);
        }
    }
}

// ── netCallback ─────────────────────────────────────────────────────────────

/** netCallback::Invoke @ 0x8225FFF8 | size: 0xDC */
void netCallback::Invoke(void* event) const {
    using Function0 = void (*)();
    using Function1 = void (*)(void*);
    using Function2 = void (*)(void*, void*);
    using Function3 = void (*)(void*, void*, void*);

    if (m_object != nullptr) {
        switch (m_kind) {
        case kPlain:                reinterpret_cast<Function1>(m_function)(m_object); break;
        case kWithArgument:         reinterpret_cast<Function2>(m_function)(m_object, m_argument); break;
        case kWithArgumentAndEvent: reinterpret_cast<Function3>(m_function)(m_object, m_argument, event); break;
        case kWithEvent:            reinterpret_cast<Function2>(m_function)(m_object, event); break;
        default: break;
        }
        return;
    }
    switch (m_kind) {
    case kPlain:                reinterpret_cast<Function0>(m_function)(); break;
    case kWithArgument:         reinterpret_cast<Function1>(m_function)(m_argument); break;
    case kWithArgumentAndEvent: reinterpret_cast<Function2>(m_function)(m_argument, event); break;
    case kWithEvent:            reinterpret_cast<Function1>(m_function)(event); break;
    default: break;
    }
}
