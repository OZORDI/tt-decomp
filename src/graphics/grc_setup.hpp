/**
 * grc_setup.hpp — What a program needs to draw: device, factories, and the times of each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"
#include "rage/dirty_disc.hpp"

namespace rage {
class grcTexture;
}
using rage::grcTexture;

namespace rage {

/** [vtable @ 0x82035068] The names of the methods are those of RAGE. */
class grcSetup : public rage::datBase {
public:
    grcSetup();                                      // @ 0x8215CB60
    ~grcSetup() override = default;                  // [0]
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
    bool      m_reservedFlag = false;                // +0x30  written only by the constructor, purpose unknown
    bool      m_secondReservedFlag;                  // +0x31  not used, purpose unknown
    bool      m_thirdReservedFlag = false;           // +0x32  written only by the constructor, purpose unknown
    bool      m_fourthReservedFlag = false;          // +0x33  written only by the constructor, purpose unknown
    int32_t   m_reservedNumber = 1;                  // +0x34  written only by the constructor, purpose unknown
    int32_t   m_secondReservedNumber = 0;            // +0x38  written only by the constructor, purpose unknown
    char      m_screenshotName[0x100];               // +0x3C  "c:/Screenshot"
    bool      m_bShowsTimes;                         // +0x13C  "frametime"
    float     m_reservedValue = 0.0f;                // +0x140  written only by the constructor, purpose unknown
    float     m_secondReservedValue = 0.0f;          // +0x144  written only by the constructor, purpose unknown
    float     m_thirdReservedValue = 0.0f;           // +0x148  written only by the constructor, purpose unknown
    char      m_reservedText[0x40];                  // +0x14C  "Unknown"  written only by the constructor, purpose unknown
    char      m_secondReservedText[0x40];            // +0x18C  "Unknown"  written only by the constructor, purpose unknown
    ClearMode m_clearMode;                           // +0x1CC
};

}  // namespace rage

using rage::grcSetup;

/** Creates the textures "none" and "nonresident", which stand in for others. @ 0x821513A0 */
void grcTextureFactory_CreateStandIns();
extern "C" rage::grcTexture* g_pNonresidentTexture;    // @ 0x825EBA24

namespace rage {

/** Black screen for the time in which the disc cannot be read. [vtable @ 0x82034A68] */
class grcDirtyDisc : public fiDirtyDisc {
public:
    ~grcDirtyDisc() override = default;              // [0] @ 0x82151110
    void Draw() override;                            // [1] @ 0x821511F8
    void Begin() override;                           // [2] @ 0x82151168

    const char* m_pAssetPath;                        // +0x04
    grcSetup    m_setup;                             // +0x08
};

}  // namespace rage

using rage::grcDirtyDisc;
