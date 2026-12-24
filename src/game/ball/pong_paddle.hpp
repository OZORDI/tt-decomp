/**
 * pong_paddle.hpp — the paddle in the hand of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "game/pong_draw_bucket.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/misc/rage_cm_types.hpp"

class pongDrawable;

/** Loaded from a resource file, see plrPropMgr. 0x130 bytes. [vtable @ 0x82071678] */
class pongPaddle : public pongRenderable {
public:
    static constexpr int kFrameCount = 2;

    /** For an object in a resource file. Inlined in the original. */
    explicit pongPaddle(const rage::ResourceMap& map);

    void Render(int bucket) override;    // [0] @ 0x823D4208
    /** Keeps the place for the frame that is being filled. */
    void SaveDrawData() override;           // [1] @ 0x823D4488
    virtual ~pongPaddle();             // [2] @ 0x823D4140, body @ 0x823D4190

    /** Loads a paddle into the buffer; null if there is no such file. @ 0x823D4A88 */
    static pongPaddle* Load(void* buffer, int32_t bufferSize, const char* name, int32_t version);

    /** @param isFrontEnd it is drawn even if it is hidden. @ 0x823D44E0 */
    void AddToBuckets(bool isFrontEnd);

    pongDrawable*    m_pDrawable;                       // +0x10
    alignas(16) rage::cmMatrix34 m_matrix;              // +0x20
    rage::cmMatrix34 m_previousMatrix;                  // +0x60  where it was last drawn
    std::array<rage::cmMatrix34, kFrameCount> m_frameMatrices;   // +0xA0
    uint8_t          m_isVisible;                       // +0x120
    uint8_t          m_isSilhouette;                    // +0x121
    uint8_t          m_hasJumped[kFrameCount];          // +0x122  no motion blur in this frame
};
static_assert(sizeof(void*) != 4 || offsetof(pongPaddle, m_matrix) == 0x20, "pongPaddle layout");
static_assert(sizeof(void*) != 4 || offsetof(pongPaddle, m_hasJumped) == 0x122, "pongPaddle layout");
