/**
 * pong_message_sink.hpp — the sounds for the messages of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../match/pong_context.hpp"

/** audMsgSink, 0x4C bytes  [vtable @ 0x8203C750] */
class audMsgSink : public pongMessageSink {
public:
    audMsgSink();                                          // @ 0x821BE828
    // TODO: OnMessage [1] @ 0x821BEA98 (0x3B44 bytes) and Update @ 0x821C25E0 (0xEF8 bytes) are not decompiled.
    void OnMessage(const pongMessage* pMessage) override;  // [1] @ 0x821BEA98
    void Update();                                         // @ 0x821C25E0

    bool    m_unk04 = true;      // +0x04
    bool    m_unk05[29] = {};    // +0x05
    int32_t m_unk24 = 0;         // +0x24
    int32_t m_unk28 = 0;         // +0x28
    float   m_unk2C[4] = {};     // +0x2C
    float   m_unk3C;             // +0x3C
    float   m_unk40 = 3.0f;      // +0x40
    float   m_unk44;             // +0x44
    float   m_unk48;             // +0x48
};
