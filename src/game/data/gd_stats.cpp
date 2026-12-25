/**
 * gd_stats.cpp — groups of player statistics
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_stats.hpp"

#include <cfloat>
#include <cmath>
#include <climits>
#include <cstdio>

#include "gd_char_data.hpp"
#include "gd_cr_data.hpp"
#include "gd_options_data.hpp"
#include "ui/localized_text.hpp"

namespace {

const int kCircuitCount = 4;
const int kNameSize = 0x20;

// @ 0x8210CB88
int RoundToInt(float value) {
    return static_cast<int>(value < 0.0f ? value - 0.5f : value + 0.5f);
}

// Single precision steps as in the original.
int FloorToInt(float value) {
    return RoundToInt(static_cast<float>(std::floor(static_cast<double>(value))));
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdStatValue
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatValue::ApplyInt @ 0x821F2FC0 | size: 0xB8 */
void gdStatValue::ApplyInt(int operand, int operation) {
    switch (operation) {
    case OP_ADD:
        if (operand > 0 && INT_MAX - m_int < operand) {
            m_int = INT_MAX;
        } else if (operand < 0 && INT_MIN - m_int > operand) {
            m_int = INT_MIN;
        } else {
            m_int += operand;
        }
        break;
    case OP_MAX:
        m_int = m_int > operand ? m_int : operand;
        break;
    case OP_MIN:
        m_int = m_int < operand ? m_int : operand;
        break;
    case OP_SET:
        m_int = operand;
        break;
    }
}

/**
 * gdStatValue::ApplyFloatCase @ 0x821F3078 | size: 0xB8
 *
 * Takes the operation less OP_ADD, and does not check it: the callers do.
 * Its jump table (0x821F3090) has the cases OP_MAX at 0x821F3100, OP_MIN at 0x821F3114 and OP_SET at 0x821F3128,
 * which are not functions of their own.
 */
void gdStatValue::ApplyFloatCase(float operand, int operationIndex) {
    switch (operationIndex + OP_ADD) {
    case OP_ADD:
        if (operand > 0.0f && FLT_MAX - m_float < operand) {
            m_float = FLT_MAX;
        } else if (operand < 0.0f && -FLT_MAX - m_float > operand) {
            m_float = -FLT_MAX;
        } else {
            m_float += operand;
        }
        break;
    case OP_MAX:
        m_float = m_float - operand >= 0.0f ? m_float : operand;
        break;
    case OP_MIN:
        m_float = m_float - operand >= 0.0f ? operand : m_float;
        break;
    case OP_SET:
        m_float = operand;
        break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsGroup
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsGroup::GetText @ 0x822193F0 | size: 0x4C */
void gdStatsGroup::GetText(char* text, int textSize, int index) {
    FormatValue(text, textSize, GetValue(index), STAT_FORMAT_NUMBER);
}

/** gdStatsGroup::FormatValue @ 0x821F3130 | size: 0x368 */
void gdStatsGroup::FormatValue(char* text, int textSize, const gdStatValue* value, int format) {
    char name[kNameSize];

    switch (format) {
    case STAT_FORMAT_TIME: {
        const int totalSeconds = RoundToInt(value->m_float);
        const int days = FloorToInt(static_cast<float>(totalSeconds) * (1.0f / 86400.0f));
        int rest = totalSeconds - days * 86400;
        const int hours = FloorToInt(static_cast<float>(rest) * (1.0f / 3600.0f));
        rest -= hours * 3600;
        const int minutes = FloorToInt(static_cast<float>(rest) * (1.0f / 60.0f));
        const int seconds = rest - minutes * 60;

        if (days > 0) {
            CopyLocalizedText(days == 1 ? "stxt_stats_day" : "stxt_stats_days", name, sizeof(name));
            snprintf(text, textSize, "%d %s, %d:%.2d:%.2d", days, name, hours, minutes, seconds);
        } else if (hours > 0) {
            snprintf(text, textSize, "%d:%.2d:%.2d", hours, minutes, seconds);
        } else {
            snprintf(text, textSize, "%.2d:%.2d", minutes, seconds);
        }
        return;
    }

    case STAT_FORMAT_SPEED: {
        const bool metric = g_pOptionsData->m_values.m_language != gdOptionsValues::LANGUAGE_ENGLISH;   // only in English mph
        const float speed = value->m_float * (metric ? 3.6f : 2.237f);
        CopyLocalizedText("stxt_stats_speed", name, sizeof(name));
        snprintf(text, textSize, "%.2f %s", speed, name);
        return;
    }

    case STAT_FORMAT_CHARACTER: {
        const int character = value->m_int;
        if (character >= 0 && character < g_pCharDataMgr->m_count) {
            snprintf(name, sizeof(name), "name_%s",
                     g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0]);
            CopyLocalizedText(name, text, textSize);
        } else {
            CopyLocalizedText("stxt_stats_none", text, textSize);
        }
        return;
    }

    case STAT_FORMAT_CIRCUIT:
        if (value->m_int >= 0 && value->m_int < kCircuitCount) {
            snprintf(name, sizeof(name), "circuit_%d", value->m_int);
            CopyLocalizedText(name, text, textSize);
        } else {
            CopyLocalizedText("stxt_stats_none", text, textSize);
        }
        return;
    }

    if (value->m_type == gdStatValue::TYPE_INT) {
        snprintf(text, textSize, "%d", value->m_int);
    } else if (value->m_type == gdStatValue::TYPE_FLOAT) {
        snprintf(text, textSize, "%.2f", value->m_float);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsGame
// ─────────────────────────────────────────────────────────────────────────────

gdStatsGame::gdStatsGame() {
    m_values[VALUE_RALLY_START] = gdStatValue(0.0f);
    Reset();
}

/** gdStatsGame::Reset @ 0x821F2DD8 | size: 0xF8. The original resets values 3 and 4 twice. */
void gdStatsGame::Reset() {
    ResetValues();
    m_serveCount = 0;
    m_hitCount = 0;
}

/** gdStatsGame::AddServeResult @ 0x821F2EE0 | size: 0x60 */
void gdStatsGame::AddServeResult(ServeResult result) {
    if (m_serveCount == kMaxServes - 1) {
        --m_serveCount;
    }
    for (int i = m_serveCount; i > 0; --i) {
        m_serveResults[i] = m_serveResults[i - 1];
    }
    ++m_serveCount;
    m_serveResults[0] = result;
}

/** gdStatsGame::AddHit @ 0x821F2F40 | size: 0x80 */
gdStatsGame::Hit& gdStatsGame::AddHit() {
    if (m_hitCount == kMaxHits - 1) {
        --m_hitCount;
    }
    for (int i = m_hitCount; i > 0; --i) {
        m_hits[i] = m_hits[i - 1];
    }
    ++m_hitCount;
    return m_hits[0];
}

/** gdStatsGame::GetName @ 0x821F2D80 | size: 0xC */
const char* gdStatsGame::GetName() const {
    return "Game";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsMatch
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsMatch::gdStatsMatch @ 0x822190E0 | size: 0x19C */
gdStatsMatch::gdStatsMatch() {
    Reset();
}

/** gdStatsMatch::Reset @ 0x82219280 | size: 0x168 */
void gdStatsMatch::Reset() {
    ResetValues();
}

/** gdStatsMatch::GetName @ 0x822190D0 | size: 0xC */
const char* gdStatsMatch::GetName() const {
    return "Match";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOfflineCharacter
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsOfflineCharacter::gdStatsOfflineCharacter @ 0x82218A28 | size: 0x140 */
gdStatsOfflineCharacter::gdStatsOfflineCharacter() {
    const int characterCount = g_pCharDataMgr->m_count;
    m_pCharacters = characterCount != 0 ? new CharacterValues[characterCount] : nullptr;
    m_characterCapacity = static_cast<uint16_t>(characterCount);
    for (int character = 0; character < characterCount; ++character) {
        for (gdStatValue& value : m_pCharacters[m_characterCount]) {
            value = gdStatValue(0);
        }
        ++m_characterCount;
    }
    Reset();
}

/** gdStatsOfflineCharacter::~gdStatsOfflineCharacter @ 0x82218B68 | size: 0x6C */
gdStatsOfflineCharacter::~gdStatsOfflineCharacter() {
    if (m_characterCapacity != 0) {
        ::operator delete(m_pCharacters);
    }
}

/** gdStatsOfflineCharacter::Reset @ 0x82218BD8 | size: 0x1A4 */
void gdStatsOfflineCharacter::Reset() {
    for (int character = 0; character < m_characterCount; ++character) {
        for (gdStatValue& value : m_pCharacters[character]) {
            value.Reset();
        }
        // Value 3 holds a circuit index; -1 means none.
        m_pCharacters[character][3].ApplyInt(-1, gdStatValue::OP_SET);
    }
}

/** gdStatsOfflineCharacter::GetName @ 0x82218A18 | size: 0xC */
const char* gdStatsOfflineCharacter::GetName() const {
    return "Offline Character";
}

/** gdStatsOfflineCharacter::GetValue @ 0x82218D80 | size: 0x5C. */
gdStatValue* gdStatsOfflineCharacter::GetValue(int index) {
    return &m_pCharacters[GetCharacter(index)][index % VALUES_PER_CHARACTER];
}

const gdStatValue* gdStatsOfflineCharacter::GetValue(int index) const {
    return &m_pCharacters[GetCharacter(index)][index % VALUES_PER_CHARACTER];
}

/** gdStatsOfflineCharacter::GetCharacter @ 0x82218E60 | size: 0x98 */
int gdStatsOfflineCharacter::GetCharacter(int index) const {
    return FloorToInt(static_cast<float>(index) * (1.0f / VALUES_PER_CHARACTER));
}

/** gdStatsOfflineCharacter::GetValueCount @ 0x82218DE0 | size: 0xC */
int gdStatsOfflineCharacter::GetValueCount() const {
    return m_characterCount * VALUES_PER_CHARACTER;
}

/** gdStatsOfflineCharacter::GetText @ 0x82218DF0 | size: 0x70 */
void gdStatsOfflineCharacter::GetText(char* text, int textSize, int index) {
    const int format = index % VALUES_PER_CHARACTER == 3 ? STAT_FORMAT_CIRCUIT : STAT_FORMAT_NUMBER;
    FormatValue(text, textSize, GetValue(index), format);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOfflineCircuit
// ─────────────────────────────────────────────────────────────────────────────

gdStatsOfflineCircuit::gdStatsOfflineCircuit() {
    for (int circuit = 0; circuit < kCircuitCount; ++circuit) {
        m_values[circuit * VALUES_PER_CIRCUIT + VALUE_BEST_TIME] = gdStatValue(0.0f);
    }
    Reset();
}

/** gdStatsOfflineCircuit::Reset @ 0x82218F08 | size: 0x68 */
void gdStatsOfflineCircuit::Reset() {
    ResetValues();
}

/** gdStatsOfflineCircuit::GetName @ 0x82218EF8 | size: 0xC */
const char* gdStatsOfflineCircuit::GetName() const {
    return "Offline Circuit";
}

/**
 * gdStatsOfflineCircuit::GetValue @ 0x82218F70 | size: 0x5C
 *
 * It splits the index into circuit and value and puts them together again, which gives the index back.
 */
gdStatValue* gdStatsOfflineCircuit::GetValue(int index) {
    return &m_values[GetCircuit(index) * VALUES_PER_CIRCUIT + index % VALUES_PER_CIRCUIT];
}

const gdStatValue* gdStatsOfflineCircuit::GetValue(int index) const {
    return &m_values[GetCircuit(index) * VALUES_PER_CIRCUIT + index % VALUES_PER_CIRCUIT];
}

/** gdStatsOfflineCircuit::GetCircuit @ 0x82219040 | size: 0x90 */
int gdStatsOfflineCircuit::GetCircuit(int index) const {
    return FloorToInt(static_cast<float>(index) * (1.0f / VALUES_PER_CIRCUIT));
}

/** gdStatsOfflineCircuit::GetText @ 0x82218FD0 | size: 0x70 */
void gdStatsOfflineCircuit::GetText(char* text, int textSize, int index) {
    const int format = index % VALUES_PER_CIRCUIT == 1 ? STAT_FORMAT_TIME : STAT_FORMAT_NUMBER;
    FormatValue(text, textSize, GetValue(index), format);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOfflineGeneral
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsOfflineGeneral::gdStatsOfflineGeneral @ 0x8221CB60 | size: 0x1E0 */
gdStatsOfflineGeneral::gdStatsOfflineGeneral() {
    m_values[VALUE_PLAY_TIME] = gdStatValue(0.0f);
    m_values[VALUE_FASTEST_HIT] = gdStatValue(0.0f);
    m_values[VALUE_PLAY_TIME_ON_FIRE] = gdStatValue(0.0f);
    Reset();
}

/** gdStatsOfflineGeneral::Reset @ 0x8221CD40 | size: 0xB4 */
void gdStatsOfflineGeneral::Reset() {
    ResetValues();
    // Values 30 to 32 hold character indices; -1 means none.
    m_values[30].ApplyInt(-1, gdStatValue::OP_SET);
    m_values[31].ApplyInt(-1, gdStatValue::OP_SET);
    m_values[32].ApplyInt(-1, gdStatValue::OP_SET);
}

/** gdStatsOfflineGeneral::GetName @ 0x8221CB50 | size: 0xC */
const char* gdStatsOfflineGeneral::GetName() const {
    return "Offline General";
}

/** gdStatsOfflineGeneral::GetText @ 0x8221CE00 | size: 0x110 */
void gdStatsOfflineGeneral::GetText(char* text, int textSize, int index) {
    int format = STAT_FORMAT_NUMBER;
    switch (index) {
    case 0:
    case 23:
        format = STAT_FORMAT_TIME;
        break;
    case 4:
        format = STAT_FORMAT_SPEED;
        break;
    case 30:
    case 31:
    case 32:
        format = STAT_FORMAT_CHARACTER;
        break;
    }
    FormatValue(text, textSize, GetValue(index), format);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOfflineHumanCPU
// ─────────────────────────────────────────────────────────────────────────────

/** gdStatsOfflineHumanCPU::gdStatsOfflineHumanCPU @ 0x8221CF20 | size: 0x9C */
gdStatsOfflineHumanCPU::gdStatsOfflineHumanCPU() {
    m_values[VALUE_LONGEST_RALLY_TIME] = gdStatValue(0.0f);
    m_values[VALUE_AVERAGE_MARGIN] = gdStatValue(0.0f);
    Reset();
}

/** gdStatsOfflineHumanCPU::Reset @ 0x8221CFC0 | size: 0x148 */
void gdStatsOfflineHumanCPU::Reset() {
    ResetValues();
}

/** gdStatsOfflineHumanCPU::GetName @ 0x8221CF10 | size: 0xC */
const char* gdStatsOfflineHumanCPU::GetName() const {
    return "Offline Human/CPU";
}

/** gdStatsOfflineHumanCPU::GetText @ 0x8221D108 | size: 0x60 */
void gdStatsOfflineHumanCPU::GetText(char* text, int textSize, int index) {
    FormatValue(text, textSize, GetValue(index), index == 3 ? STAT_FORMAT_TIME : STAT_FORMAT_NUMBER);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOfflineSession
// ─────────────────────────────────────────────────────────────────────────────

gdStatsOfflineSession::gdStatsOfflineSession() {
    Reset();
}

/** gdStatsOfflineSession::Reset @ 0x8221D2D0 | size: 0x90 */
void gdStatsOfflineSession::Reset() {
    ResetValues();
}

/** gdStatsOfflineSession::GetName @ 0x8221D2C0 | size: 0xC */
const char* gdStatsOfflineSession::GetName() const {
    return "Offline Session";
}

// ─────────────────────────────────────────────────────────────────────────────
// gdStatsOnlineGeneral
// ─────────────────────────────────────────────────────────────────────────────

gdStatsOnlineGeneral::gdStatsOnlineGeneral() {
    m_values[VALUE_PLAY_TIME] = gdStatValue(0.0f);
    Reset();
}

/** gdStatsOnlineGeneral::Reset @ 0x8221D178 | size: 0xF0 */
void gdStatsOnlineGeneral::Reset() {
    ResetValues();
}

/** gdStatsOnlineGeneral::GetName @ 0x8221D168 | size: 0xC */
const char* gdStatsOnlineGeneral::GetName() const {
    return "Online General";
}

/** gdStatsOnlineGeneral::GetText @ 0x8221D268 | size: 0x54 */
void gdStatsOnlineGeneral::GetText(char* text, int textSize, int index) {
    FormatValue(text, textSize, GetValue(index), index == 0 ? STAT_FORMAT_TIME : STAT_FORMAT_NUMBER);
}
