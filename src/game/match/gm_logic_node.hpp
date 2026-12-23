/**
 * gm_logic_node.hpp — gmLogicNode, the owner of the rules of all kinds of match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "gm_logic.hpp"
#include "pong_context.hpp"

/**
 * gmLogicNode — vtables @ 0x82030154 and, for the messages, 0x820301DC, 0x20 bytes
 *
 * A node of the scene that the game data names. It has the three logics and passes
 * everything on to the one that the match needs, which is also at 0x8260639C.
 */
class gmLogicNode : public xmlDataNode, public pongMessageSink {
public:
    // The destructor is that of the bases.  [0] @ 0x82101758; through pongMessageSink 0x82101F08
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x82101E00
    void RegisterFields() override {}                       // [21]
    const char* GetTypeName() const override { return "gmLogicNode"; }  // [22] @ 0x82101E38
    /** Creates the object for the reader of game data. @ 0x82101E48 */
    static xmlNode* CreateObject();

    virtual void Initialize();                              // [23] @ 0x821017D0
    virtual void Terminate();                               // [24] @ 0x82101A50
    virtual void Reset();                                   // [25] @ 0x82101AD0
    virtual void Update();                                  // [27] @ 0x82101AE8
    virtual void Draw();                                    // [29] @ 0x82101B18
    virtual void DrawDebug();                               // [30] @ 0x82101B30
    virtual void Abort();                                   // [31] @ 0x82101B00

    void OnMessage(const pongMessage* message) override;    // [1] of the second vtable  @ 0x82101B48

    gmLogic* m_pLogics[GAME_LOGIC_COUNT] = {};              // +0x14  by gameLogicType
};
