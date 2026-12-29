/**
 * pong_net_message.cpp — messages sent by one player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_message.hpp"

#include "game/network/pong_net_game_access.hpp"

/**
 * Read @ 0x823B5FE0 | size: 0x68
 *
 * The linker merged this function of both classes with the ones of
 * JunkSwingStartedMessage; the same goes for Write.
 */
void PlayerTimedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU8(&m_playerIndex, 8);
    CheckPlayerIndex(m_playerIndex);
}

/** Write @ 0x823BA5F0 | size: 0x50 */
void PlayerTimedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_playerIndex, 8);
}

/** PlayerTimedMessage::Set @ 0x823B5FD0 | size: 0xC */
void PlayerTimedMessage::Set(uint8_t playerIndex, float time) {
    m_time = time;
    m_playerIndex = playerIndex;
}

void PlayerActionMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    buffer.ReadU8(&m_playerIndex, 8);
    CheckPlayerIndex(m_playerIndex);
}

void PlayerActionMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    buffer.AppendUnsigned(m_playerIndex, 8);
}

/** PlayerActionMessage::Set @ 0x823B86E8 | size: 0x38 */
void PlayerActionMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_time = GetFrameTime();
}
