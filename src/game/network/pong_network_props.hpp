/**
 * pong_network_props.hpp — memory for the balls and paddles of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Not network code; it belongs to the player data (src/game/data) and to the
 * paddle (src/game/ball).
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"

class pongPaddle;

/**
 * plrPropMgr — vtable @ 0x820717C4
 *
 * Read from the XML element "plrPropMgr". Reserves the memory the models of the
 * ball and of the two paddles are loaded into.
 */
struct plrPropMgr : xmlDataNode {
    static constexpr int kPaddleCount = 2;

    int32_t           m_ballBufferSize = 0;               // +0x10
    int32_t           m_paddleBufferSize = 0;             // +0x14
    void*             m_pBallBuffer = nullptr;            // +0x18
    void*             m_pPaddleBuffers[kPaddleCount] = {};   // +0x1C
    pongPaddle*       m_pPaddles[kPaddleCount] = {};      // +0x24  inside the buffers
    int32_t           m_paddleCharacters[kPaddleCount] = {-1, -1};   // +0x2C  whose paddles they are, -1 for none

    static xmlDataNode* Create();                   // @ 0x823D4678

    ~plrPropMgr() override;                         // [0]  @ 0x823D45C0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x823D4630
    void RegisterFields() override;                 // [21] @ 0x823D4730
    const char* GetTypeName() const override;       // [22] @ 0x823D4668 (was GetKey)
    virtual void Initialize();                      // [23] @ 0x823D47A0 (was AllocateBuffers)
    virtual void Terminate();                       // [24] @ 0x823D47F8 (was FreeBuffers)
    virtual void Reset();                           // [25] @ 0x823D4860 (was ResetPaddles)

    /** Loads the paddle of a character for a player, unless he has it already. @ 0x823D4930 */
    void LoadPaddle(int slot, int character);
    /** File of the paddle of a character. @ 0x823D48A0 */
    void GetPaddleName(int character, const char** outName) const;
};

extern plrPropMgr* g_pPlrPropMgr;   // @ 0x826066C0
