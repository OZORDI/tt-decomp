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
void netStream_ReadU64(void* output, void* client);        // @ 0x823CEA98 — older name of netClockTime::Read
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

/** BallHitData::Print @ 0x821D5AD8 | size: 0x398 */
void netBallHitData::Print() const {
    static const char* const kHitZoneNames[] = {        // @ 0x825C7620
    "Push", "FH", "FH_Lunge", "FH_LungeFar", "FH_Slam", "FH_Scoop", "FH_OTT", "FH_SOT",
    "FH_JIT", "BH", "BH_Lunge", "BH_LungeFar", "BH_Slam", "BH_Scoop", "BH_OTT", "BH_SOT",
    "BH_JIT", "SoftPush", "SoftMid",
    };
    static const char* const kSwingTypeNames[] = {      // @ 0x825C766C
        "None", "Serve", "SoftServe", "Soft", "Block", "Normal", "Special", "Slam", "ITZSlam",
        "ITZ_Partial", "ITZ_Full", "ITZ_Max",
    };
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
 *
 * The assignment is a separate function in the original (0x821E6470). It copies
 * every field but not the padding, and only three components of m_vec00.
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

/**
 * netClockTime::Add @ 0x823CEA38 | size: 0x60, with 0x823CEAF8
 *
 * Moves whole seconds out of the fraction and gives both parts the same sign.
 */
void netClockTime::Add(float seconds) {
    const float sum = seconds + m_fraction;
    const auto wholeSeconds = static_cast<int32_t>(sum);
    m_seconds += wholeSeconds;
    m_fraction = sum - static_cast<float>(wholeSeconds);

    if (m_seconds > 0 && m_fraction < 0.0f) {
        m_fraction += 1.0f;
        --m_seconds;
    } else if (m_seconds < 0 && m_fraction > 0.0f) {
        m_fraction -= 1.0f;
        ++m_seconds;
    }
}

/** netClockTime::Read @ 0x823CEA98 | size: 0x5C — body in net_io_stream_names.cpp */
void netClockTime::Read(netBitBuffer& buffer) {
    netStream_ReadU64(this, &buffer);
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
    buffer.ReadU8(&m_unk04, 8);
    buffer.ReadU8(&m_unk05, 8);
    buffer.ReadU8(&m_unk06, 8);
    buffer.ReadS32(&m_unk00, 32);
    ReadBool(buffer, m_unk07);
    ReadBool(buffer, m_unk08);
    ReadBool(buffer, m_unk09);
    ReadBool(buffer, m_unk0A);
    buffer.ReadS8(&m_unk0B);
    buffer.ReadFloat(&m_unk0C);
}

void netScoreEvent::Write(netBitBuffer& buffer) const {
    buffer.AppendUnsigned(m_unk04, 8);
    buffer.AppendUnsigned(m_unk05, 8);
    buffer.AppendUnsigned(m_unk06, 8);
    buffer.AppendSigned(m_unk00, 32);
    buffer.AppendBool(m_unk07);
    buffer.AppendBool(m_unk08);
    buffer.AppendBool(m_unk09);
    buffer.AppendBool(m_unk0A);
    buffer.AppendSigned(m_unk0B, 8);
    buffer.AppendFloat(m_unk0C);
}

// ── gamer cache ─────────────────────────────────────────────────────────────

/** netCachedPlayer::Set @ 0x823B3F08 | size: 0xD0 */
void netCachedPlayer::Set(const netGamerId& gamer, const char* name,
                          int32_t unk28, int32_t unk2C, int32_t unk30) {
    m_gamer = gamer;
    int length = 0;
    while (length < static_cast<int>(sizeof(m_name)) - 1 && name[length] != '\0') {
        m_name[length] = name[length];
        ++length;
    }
    m_name[length] = '\0';
    m_unk28 = unk28;
    m_unk2C = unk2C;
    m_unk30 = unk30;
}

void netPlayerCache::Read(netBitBuffer& buffer) {
    m_playerCount = 0;
    uint32_t received = 0;
    buffer.ReadU32(&received, 8);
    for (; received != 0; --received) {
        netGamerId gamer;
        char name[16] = {};
        int32_t unk28 = 0;
        int32_t unk2C = 0;
        int32_t unk30 = 0;
        buffer.ReadBytes(&gamer, sizeof(gamer));
        buffer.ReadString(name);
        buffer.ReadS32(&unk28, 8);
        buffer.ReadS32(&unk2C, 8);
        buffer.ReadS32(&unk30, 8);
        if (m_playerCount < kMaxPlayers) {
            m_players[m_playerCount++].Set(gamer, name, unk28, unk2C, unk30);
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
        buffer.AppendSigned(player.m_unk2C, 8);
        buffer.AppendSigned(player.m_unk30, 8);
    }
}

// ── netRoundRobinData ───────────────────────────────────────────────────────

/**
 * netRoundRobinData::Match::Match @ 0x822110F8 | size: 0x64
 *
 * The label and the index are left alone.
 */
netRoundRobinData::Match::Match() {
    for (int side = 0; side < 2; ++side) {
        m_players[side] = -1;
        std::memset(m_scores[side], 0, sizeof(m_scores[side]));
        m_gamesWon[side] = 0;
        m_unk19[side] = 0;
        m_unk1B[side] = 1;
    }
    m_flags &= 0x3F;
}

/** netRoundRobinData::Match::GetScores @ 0x82211200 | size: 0x98 */
void netRoundRobinData::Match::GetScores(int player, int32_t (&scores)[kGamesPerMatch]) const {
    const int8_t* const own = m_scores[FindSide(player)];
    for (int game = 0; game < kGamesPerMatch; ++game) {
        scores[game] = own[game];
    }
}

/** netRoundRobinData::Match::GetGameCount @ 0x82211298 | size: 0x68 */
int netRoundRobinData::Match::GetGameCount() const {
    int count = 0;
    for (int game = 0; game < kGamesPerMatch; ++game) {
        if (m_scores[0][game] <= 0 && m_scores[1][game] <= 0) {
            break;
        }
        ++count;
    }
    return count;
}

void netRoundRobinData::Player::Reset(int8_t index) {
    m_index = index;
    m_unk01 = -1;
    m_rank = -1;
    m_wins = 0;
    m_losses = 0;
    m_ties = 0;
    std::memset(m_unk06, 0, sizeof(m_unk06));
    m_flags &= 0x7F;
}

/** netRoundRobinData::netRoundRobinData @ 0x8220FC20 | size: 0x4BC */
netRoundRobinData::netRoundRobinData() {
    int index = 0;
    for (int round = 0; round < kRoundCount; ++round) {
        for (int match = 0; match < kMatchesPerRound; ++match) {
            Match& entry = m_matches[index];
            char label[8];
            std::snprintf(label, sizeof(label), "%d-%d", round, match);
            int length = 0;
            while (length < 3 && label[length] != '\0') {
                entry.m_label[length] = label[length];
                ++length;
            }
            entry.m_label[length] = '\0';
            entry.m_index = static_cast<int8_t>(index);
            ++index;
        }
    }
    for (int player = 0; player < kPlayerCount; ++player) {
        m_players[player].Reset(static_cast<int8_t>(player));
    }
}

/** netRoundRobinData::~netRoundRobinData @ 0x822100E0 | size: 0x88 */
netRoundRobinData::~netRoundRobinData() {
    for (Player& player : m_players) {
        player.Reset(-1);
    }
    for (Match& match : m_matches) {
        new (&match) Match;
        match.m_label[0] = '\0';
        match.m_index = -1;
    }
}

/** netRoundRobinData::GetWinner @ 0x82210E48 | size: 0xB8 */
int32_t netRoundRobinData::GetWinner() const {
    if (m_currentRound != m_roundCount - 1 || !m_isOver) {
        return -1;
    }
    int32_t candidateCount = 0;
    const Player* winner = nullptr;
    for (int32_t i = 0; i < m_playerCount; i++) {
        if (m_players[i].m_rank == 0) {
            candidateCount++;
            if (winner == nullptr) {
                winner = &m_players[i];
            }
        }
    }
    return candidateCount == 1 ? winner->m_index : -1;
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
