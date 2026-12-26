/**
 * msg_event_handler.cpp — game messages that fire events described in XML
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/msg_event_handler.hpp"
#include "rage/rage_allocator.h"

#include <cstring>
#include <new>

// Makes room for one more pointer in an array and returns its address. The
// second argument is not used. @ 0x822665C0
extern "C" void* atPtrArray_Append(void* pArray, int growBy);

// The broadcast list, see RegisterMessageSink.
extern "C" {
extern uint32_t g_messageSinkCount;      // @ 0x825F3864  number of sinks
extern void*    g_messageSinks[256];     // @ 0x825F3868  the sinks; the original has 64 slots
extern uint32_t g_messageSinkGroups[256];  // @ 0x825F3968  bit n: listens to message group n
extern uint8_t  g_messageSinkTargets[64];  // @ 0x825F3A68
}

namespace {

constexpr uint32_t kTypeMsgEventHandler = 0x825C495C;
constexpr uint32_t kTypeMsgEvent        = 0x825C5800;
constexpr int      kMessageGroupShift   = 11;

}  // namespace

/**
 * UnregisterMessageSink @ 0x8225E8C0 | size: 0xD8
 */
uint32_t UnregisterMessageSink(msgMsgSink* sink) {
    for (uint32_t i = 0; i < g_messageSinkCount; ++i) {
        if (g_messageSinks[i] != sink) {
            continue;
        }
        --g_messageSinkCount;
        if (i < g_messageSinkCount) {
            const uint32_t followers = g_messageSinkCount - i;
            std::memmove(&g_messageSinkTargets[i], &g_messageSinkTargets[i + 1],
                         followers * sizeof(g_messageSinkTargets[0]));
            std::memmove(&g_messageSinkGroups[i], &g_messageSinkGroups[i + 1],
                         followers * sizeof(g_messageSinkGroups[0]));
            std::memmove(&g_messageSinks[i], &g_messageSinks[i + 1], followers * sizeof(g_messageSinks[0]));
        }
        break;
    }
    return g_messageSinkCount;
}

/**
 * msgEventHandler::~msgEventHandler @ 0x8225EB50 | size: 0x80
 * (for the second base at +0x10: 0x8225EE50)
 * The events themselves are children and are deleted by the base class.
 */
msgEventHandler::~msgEventHandler() {
    UnregisterMessageSink(this);
    if (m_eventCapacity != 0) {
        rage_free(m_ppEvents);
    }
}

/**
 * msgEventHandler::Process @ 0x8225EBD0 | size: 0x88
 */
void msgEventHandler::Process(const pongMessage* message) {
    for (int i = 0; i < m_eventCount; ++i) {
        if (m_ppEvents[i]->m_messageId == message->m_id) {
            m_ppEvents[i]->Fire(message);
        }
    }
}

/** msgEventHandler::GetTypeName @ 0x8225EC58 | size: 0x10 */
const char* msgEventHandler::GetTypeName() const {
    return "msgEventHandler";
}

/**
 * msgEventHandler::Create @ 0x8225EC68 | size: 0xA0
 */
msgEventHandler* msgEventHandler::Create() {
    return new (std::nothrow) msgEventHandler;
}

/** msgEventHandler::IsType @ 0x8225ED08 | size: 0x48 */
bool msgEventHandler::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeMsgEventHandler);
}

/**
 * msgEventHandler::PostLoadChildren @ 0x8225ED50 | size: 0x100
 *
 * Collects the events among the children and listens to the message groups they
 * belong to. An event with an unknown message is kept but never fires.
 */
void msgEventHandler::PostLoadChildren() {
    UnregisterMessageSink(this);

    uint32_t groups = 0;
    for (xmlNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (!child->IsType(kTypeMsgEvent)) {
            continue;
        }
        auto* event = static_cast<msgEvent*>(child);
        *static_cast<msgEvent**>(atPtrArray_Append(&m_ppEvents, 16)) = event;
        if (event->m_messageId != 0) {
            groups |= 1u << (event->m_messageId >> kMessageGroupShift);
        }
    }

    if (groups != 0) {
        RegisterMessageSink(this, groups);
    }
}
