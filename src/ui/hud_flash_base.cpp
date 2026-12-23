/**
 * hud_flash_base.cpp — base class of the Flash-driven HUD screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Loading a movie, advancing it, queueing it for drawing, and the semaphore
 * that keeps the game thread and the render thread out of the same movie.
 *
 * TODO: hudFlashBase::Draw(int), the drawing itself (0x822EB380, 0x890 bytes).
 */

#include "hud_internal.hpp"

#include <cstdio>
#include <cstring>
#include <new>

#include "../game/match/pong_overlays.hpp"
#include "../game/pong_controls.hpp"
#include "../game/pong_render.hpp"
#include "rage/game_loop_types.h"

extern ControllerRecords* g_pInputDataMgr;   // @ 0x8271A31C
extern void* g_pDrawBucketManager;          // @ 0x826064F4  pongDrawBucketManager
extern "C" uint8_t g_bNetworkDebugFlag;     // @ 0x826065EB  set while the flash semaphore is held

extern void rage_debugLog(const void* fmt, ...);    // @ 0x8240E6D0, no-op in the shipped game

// Kernel object wrappers, bound by the labels pong_misc.cpp uses for them.
extern "C" uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");  // @ 0x8242C3B8
extern "C" void sysIpcReleaseSema(void* handle, int32_t count, int32_t unused) __asm__("_sysIpcReleaseSema"); // @ 0x82566DC0

// Asset path stack: folder names of 0x80 bytes each, then the current depth.
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;          // +0x600
};
extern fiAssetManager g_assetManager;                                           // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60
extern void fiAssetManager_BuildPath(fiAssetManager* manager, char* out, int outSize,
                                     const char* name, const char* extension, int unk); // @ 0x822E2B50

// Loads a resource file. `base` is the address it was saved for. @ 0x820F9380
extern void* rage_LoadResource(const char* name, int32_t version, uint32_t* base, uint32_t* size);

extern uint8_t g_flashLoadUnk1C;                                                // @ 0x8260660D
extern void (*g_flashCommandHandler)(const char* command, rage::swfVALUE* arguments);   // @ 0x826066D4
extern rage::swfCONTEXT* g_pSwfContext;                                         // @ 0x82602814
extern rage::swfFILE* g_pSwfFile;                                               // @ 0x82602838

struct datRefCounted {
    virtual ~datRefCounted();
    uint16_t m_unk04;       // +0x04
    uint16_t m_refCount;    // +0x06
};

namespace {


// The render thread object hangs off gameLoop+0x22C while it exists. Its
// "flash sema" handle is at +0x34.
struct RenderThreadView {
    uint8_t m_unk00[0x34];
    void* m_hFlashSemaphore;
};

RenderThreadView* GetRenderThread() {
    return reinterpret_cast<RenderThreadView*>(static_cast<uintptr_t>(g_pShell->m_nUnknown556));
}

// rage_DecrefAndRelease @ 0x820C2E18
void ReleaseReference(datRefCounted* object) {
    if (object != nullptr && --object->m_refCount == 0) {
        delete object;
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// FlashMovieInfo
// ─────────────────────────────────────────────────────────────────────────────

// Every screen's constructor expands this inline; the four pool counts are
// always equal.
FlashMovieInfo::FlashMovieInfo(const char* name, int32_t poolCount, int32_t stringBytes)
    : m_instanceCount(poolCount),
      m_eventCount(poolCount),
      m_symbolCount(poolCount),
      m_objectCount(poolCount),
      m_stringBytes(stringBytes),
      m_unk1C(0) {
    SetName(name);
}

FlashMovieInfo::~FlashMovieInfo() {
    delete[] m_pName;
}

/** FlashMovieInfo::SetName @ 0x8224D370 | size: 0x68 */
void FlashMovieInfo::SetName(const char* name) {
    m_nameLength = 0;
    if (name != nullptr) {
        AppendName(name, static_cast<int>(strlen(name)));
    }
}

/** FlashMovieInfo::AppendName @ 0x8223A8D0 | size: 0xA8 */
void FlashMovieInfo::AppendName(const char* text, int length) {
    const int needed = m_nameLength + length + 1;
    if (needed > m_nameCapacity) {
        const int newCapacity = (needed + 15) & ~15;
        char* newName = new char[newCapacity];
        if (m_pName != nullptr) {
            memcpy(newName, m_pName, m_nameCapacity);
        }
        m_nameCapacity = static_cast<uint16_t>(newCapacity);
        delete[] m_pName;
        m_pName = newName;
    }

    memcpy(m_pName + m_nameLength, text, length);
    m_pName[m_nameLength + length] = '\0';
    m_nameLength = static_cast<uint16_t>(m_nameLength + length);
}

// ─────────────────────────────────────────────────────────────────────────────
// hudFlashBase
// ─────────────────────────────────────────────────────────────────────────────

/** hudFlashBase::hudFlashBase @ 0x822EAC88 | size: 0xAC */
hudFlashBase::hudFlashBase()
    : m_unk14{0, 0},
      m_unk18{0, 0},
      m_unk20{0, 0},
      m_unk28{0, 0},
      m_unk30{0, 0},
      m_pUnk38(nullptr),
      m_pUnk3C(nullptr),
      m_pMovieInfo(nullptr),
      m_unk44(0),
      m_unk48(1.0f),
      m_unk4C(1.4f),
      m_unk50(0.0f),
      m_bUpdateControllers(0),
      m_bReportButtons(1),
      m_unk56{0, 0},
      m_pMovieFile(nullptr),
      m_pFlashContext(nullptr) {
    m_sortKey = 0.0f;
    pongRenderable::m_unk08 = 0;
    m_lightGroup = -1;
}

/**
 * hudFlashBase::~hudFlashBase @ 0x822EAD38, body @ 0x822EAD88 | size: 0x6C
 *
 * The movie file and the context are not freed here. m_pMovieInfo belongs to
 * the derived screens.
 */
hudFlashBase::~hudFlashBase() {
    ReleaseReference(m_pUnk38);
    ReleaseReference(m_pUnk3C);
}

/**
 * OnFlashCommand @ 0x822EC418 | size: 0x1A8
 *
 * Handles `FSCommand:MeasureString`: measures the text in one variable of the
 * movie and writes the width to another.
 */
static void OnFlashCommand(const char* command, rage::swfVALUE*) {
    if (strcmp(command, "FSCommand:MeasureString") != 0) {
        return;
    }
    rage::swfFILE* const file = g_pSwfFile;
    rage::swfCONTEXT* const context = g_pSwfContext;

    char fontName[0x40];
    if (const rage::swfVALUE* const font = context->FindVariable("fs_measure_font")) {
        const char* text = font->ToString(fontName, sizeof(fontName));
        if (text != fontName) {
            char* end = fontName;
            while (end < fontName + sizeof(fontName) - 1 && *text != '\0') {
                *end++ = *text++;
            }
            *end = '\0';
        }
    }
    float size = 0.0f;
    if (const rage::swfVALUE* const variable = context->FindVariable("fs_measure_size")) {
        size = variable->ToFloat();
    }
    float width = 0.0f;
    if (const rage::swfVALUE* const text = context->FindVariable("fs_measure_string")) {
        width = file->MeasureText(fontName, size, text->m_string);
    }
    if (rage::swfVALUE* const result = context->FindOrAddVariable("fs_measure_result")) {
        *result = rage::swfVALUE(width);
    }
}

/**
 * hudFlashBase::Load @ 0x822EADF8 | size: 0x1CC
 *
 * A movie file that is already loaded is kept, and so is its context.
 */
void hudFlashBase::Load(int resourceVersion) {
    if (m_pMovieFile == nullptr) {
        const char* movieName = m_pMovieInfo->GetName();
        char builtPath[0x80];
        char resourcePath[0x100];

        g_flashLoadUnk1C = m_pMovieInfo->m_unk1C;

        fiAssetManager_PushFolder(&g_assetManager, "$/flash");
        // The built path is not used afterwards; the load below has its own.
        fiAssetManager_BuildPath(&g_assetManager, builtPath, sizeof(builtPath), movieName, "swf", 0);

        snprintf(resourcePath, sizeof(resourcePath), "%s/%s", "$/resource/flash", movieName);
        uint32_t fileBase;
        uint32_t fileSize;
        void* const image = rage_LoadResource(resourcePath, resourceVersion, &fileBase, &fileSize);
        if (image != nullptr) {
            const rage::datResourceMap map(image, fileBase, fileSize);
            new (image) rage::swfFILE(map);
        }
        m_pMovieFile = static_cast<rage::swfFILE*>(image);
        --g_assetManager.m_folderDepth;

        const bool locked = LockFlash();
        m_pFlashContext = new rage::swfCONTEXT(m_pMovieFile,
                                               static_cast<uint16_t>(m_pMovieInfo->m_instanceCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_eventCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_symbolCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_objectCount),
                                               m_pMovieInfo->m_stringBytes);
        if (locked) {
            UnlockFlash();
        }
    }

    if (m_pFlashContext == nullptr) {
        rage_debugLog("[hudFlashBase] Could not create a context for flash file %s",
                      m_pMovieInfo->GetName());
    }

    g_flashCommandHandler = OnFlashCommand;
}

/** hudFlashBase::AdvanceOneFrame @ 0x822EAFC8 | size: 0x90 */
void hudFlashBase::AdvanceOneFrame() {
    const bool locked = LockFlash();
    Advance(256.0f / static_cast<float>(m_pFlashContext->m_pFile->m_frameRateFixed));
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::Update @ 0x8231EFD0 | size: 0x1C */
void hudFlashBase::Update() {
    Advance(kFrameSeconds);
}

/** hudFlashBase::Advance @ 0x822EB058 | size: 0x8C */
void hudFlashBase::Advance(float seconds) {
    const bool locked = LockFlash();
    if (m_bUpdateControllers) {
        UpdateControllers();
    }
    m_pFlashContext->Advance(seconds, true, false);
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::RestartMovie @ 0x822EB0E8 | size: 0x5C */
void hudFlashBase::RestartMovie() {
    const bool locked = LockFlash();
    if (m_pFlashContext != nullptr) {
        m_pFlashContext->Restart();
    }
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::Draw @ 0x822EB148 | size: 0xA0 */
void hudFlashBase::Draw() {
    pongDrawBucketManager* buckets = static_cast<pongDrawBucketManager*>(g_pDrawBucketManager);
    if (buckets != nullptr && buckets->m_unk68 == 0) {
        PrepareQueuedDraw();
        pongDrawBucket_AddEntry(buckets, static_cast<pongRenderable*>(this), buckets->m_uiBucketMask);
    } else {
        static_cast<pongRenderable*>(this)->Draw(0);
    }
}

/** hudFlashBase::GetFlashContext @ 0x822EB1E8 | size: 0xBC */
rage::swfCONTEXT* hudFlashBase::GetFlashContext() {
    if (GetRenderThread() != nullptr && !g_bNetworkDebugFlag) {
        rage_debugLog("[*** FLASHBASE ERROR ***] Updating without grabbing flash sema!");
    }
    return m_pFlashContext;
}

/** hudFlashBase::LockFlash @ 0x822EB2A8 | size: 0x78 */
bool hudFlashBase::LockFlash() {
    RenderThreadView* renderThread = GetRenderThread();
    if (renderThread == nullptr || g_bNetworkDebugFlag) {
        return false;
    }

    sysThread_WaitTimeout(renderThread->m_hFlashSemaphore, -1);
    g_bNetworkDebugFlag = 1;
    return true;
}

/** hudFlashBase::UnlockFlash @ 0x822EB320 | size: 0x60 */
void hudFlashBase::UnlockFlash() {
    RenderThreadView* renderThread = GetRenderThread();
    if (renderThread == nullptr || !g_bNetworkDebugFlag) {
        return;
    }

    sysIpcReleaseSema(renderThread->m_hFlashSemaphore, 1, 0);
    g_bNetworkDebugFlag = 0;
}

/** hudFlashBase::GetElement @ 0x822EBC10 | size: 0x88 */
void hudFlashBase::GetElement(const rage::swfVALUE& array, int index, rage::swfVALUE& value) {
    rage::swfVALUE length;      // read in the original too, and not used
    array.m_object->GetMember(rage::swfVALUE("length"), length);
    array.m_object->GetMember(rage::swfVALUE(static_cast<int32_t>(index)), value);
}

/** hudFlashBase::SetElement @ 0x822EBC98 | size: 0x88 */
void hudFlashBase::SetElement(const rage::swfVALUE& array, int index, const rage::swfVALUE& value) {
    rage::swfVALUE length;      // see above
    array.m_object->GetMember(rage::swfVALUE("length"), length);
    array.m_object->SetMember(rage::swfVALUE(static_cast<int32_t>(index)), value);
}

/** hudFlashBase::EnableControllers @ 0x822EBF20 | size: 0x64 */
void hudFlashBase::EnableControllers() {
    m_bUpdateControllers = 1;
    FlashLock lock(this);
    m_pFlashContext->SetInt("GLOBAL_OVERRIDE_CONTROLLERS", 1);
}

/**
 * hudFlashBase::UpdateControllerScreen @ 0x822EBD20 | size: 0x1FC
 *
 * The movie's "CTRL_CFG_SCRN" holds whether to show it, the page, x, y and the scale.
 */
void hudFlashBase::UpdateControllerScreen() {
    FlashLock lock(this);
    if (m_pFlashContext == nullptr) {
        return;
    }
    const rage::swfVALUE& request = *m_pFlashContext->FindVariable("CTRL_CFG_SCRN");
    rage::swfVALUE value;
    GetElement(request, 0, value);
    if (value.ToInt() <= 0) {
        if (g_pControllerContext->IsOverlayVisible()) {
            g_pControllerContext->Hide();
        }
        return;
    }

    if (!g_pControllerContext->IsOverlayVisible()) {
        GetElement(request, 1, value);
        const int page = value.ToInt();
        GetElement(request, 2, value);
        const int x = value.ToInt();
        GetElement(request, 3, value);
        const int y = value.ToInt();
        GetElement(request, 4, value);
        g_pControllerContext->Show(page, x, y, value.ToInt());
    } else {
        GetElement(request, 1, value);
        const int page = value.ToInt();
        if (page != g_pControllerContext->m_page) {
            g_pControllerContext->SetPage(page);
        }
    }
}

/** hudFlashBase::UpdateControllers @ 0x822EBF88 | size: 0x298 */
void hudFlashBase::UpdateControllers() {
    enum : int32_t { kUp = 0, kPressed = 1, kReleased = 2, kDown = 3 };
    static const int32_t kButtons[] = {
        0x12, 0x13, 0x14, 0x15, 0x02, 0x04, 0x03, 0x0B, 0x1A, 0x1B, 0x00, 0x04, 0x1C, 0x1D,
    };  // @ 0x8202C51C

    const bool locked = LockFlash();
    const rage::swfVALUE& controllers = *m_pFlashContext->FindVariable("controllers");
    for (int i = 0; i < 4; ++i) {
        rage::swfVALUE buttons;
        GetElement(controllers, i, buttons);
        for (int k = 0; k < static_cast<int>(sizeof(kButtons) / sizeof(kButtons[0])); ++k) {
            rage::swfVALUE state(static_cast<int32_t>(kUp));
            if (m_bReportButtons) {
                const ControllerRecord& controller = g_pInputDataMgr->m_records[i];
                const int button = kButtons[k];
                if (CheckButtonPressed(&controller.m_pButtons[controller.RemapButton(button)])) {
                    state = rage::swfVALUE(static_cast<int32_t>(kPressed));
                } else if (CheckButtonReleased(&controller.m_pButtons[controller.RemapButton(button)])) {
                    state = rage::swfVALUE(static_cast<int32_t>(kReleased));
                } else if (controller.IsButtonDown(button)) {
                    state = rage::swfVALUE(static_cast<int32_t>(kDown));
                }
            }
            SetElement(buttons, k, state);
        }
        SetElement(controllers, i, buttons);
    }
    if (locked) {
        UnlockFlash();
    }
}
