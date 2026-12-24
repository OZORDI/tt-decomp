/**
 * pong_net_messages_timing.cpp — clock synchronisation messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_timing.hpp"

#include "game/network/pong_net_game_access.hpp"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
extern float g_frameTimer[];                  // @ 0x825CAEB8 — [2] = 1/60, [3] = 60
}

namespace {

float FrameRate() {
    return g_frameTimer[3];
}

} // namespace

// ── MatchTimeSyncMessage ────────────────────────────────────────────────────

/** MatchTimeSyncMessage::Read @ 0x823B70A8 | size: 0x84 */
void MatchTimeSyncMessage::Read(Buffer& buffer) {
    m_requestTime.Read(buffer);
    m_senderTime.Read(buffer);
    buffer.ReadFloat(&m_frameRate);
    buffer.ReadU16(&m_pingMs, 16);
    m_frameRate *= FrameRate();
}

/** MatchTimeSyncMessage::Write @ 0x823B7130 | size: 0x100 */
void MatchTimeSyncMessage::Write(Buffer& buffer) {
    m_requestTime.Write(buffer);
    m_senderTime.Write(buffer);
    buffer.AppendFloat(m_frameRate);
    buffer.AppendUnsigned(m_pingMs, 16);
}

// ── MatchTimeSyncRequestMessage ─────────────────────────────────────────────

/** Read @ 0x823B72E0, shared with SessionTimeSyncRequestMessage */
void MatchTimeSyncRequestMessage::Read(Buffer& buffer) {
    m_requestTime.Read(buffer);
}

/** Write @ 0x823B7928, shared with SessionTimeSyncRequestMessage */
void MatchTimeSyncRequestMessage::Write(Buffer& buffer) {
    m_requestTime.Write(buffer);
}

// ── MatchTimeSyncRequestMessageEx ───────────────────────────────────────────

/** MatchTimeSyncRequestMessageEx::Read @ 0x823B73F0 | size: 0x80 */
void MatchTimeSyncRequestMessageEx::Read(Buffer& buffer) {
    buffer.ReadFloat(&m_frameRate);
    buffer.ReadU16(&m_pingMs, 16);
    m_requestTime.Read(buffer);
    m_frameRate *= FrameRate();
}

/** MatchTimeSyncRequestMessageEx::Write @ 0x823B7470 | size: 0xE8 */
void MatchTimeSyncRequestMessageEx::Write(Buffer& buffer) {
    buffer.AppendFloat(m_frameRate);
    buffer.AppendUnsigned(m_pingMs, 16);
    m_requestTime.Write(buffer);
}

// ── ForceMatchTimeSyncMessage ───────────────────────────────────────────────

/** Read @ 0x823B7AA0, shared with ForceSessionTimeSyncMessage */
void ForceMatchTimeSyncMessage::Read(Buffer& buffer) {
    m_senderTime.Read(buffer);
    buffer.ReadU16(&m_pingMs, 16);
}

/** Write @ 0x823B7AF0, shared with ForceSessionTimeSyncMessage */
void ForceMatchTimeSyncMessage::Write(Buffer& buffer) {
    m_senderTime.Write(buffer);
    buffer.AppendUnsigned(m_pingMs, 16);
}

/** ForceMatchTimeSyncMessage::Print @ 0x823B7608 | size: 0x34 */
void ForceMatchTimeSyncMessage::Print() {
    rage_DebugLog("ForceMatchTimeSyncMessage %s", pongnet::FormatClockTime(m_senderTime));
}

// ── SessionTimeSyncMessage ──────────────────────────────────────────────────

/** SessionTimeSyncMessage::Read @ 0x823B7728 | size: 0x54 */
void SessionTimeSyncMessage::Read(Buffer& buffer) {
    m_requestTime.Read(buffer);
    m_senderTime.Read(buffer);
    buffer.ReadU16(&m_pingMs, 16);
}

/** SessionTimeSyncMessage::Write @ 0x823B7780 | size: 0xF8 */
void SessionTimeSyncMessage::Write(Buffer& buffer) {
    m_requestTime.Write(buffer);
    m_senderTime.Write(buffer);
    buffer.AppendUnsigned(m_pingMs, 16);
}

// ── SessionTimeSyncRequestMessage ───────────────────────────────────────────

void SessionTimeSyncRequestMessage::Read(Buffer& buffer) {
    m_requestTime.Read(buffer);
}

void SessionTimeSyncRequestMessage::Write(Buffer& buffer) {
    m_requestTime.Write(buffer);
}

// ── ForceSessionTimeSyncMessage ─────────────────────────────────────────────

void ForceSessionTimeSyncMessage::Read(Buffer& buffer) {
    m_senderTime.Read(buffer);
    buffer.ReadU16(&m_pingMs, 16);
}

void ForceSessionTimeSyncMessage::Write(Buffer& buffer) {
    m_senderTime.Write(buffer);
    buffer.AppendUnsigned(m_pingMs, 16);
}

/** ForceSessionTimeSyncMessage::Print @ 0x823B7B50 | size: 0x34 */
void ForceSessionTimeSyncMessage::Print() {
    rage_DebugLog("ForceSessionTimeSyncMessage %s", pongnet::FormatClockTime(m_senderTime));
}

// ── TimedGameUpdateTimerMessage ─────────────────────────────────────────────

/** TimedGameUpdateTimerMessage::Read @ 0x823B7C00 | size: 0x68 */
void TimedGameUpdateTimerMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadFloat(&m_unk08);
}

/** TimedGameUpdateTimerMessage::Write @ 0x823B7C68 | size: 0x4C */
void TimedGameUpdateTimerMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendFloat(m_unk08);
}
