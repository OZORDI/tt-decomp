/**
 * hud_flash_base.cpp — base class of the Flash-driven HUD screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Loading a movie, advancing it, queueing it for drawing, and the semaphore
 * that keeps the game thread and the render thread out of the same movie.
 *
 * Not lifted: 0x822EB380 (the drawing itself), 0x822EBF88 (controller button
 * prompts) and 0x822EC418 (the FSCommand handler that measures strings).
 */

#include "hud.hpp"

#include <cstdio>
#include <cstring>

#include "../game/pong_render.hpp"
#include "rage/game_loop_types.h"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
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

// Loads a resource file and returns its root object. The two outputs go to
// flashResource_InitFixup below. @ 0x820F9380
extern FlashMovieFile* flashResource_Load(const char* path, int resourceVersion,
                                          uint32_t* outA, uint32_t* outB);
struct FlashResourceFixup { uint8_t m_data[0x60]; };                            // stack object at sp+0x60
extern void flashResource_InitFixup(FlashResourceFixup* fixup, void* resource, uint32_t a, uint32_t b); // @ 0x82188190
extern void flashResource_ApplyFixup(FlashMovieFile* movie, FlashResourceFixup* fixup);                 // @ 0x823F9EA0
extern void flashResource_FreeFixup(FlashResourceFixup* fixup);                                         // @ 0x82188220

extern uint8_t g_flashLoadUnk1C;                                                // @ 0x8260660D
typedef void (*FlashCommandHandler)(const char* command);
extern FlashCommandHandler g_flashCommandHandler;                               // @ 0x826066D4
extern void hudFlash_OnFsCommand(const char* command);                          // @ 0x822EC418

struct datRefCounted {
    virtual ~datRefCounted();
    uint16_t m_unk04;       // +0x04
    uint16_t m_refCount;    // +0x06
};

namespace {

const float kFrameSeconds = 1.0f / 60.0f;       // @ 0x825CAF0C, a writable global in the original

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
FlashMovieInfo::FlashMovieInfo(const char* name, int32_t poolCount, int32_t poolBytes)
    : m_objectCount(poolCount),
      m_poolCount1(poolCount),
      m_poolCount2(poolCount),
      m_poolCount3(poolCount),
      m_poolBytes(poolBytes),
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
    : m_unk08(0.0f),
      m_unk0C(0),
      m_unk10(-1),
      m_unk14{0, 0},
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
      m_bShowControllerPrompts(0),
      m_unk55(1),
      m_unk56{0, 0},
      m_pMovieFile(nullptr),
      m_pFlashContext(nullptr) {}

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
        uint32_t loadResultA;
        uint32_t loadResultB;
        m_pMovieFile = flashResource_Load(resourcePath, resourceVersion, &loadResultA, &loadResultB);
        if (m_pMovieFile != nullptr) {
            FlashResourceFixup fixup;
            flashResource_InitFixup(&fixup, m_pMovieFile, loadResultA, loadResultB);
            flashResource_ApplyFixup(m_pMovieFile, &fixup);
            flashResource_FreeFixup(&fixup);
        }
        --g_assetManager.m_folderDepth;

        const bool locked = LockFlash();
        m_pFlashContext = FlashContext_Create(m_pMovieFile,
                                              static_cast<uint16_t>(m_pMovieInfo->m_objectCount),
                                              static_cast<uint16_t>(m_pMovieInfo->m_poolCount1),
                                              static_cast<uint16_t>(m_pMovieInfo->m_poolCount2),
                                              static_cast<uint16_t>(m_pMovieInfo->m_poolCount3),
                                              m_pMovieInfo->m_poolBytes);
        if (locked) {
            UnlockFlash();
        }
    }

    if (m_pFlashContext == nullptr) {
        rage_debugLog("[hudFlashBase] Could not create a context for flash file %s",
                      m_pMovieInfo->GetName());
    }

    g_flashCommandHandler = hudFlash_OnFsCommand;
}

/** hudFlashBase::AdvanceOneFrame @ 0x822EAFC8 | size: 0x90 */
void hudFlashBase::AdvanceOneFrame() {
    const bool locked = LockFlash();
    Advance(256.0f / static_cast<float>(m_pFlashContext->m_pMovieFile->m_frameRateFixed));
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
    if (m_bShowControllerPrompts) {
        UpdateControllerPrompts();
    }
    m_pFlashContext->Advance(seconds, 1, 0);
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::RestartMovie @ 0x822EB0E8 | size: 0x5C */
void hudFlashBase::RestartMovie() {
    const bool locked = LockFlash();
    if (m_pFlashContext != nullptr) {
        FlashContext_Restart(m_pFlashContext);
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
        pongDrawBucket_AddEntry(buckets, &m_renderable, buckets->m_uiBucketMask);
    } else {
        m_renderable.Draw(0);
    }
}

/** hudFlashBase::GetFlashContext @ 0x822EB1E8 | size: 0xBC */
FlashContext* hudFlashBase::GetFlashContext() {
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
