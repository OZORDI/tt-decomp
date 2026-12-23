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

/** The fields of pongPaddle (vtable @ 0x82071678) that are used here. */
struct pongPaddleFields {
    struct Owned {
        virtual ~Owned() = default;          // [0]
    };

    uint8_t m_unk00[0x10];                   // +0x00  the vtable is in front
    Owned*  m_pUnk10 = nullptr;              // +0x10
    alignas(16) float m_matrix[16];          // +0x20
    uint8_t m_unk60[0x40];                   // +0x60
    float   m_frameMatrices[2][16];          // +0xA0  one for each buffered frame
    uint8_t m_unk120;                        // +0x120
    uint8_t m_unk121;                        // +0x121
    uint8_t m_unk122[2];                     // +0x122  one for each buffered frame

    void ReleaseOwned();                     // @ 0x823D4190, destructor without the memory
    void StoreFrameMatrix();                 // [1] @ 0x823D4488
};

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
    pongPaddleFields* m_pPaddles[kPaddleCount] = {};      // +0x24

    ~plrPropMgr() override;                         // [0]  @ 0x823D45C0
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x823D4630
    void RegisterFields() override;                 // [21] @ 0x823D4730
    const char* GetTypeName() const override;       // [22] @ 0x823D4668 (was GetKey)
    virtual void Initialize();                      // [23] @ 0x823D47A0 (was AllocateBuffers)
    virtual void Terminate();                       // [24] @ 0x823D47F8 (was FreeBuffers)
    virtual void Reset();                           // [25] @ 0x823D4860 (was ResetPaddles)
};

extern plrPropMgr* g_pPlrPropMgr;   // @ 0x826066C0
