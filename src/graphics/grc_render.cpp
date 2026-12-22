/**
 * grc_render.cpp — Start and end of the drawing of a scene
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>

#include "graphics/host_window.hpp"

struct RenderPageGroup;

extern "C" {
void grcDevice_beginGPUPass(void* pScene);                  // @ 0x82305D50
void pgStreamer_cancelBracket(void* pStream, int32_t mode);   // @ 0x8242C3B8  waits; -1 = without a limit
void pgStreamer_openBracket(void* pStream);                 // @ 0x82566DC0
extern uint32_t g_pCamActionsFlags;                         // @ 0x825D07D0
extern const float g_defaultViewportRect[4];                // @ 0x8261A0C0
}

// ── Scene drawn over the game ────────────────────────────────────────────────────────────────────

/** Lets two threads take turns; used while m_bIsActive. */
struct sceneLock {
    uint8_t m_unk00[4];
    bool    m_bIsActive;    // +0x04
    uint8_t m_unk05[0x33];
    void*   m_pHandle;      // +0x38
};

/** The part of the game loop that is read here. */
struct sceneShell {
    uint8_t    m_unk000[0x1ED];
    bool       m_unk1ED;    // +0x1ED
    bool       m_unk1EE;    // +0x1EE
    bool       m_unk1EF;    // +0x1EF
    uint8_t    m_unk1F0[0x3C];
    sceneLock* m_pLock;     // +0x22C
};
extern "C" sceneShell* g_pShell;  // @ 0x825EAB30

struct sceneCapture {
    uint8_t m_unk00[0x18];
    bool    m_unk18;        // +0x18
};
extern "C" sceneCapture* g_pScreenCaptureMgr;  // @ 0x8271A344

/** What is drawn; only the slots used here. */
struct sceneContent {
    virtual ~sceneContent();             // [0]
    virtual void vfn_1();
    virtual void vfn_2();
    virtual void vfn_3();
    virtual void vfn_4();
    virtual void vfn_5();
    virtual void vfn_6();
    virtual void vfn_7();
    virtual void vfn_8();                // [8]  draws
    virtual void vfn_9();
    virtual void vfn_10();
    virtual void vfn_11(uint8_t value);  // [11]
    virtual void vfn_12(uint8_t value);  // [12]
};

struct sceneRenderer {
    uint8_t       m_unk00[0x64];
    sceneContent* m_pContent;   // +0x64
    uint32_t      m_unk68;
    uint8_t       m_unk6C;      // +0x6C  given to slot 11 of the contents
    uint8_t       m_unk6D;      // +0x6D  given to slot 12
    uint8_t       m_unk6E[2];
    bool          m_bIsReady;   // +0x70
    bool          m_unk71;      // +0x71  draw although the shell or the screen capture asks not to
};

/** grcDevice_beginScene @ 0x82305E78 | size: 0x188 */
extern "C" void grcDevice_beginScene(sceneRenderer* pScene) {
    hostWindow_Init();
    if (g_pShell->m_unk1EF || g_pScreenCaptureMgr->m_unk18) {
        if (!pScene->m_unk71 || g_pShell->m_unk1ED || g_pShell->m_unk1EE) {
            return;
        }
    }
    if (g_pCamActionsFlags != 0) {
        return;
    }
    if (g_pShell->m_pLock == nullptr || !g_pShell->m_pLock->m_bIsActive) {
        grcDevice_beginGPUPass(pScene);
    }
    if (!pScene->m_bIsReady) {
        return;
    }
    if (g_pShell->m_pLock != nullptr && g_pShell->m_pLock->m_bIsActive) {
        pgStreamer_cancelBracket(g_pShell->m_pLock->m_pHandle, -1);
    }
    if (sceneContent* const pContent = pScene->m_pContent) {
        pContent->vfn_11(pScene->m_unk6C);
        pContent->vfn_12(pScene->m_unk6D);
        pContent->vfn_8();
    }
    if (g_pShell->m_pLock != nullptr && g_pShell->m_pLock->m_bIsActive) {
        pgStreamer_openBracket(g_pShell->m_pLock->m_pHandle);
    }
}

// ── Object that changes at the start of a frame ──────────────────────────────────────────────────

/** One of the objects in clearQueue; only the slots used here. */
struct clearEntry {
    virtual ~clearEntry();      // [0]
    virtual void vfn_1();
    virtual void vfn_2();       // [2]  becomes the current one
    virtual void vfn_3();
    virtual void vfn_4();
    virtual void vfn_5();       // [5]  is not the current one any more

    uint32_t m_unk04[3];
    float    m_unk10[4];        // +0x10
    float    m_unk20[4];        // +0x20
};

struct clearQueue {
    clearEntry* m_pEntries[4];  // +0x00
    int32_t     m_current;      // +0x10  -1 = none
    int32_t     m_next;         // +0x14
    float       m_unk18[4];     // +0x18  copied to m_unk10 of the next entry
    float       m_unk28[4];     // +0x28  copied to m_unk20
    bool        m_bIsPending;   // +0x38
};

/** grcDevice_clear @ 0x82379290 | size: 0x190 */
extern "C" void grcDevice_clear(clearQueue* pQueue) {
    hostWindow_Clear();
    if (!pQueue->m_bIsPending) {
        return;
    }
    if (pQueue->m_current != -1) {
        pQueue->m_pEntries[pQueue->m_current]->vfn_5();
    }
    pQueue->m_current = pQueue->m_next;
    if (pQueue->m_current != -1) {
        clearEntry* const pEntry = pQueue->m_pEntries[pQueue->m_current];
        for (int i = 0; i < 4; ++i) {
            pEntry->m_unk10[i] = pQueue->m_unk18[i];
            pEntry->m_unk20[i] = pQueue->m_unk28[i];
        }
        pEntry->vfn_2();
    }
    pQueue->m_next = -1;
    for (int i = 0; i < 4; ++i) {
        pQueue->m_unk18[i] = g_defaultViewportRect[i];
        pQueue->m_unk28[i] = g_defaultViewportRect[i];
    }
    pQueue->m_bIsPending = false;
}

// ── pongSurface ──────────────────────────────────────────────────────────────────────────────────

/** Material of a physics surface. [vtable @ 0x8204F70C] */
struct pongSurfaceData {
    void*       m_pVtable;  // +0x00
    int32_t     m_unk04;    // +0x04
    const char* m_pName;    // +0x08
    float       m_unk0C[7]; // +0x0C
    int16_t     m_unk28;    // +0x28
    int16_t     m_unk2A;    // +0x2A
    float       m_unk2C;    // +0x2C
    float       m_unk30;    // +0x30
    int16_t     m_unk34;    // +0x34
    int16_t     m_unk36;    // +0x36
    int16_t     m_unk38;    // +0x38
};
extern "C" void* pongSurface_vtable[];  // @ 0x8204F70C

/** grcDisplay_Create @ 0x82243E20 | size: 0x88 — constructor of pongSurface with the default values */
extern "C" pongSurfaceData* grcDisplay_Create(pongSurfaceData* pSurface) {
    pSurface->m_pVtable = pongSurface_vtable;
    pSurface->m_unk04 = 2;
    pSurface->m_pName = "default";
    pSurface->m_unk0C[0] = 0.5f;
    pSurface->m_unk0C[1] = 0.1f;
    pSurface->m_unk0C[2] = 1.0f;
    pSurface->m_unk0C[3] = 0.0f;
    pSurface->m_unk0C[4] = 1.0f;
    pSurface->m_unk0C[5] = 0.0f;
    pSurface->m_unk0C[6] = 0.0f;
    pSurface->m_unk28 = -1;
    pSurface->m_unk2A = -1;
    pSurface->m_unk2C = 0.25f;  // @ 0x825C8080, writable
    pSurface->m_unk30 = 0.5f;
    pSurface->m_unk34 = -1;
    pSurface->m_unk36 = -1;
    pSurface->m_unk38 = 0;
    return pSurface;
}
