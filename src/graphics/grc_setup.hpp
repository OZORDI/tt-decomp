/**
 * grc_setup.hpp — What a program needs to draw: device, factories, and the times of each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/dirty_disc.hpp"

/** [vtable @ 0x82035068] The names of the methods are those of RAGE. */
class grcSetup {
public:
    grcSetup();                                      // @ 0x8215CB60
    virtual ~grcSetup() = default;                   // [0]
    virtual void CreateDefaultFactories();           // [1] @ 0x8215CC18
    virtual void BeginUpdate();                      // [2] @ 0x8215CFD0
    virtual void EndUpdate();                        // [3] @ 0x8215D060
    virtual void BeginDraw(bool clear);              // [4] @ 0x8215D0D0
    virtual void EndDraw();                          // [5] @ 0x8215D158
    virtual void DestroyDefaultFactories();          // [6] @ 0x8215CD60

    /** Where the game's files are, and the name of the program. @ 0x8215CE30 */
    void Init(const char* pAssetPath, const char* pName);
    /** Creates the device, unless "nographics" is set. useWindow has no effect. @ 0x8215CEF0 */
    void BeginGfx(bool useWindow);

    /** When the back buffer is cleared. */
    enum ClearMode : uint8_t {
        kClearBeforeDraw = 0,
        kStartClearingAfterDraw = 1,    // becomes kClearAfterDraw with the next frame
        kClearAfterDraw = 2,            // together with the copy to the front buffer, which costs nothing
    };

    uint32_t  m_clearColor = 0xFFFFFFFF;             // +0x04
    uint64_t  m_updateStart;                         // +0x08
    uint64_t  m_drawStart;                           // +0x10
    uint64_t  m_frameStart;                          // +0x18
    // In milliseconds, averaged over some frames. Set by BeginGfx, not by the constructor.
    float     m_updateTime;                          // +0x20
    float     m_drawTime;                            // +0x24
    float     m_frameTime;                           // +0x28
    float     m_gpuTime;                             // +0x2C  always 0
    bool      m_unk30 = false;                       // +0x30
    bool      m_unk31;                               // +0x31
    bool      m_unk32 = false;                       // +0x32
    bool      m_unk33 = false;                       // +0x33
    int32_t   m_unk34 = 1;                           // +0x34
    int32_t   m_unk38 = 0;                           // +0x38
    char      m_screenshotName[0x100];               // +0x3C  "c:/Screenshot"
    bool      m_bShowsTimes;                         // +0x13C  "frametime"
    float     m_unk140 = 0.0f;                       // +0x140
    float     m_unk144 = 0.0f;                       // +0x144
    float     m_unk148 = 0.0f;                       // +0x148
    char      m_unk14C[0x40];                        // +0x14C  "Unknown"
    char      m_unk18C[0x40];                        // +0x18C  "Unknown"
    ClearMode m_clearMode;                           // +0x1CC
};

/** Creates the textures "none" and "nonresident", which stand in for others. @ 0x821513A0 */
void grcTextureFactory_CreateStandIns();
extern "C" class grcTexture* g_pNonresidentTexture;    // @ 0x825EBA24

/** Black screen for the time in which the disc cannot be read. [vtable @ 0x82034A68] */
class grcDirtyDisc : public fiDirtyDisc {
public:
    ~grcDirtyDisc() override = default;              // [0] @ 0x82151110
    void Draw() override;                            // [1] @ 0x821511F8
    void Begin() override;                           // [2] @ 0x82151168

    const char* m_pAssetPath;                        // +0x04
    grcSetup    m_setup;                             // +0x08
};
