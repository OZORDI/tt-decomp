/**
 * pong_network_props.cpp — memory for the balls and paddles of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_network_props.hpp"

#include <cstdio>

#include "game/ball/pong_paddle.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_net_data.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/resource_memory.hpp"

extern "C" void XMemFreeDefault(void* memory, unsigned int flags);   // @ 0x82566C20

extern void rage_debugLog(const void* fmt, ...);                      // @ 0x8240E6D0, no-op in the shipped game
extern void* g_pCharDataMgr;                                         // @ 0x8271A2E4

plrPropMgr* g_pPlrPropMgr = nullptr;

static int32_t s_unk82606530 = 0;    // @ 0x82606530  added to the version of the paddles; nothing sets it

// ── plrPropMgr ──────────────────────────────────────────────────────────────

/** plrPropMgr::Create @ 0x823D4678 | size: 0xB4 (was xe_4678) */
xmlDataNode* plrPropMgr::Create() {
    return new plrPropMgr;
}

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
    m_pBallBuffer = rage_AllocateResourceMemory(m_ballBufferSize);
    for (void*& buffer : m_pPaddleBuffers) {
        buffer = rage_AllocateResourceMemory(m_paddleBufferSize);
    }
    g_pPlrPropMgr = this;
}

static void FreeBuffer(void*& buffer) {
    constexpr unsigned int kPhysicalMemory = 0xE0010000;
    if (buffer != nullptr) {
        rage_UntrackMemory(buffer);
        XMemFreeDefault(buffer, kPhysicalMemory);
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

/** plrPropMgr::Reset @ 0x823D4860 | size: 0x40 */
void plrPropMgr::Reset() {
    for (pongPaddle* paddle : m_pPaddles) {
        if (paddle != nullptr) {
            paddle->m_isVisible = 1;
            paddle->m_hasJumped[0] = 1;
            paddle->m_hasJumped[1] = 1;
        }
    }
}

/** plrPropMgr::GetPaddleName @ 0x823D48A0 | size: 0x90 (was game_48A0) */
void plrPropMgr::GetPaddleName(int character, const char** outName) const {
    const void* const characterData =
        pongGuest::ReadGuestPtr<void>(pongGuest::ReadGuestPtr<void>(g_pCharDataMgr, 0x18), 4 * character);
    const gdCrData* const creature = pongGuest::ReadGuestPtr<gdCrData>(characterData, 0x2C);
    const gdAssetData* const asset = g_pPropDataMgr->GetAsset(g_pPropDataMgr->FindAsset(creature->m_paddleAssetName));
    *outName = dynamic_cast<const gdPropData*>(asset)->m_pEntityName;
}

/** plrPropMgr::LoadPaddle @ 0x823D4930 | size: 0x158 (was ref_fi_4930) */
void plrPropMgr::LoadPaddle(int slot, int character) {
    constexpr int32_t kPaddleVersion = 0x76;
    const char* name = nullptr;
    GetPaddleName(character, &name);
    char path[0x100];
    snprintf(path, sizeof(path), "%s/%s", "$/resource/props", name);
    const void* const characterData =
        pongGuest::ReadGuestPtr<void>(pongGuest::ReadGuestPtr<void>(g_pCharDataMgr, 0x18), 4 * character);
    rage_debugLog("\nloading paddle resource '%s' for character '%s'...", name,
                  pongGuest::ReadGuestPtr<gdCrData>(characterData, 0x2C)->m_modelNames[0][0]);

    if (m_paddleCharacters[slot] >= 0) {
        if (m_paddleCharacters[slot] == character) {
            rage_debugLog("[plrPropMgr] Player=%d: Correct paddle already loaded (charID=%d)", slot, character);
            return;
        }
        rage_debugLog("[plrPropMgr] Player=%d: Unload paddle for charID=%d and load paddle for charID=%d", slot,
                      m_paddleCharacters[slot], character);
        if (m_pPaddles[slot] != nullptr) {
            m_pPaddles[slot]->~pongPaddle();
            m_pPaddles[slot]         = nullptr;
            m_paddleCharacters[slot] = -1;
        }
    }
    if (m_pPaddles[slot] == nullptr) {
        m_pPaddles[slot] = pongPaddle::Load(m_pPaddleBuffers[slot], m_paddleBufferSize, path,
                                            s_unk82606530 + kPaddleVersion);
    }
    m_paddleCharacters[slot] = character;
    rage_debugLog("paddle resource load complete");
}
