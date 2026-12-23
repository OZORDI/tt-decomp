/**
 * replay_director.hpp — tells the replay manager what happens in a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "../data/xml_data_node.hpp"
#include "../match/pong_context.hpp"
#include "gd_timeline.hpp"

/**
 * pongCSReplayDirector — vtables @ 0x8207907C and 0x82079100 (+0x10), 0x1C bytes
 *
 * Turns the messages of the game into events of the replay's timeline, by which the cameras of a replay are chosen,
 * and marks the end of a point that is worth showing again.
 */
class pongCSReplayDirector : public xmlDataNode, public pongMessageSink {
public:
    ~pongCSReplayDirector() override = default;           // [0]  @ 0x824222C8; through the second vtable 0x82423D90
    bool IsType(uint32_t typeId) const override;          // [20] @ 0x82422460
    void RegisterFields() override {}                     // [21]
    const char* GetTypeName() const override;             // [22] @ 0x824223B0
    virtual void Create();                                // [23] @ 0x82422340
    virtual void Destroy();                               // [24] @ 0x82422398
    /** Creates the object for the reader of game data. @ 0x824223C0 */
    static xmlNode* CreateObject();

    void OnMessage(const pongMessage* pMessage) override;    // [1] of the second vtable  @ 0x82422498

    int32_t m_rallyCount = 0;                             // +0x14
    int32_t m_lastHitter = -1;                            // +0x18  who hit the ball last, by side of the table

private:
    // Expanded inline in the original.
    void MarkSegment();
    void RecordEvent(const pongMessage& message);
    void RecordSwing(int32_t playerId);
    void RecordBeyondTable();
    gdEvent* AddEvent() const;
};
