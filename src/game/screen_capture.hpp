/**
 * screen_capture.hpp — still picture of the last frame behind the pause menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../ui/hud.hpp"

/** [vtable @ 0x8205B0EC], 0x28 bytes. Derives from pongRenderable, which has the first members. */
class pongScreenCapture : public pongRenderable {
public:
    pongScreenCapture() {                   // inlined in the original
        m_sortKey = 2.0f;
        m_lod = 0;
        m_lightGroup = -1;
    }
    void Render(int pass) override;           // [0] @ 0x822ED968

    /** Starts, fades and ends the picture. @ 0x822ED7B8 */
    void Update();

    bool m_bActive = false;         // +0x10
    bool m_bVisible = false;        // +0x11
    bool m_bCut = true;             // +0x12  no fade, once
    bool m_bWanted = false;         // +0x13  set while the game is paused
    bool m_bCrossFade = false;      // +0x14  ends with a cross-fade to the live picture
    float m_time;                   // +0x18  set by Update; the constructor of the original leaves it as it is
    float m_duration = 0.25f;       // +0x1C  the value is a writable global @ 0x825C8080
    float m_amount[2] = {};         // +0x20  0 to 1, for each of the frames that are drawn in parallel
};

/** rage::atSingleton<pongScreenCaptureMgr>, object at *0x8271A344  [vtable @ 0x820592E4], 0x58 bytes */
class pongScreenCaptureMgr {
public:
    enum { kCaptureCount = 2 };

    static void Create();                   // @ 0x822BFAC8

    /** What Create does after the allocation. */
    pongScreenCaptureMgr() { m_captures[1].m_bCrossFade = true; }
    virtual ~pongScreenCaptureMgr() {}      // [0] @ 0x822BC288

    int32_t m_onlinePauseCount = 0;                 // +0x04
    pongScreenCapture m_captures[kCaptureCount];    // +0x08  the second one is for online matches
};

extern pongScreenCaptureMgr* g_pScreenCaptureMgr;  // @ 0x8271A344  set at runtime

/** The Xbox SDK's XVIDEO_MODE. */
struct XVideoMode {
    uint32_t m_width;           // +0x00
    uint32_t m_height;          // +0x04
    uint32_t m_isInterlaced;    // +0x08
    uint32_t m_isWideScreen;    // +0x0C
    uint32_t m_isHiDef;         // +0x10
    float m_refreshRate;        // +0x14
    uint32_t m_reserved[6];     // +0x18
};
extern "C" void XGetVideoMode(XVideoMode* mode);    // @ 0x82585F0C

/** Keeps the picture of the frame that is being filled. Expanded inline in the original. */
void RequestFrameCapture();
