/**
 * msg_event_handler.hpp — game messages that fire events described in XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A msgEventHandler element holds a list of events. Each event names a game
 * message and is fired whenever that message is broadcast. gdVibEvent, which
 * shakes the controller, is the only event class found.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"

extern "C" void rage_free(void* block);  // @ 0x820C00C0

/** Base of the events. The original name is known from RTTI. */
struct msgEvent : xmlDataNode {
    char*    m_pMessageName = nullptr;  // +0x10  XML attribute
    uint16_t m_messageId = 0;           // +0x14  0 = the name is unknown

    ~msgEvent() override { rage_free(m_pMessageName); }
    virtual void Fire(const pongMessage* message) = 0;  // [23]
};

/** Vtable @ 0x82050144, that of the message sink @ 0x820501A8. Size 0x1C. */
class msgEventHandler : public xmlDataNode, public pongMessageSink {
public:
    ~msgEventHandler() override;                        // [0]  @ 0x8225EB50
    void PostLoadChildren() override;                   // [3]  @ 0x8225ED50 (was OnChildrenLoaded)
    bool IsType(uint32_t typeId) const override;        // [20] @ 0x8225ED08
    void RegisterFields() override {}                   // [21] empty in the original
    const char* GetTypeName() const override;           // [22] @ 0x8225EC58 (was GetKey)

    void OnMessage(const pongMessage* message) override;  // sink [1] @ 0x8225EBD0

    static msgEventHandler* Create();                   // @ 0x8225EC68

private:
    // pongMessageSink, +0x10
    msgEvent** m_ppEvents = nullptr;  // +0x14  the children that are events
    uint16_t   m_eventCount = 0;      // +0x18
    uint16_t   m_eventCapacity = 0;   // +0x1A
};

/** Removes a sink from the broadcast list; nothing happens if it is not in it. @ 0x8225E8C0 */
void UnregisterMessageSink(pongMessageSink* sink);
