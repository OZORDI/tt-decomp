/**
 * pong_network_props.cpp — memory for the balls and paddles of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_props.hpp"

#include <algorithm>

extern uint32_t g_phFrameIndex;                                    // @ 0x826065DC, frame being updated
void* game_8FB0(int32_t size);                                     // @ 0x820F8FB0, physical memory
void rage_UntrackMemory(void* memory);                             // @ 0x820F8EE8 (was datResourceMgr_RemoveEntry)
extern "C" void sysMemAllocator_PlatformFree(void* memory, unsigned int flags);   // @ 0x82566C20

plrPropMgr* g_pPlrPropMgr = nullptr;

// ── pongPaddle ──────────────────────────────────────────────────────────────

/** @ 0x823D4190 | size: 0x78. The deleting destructor in slot 2 is 0x823D4140. */
void pongPaddleFields::ReleaseOwned() {
    delete m_pUnk10;
    m_pUnk10 = nullptr;
}

/** @ 0x823D4488 | size: 0x54 */
void pongPaddleFields::StoreFrameMatrix() {
    std::copy_n(m_matrix, 16, m_frameMatrices[g_phFrameIndex]);
}

// ── plrPropMgr ──────────────────────────────────────────────────────────────

/** plrPropMgr::~plrPropMgr @ 0x823D45C0 | size: 0x70 */
plrPropMgr::~plrPropMgr() {
    plrPropMgr::Terminate();
}

/** plrPropMgr::IsType @ 0x823D4630 | size: 0x38 */
bool plrPropMgr::IsType(uint32_t typeId) const {
    constexpr uint32_t kOwnType = 0x825C2D7C;
    constexpr uint32_t kBaseType = 0x825C93D0;
    return typeId == kOwnType || typeId == kBaseType;
}

/** plrPropMgr::RegisterFields @ 0x823D4730 | size: 0x6C */
void plrPropMgr::RegisterFields() {
    RegisterSerializedField(this, "BallBufferSize", &m_ballBufferSize, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "PaddleBufferSize", &m_paddleBufferSize, &g_xmlType_Int, 0);
}

/** plrPropMgr::GetTypeName @ 0x823D4668 | size: 0xC */
const char* plrPropMgr::GetTypeName() const {
    return "plrPropMgr";
}

/** plrPropMgr::Initialize @ 0x823D47A0 | size: 0x58 */
void plrPropMgr::Initialize() {
    m_pBallBuffer = game_8FB0(m_ballBufferSize);
    for (void*& buffer : m_pPaddleBuffers) {
        buffer = game_8FB0(m_paddleBufferSize);
    }
    g_pPlrPropMgr = this;
}

static void FreeBuffer(void*& buffer) {
    constexpr unsigned int kPhysicalMemory = 0xE0010000;
    if (buffer != nullptr) {
        rage_UntrackMemory(buffer);
        sysMemAllocator_PlatformFree(buffer, kPhysicalMemory);
        buffer = nullptr;
    }
}

/** plrPropMgr::Terminate @ 0x823D47F8 | size: 0x64 */
void plrPropMgr::Terminate() {
    FreeBuffer(m_pBallBuffer);
    for (void*& buffer : m_pPaddleBuffers) {
        FreeBuffer(buffer);
    }
}

/** plrPropMgr::Reset @ 0x823D4860 | size: 0x40. What the fields control is not known. */
void plrPropMgr::Reset() {
    for (pongPaddleFields* paddle : m_pPaddles) {
        if (paddle != nullptr) {
            paddle->m_unk120 = 1;
            paddle->m_unk122[0] = 1;
            paddle->m_unk122[1] = 1;
        }
    }
}
