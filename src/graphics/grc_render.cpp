/**
 * grc_render.cpp — Material of the physics surfaces
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>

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
