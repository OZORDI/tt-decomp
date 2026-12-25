/**
 * main.cpp — start of the program and the main function of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * __crt_main_entry (src/crt/entry.c) calls rage_main_stub, which sets up the
 * network and the command line options and calls the game's main function.
 */

#include <cstdint>
#include <cstdio>

#include "crt/crt_internal.h"
#include "rage/debug_log.h"
#include "rage/sys_mem_simple_allocator.h"
#include "game/data/gd_game_data.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/render_thread.hpp"
#include "graphics/grc_setup.hpp"
#include "platform/host_heap.h"
#include "rage/archives.hpp"
#include "rage/dirty_disc.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiDevice.hpp"
#include "rage/fiPackfile.hpp"
#include "rage/game_loop_types.h"
#include "rage/pgStreamer.hpp"
#include "rage/rage_allocator.h"
#include "rage/sys_param.hpp"
#include "rage/time_base.h"
#include "xam/winsock.h"
#include "xam/xapi.h"

extern "C" {
int rage_main_stub(void* argumentCount, void* arguments);   // @ 0x82186970
}

extern gameLoop* g_pShell;                                  // @ 0x825EAB30
extern void* g_pMatchData;                                  // @ 0x825EAB2C  the score of the match

extern uint32_t g_ringBufferPrimarySize;                    // @ 0x825C9060
extern uint32_t g_ringBufferSecondarySize;                  // @ 0x825C9064
extern uint32_t g_ringBufferSegmentCount;                   // @ 0x825EB9E4
extern bool g_usesDoubleBuffer;                                 // @ 0x825EB9EC  bit 0 of the flags that make the device
extern "C" int32_t g_dynamicBufferCount;                    // @ 0x825C9A6C
extern "C" uint32_t g_prngState[2];                         // @ 0x825CA2C8  value, carry

// Only main writes these four: nothing in the game reads them.
bool g_hasSpareNormalNumber;                                // @ 0x825CA2D0  of the random numbers
float g_spareNormalNumber;                                  // @ 0x825CA2D4
bool g_hasGameHeap;                                         // @ 0x8260642C
bool g_isStarting = true;                                   // @ 0x825C583E

// ─────────────────────────────────────────────────────────────────────────────
// Options of the command line
// ─────────────────────────────────────────────────────────────────────────────

static sysParam s_breakOnAllocOption("breakonalloc");               // @ 0x825CAE40
static sysParam s_dumpLeaksOption("dumpleaks");                     // @ 0x825CAE54
static sysParam s_logMemoryOption("logmemory");                     // @ 0x825CAE68
static sysParam s_logAllocStackOption("logallocstack");             // @ 0x825CAE7C

static sysParam s_netAssetsOption("netassets");                     // @ 0x825C9DD4
static sysParam s_assetPathOption("path");                          // @ 0x825C9DE8
static sysParam s_singleBufferVertsOption("singlebufferverts");     // @ 0x825C9E10
static sysParam s_noClothNetOption("noclothnet");                   // @ 0x825C9E24
static sysParam s_noDoubleBufferOption("nodbcb");                   // @ 0x825C9E74
static sysParam s_ringBufferSizeOption("cbsize");                   // @ 0x825C9E88  in megabytes
static sysParam s_ringBufferSegmentsOption("cbsegs");               // @ 0x825C9E9C
extern sysParam g_optionNoFaceBlink;                               // @ 0x825C9EC4
extern sysParam g_clothNetOption;                                   // @ 0x825CB958

// ─────────────────────────────────────────────────────────────────────────────
// Main function of the game
// ─────────────────────────────────────────────────────────────────────────────

static const char s_discAssetFolder[] = "D:\\assets";               // @ 0x82027408
static const char s_devkitAssetFolder[] = "T:\\pong\\assets";       // @ 0x82027414

/** The first archive is read into memory, so that its table of contents needs no disc access. */
static void* LoadMainArchive(char (&name)[0x100]) {
    char path[0x100];
    std::snprintf(path, sizeof(path), "%s\\%s", "game:\\assets", "assets.rpf");
    fiStreamBuf* const stream = fiStreamBuf_OpenAll(&g_assetManager, path, "", 0, true);
    if (stream == nullptr) {
        // The original goes on and uses the null pointer.
        rage_DebugLog("Failed to load file %s", path);
        name[0] = '\0';
        return nullptr;
    }

    const int32_t size = stream->m_pDevice->Size(stream->m_handle);
    void* const memory = sysMemAllocator_Allocate(static_cast<uint32_t>(size), 0x8000);
    fiStreamBuf_Read(stream, memory, size);
    std::snprintf(name, sizeof(name), "memory:$%p,%d,%d:%s", memory, size, 0, "unavailable");
    fiStreamBuf_Close(stream);
    return memory;
}

/** The archives have been mounted by now, and only the first one is in memory. */
static void UnmountMainArchive() {
    if (!IsStartedFromDisc()) {
        return;
    }
    char root[0x100];
    std::snprintf(root, sizeof(root), "%s\\", g_archiveRoot);
    fiDevice::Unmount(root);
    delete g_archives[0].m_packfile;
    g_archives[0].m_packfile = nullptr;
}

static const char* GetAssetFolder() {
    if (s_assetPathOption.IsSet()) {
        return s_assetPathOption.GetValue();
    }
    if (s_netAssetsOption.IsSet()) {
        return "//sanpong/pong/pong/assets";
    }
    const char* const folder = IsStartedFromDisc() ? s_discAssetFolder : s_devkitAssetFolder;
    rage_DebugLog("Using '%s' for asset path", folder);
    return folder;
}

/** A frame that is drawn without the render thread. */
static void DrawFrame() {
    pongShell::NextFrame();
    if (!g_pShell->m_bFramePresented) {
        g_pShell->BeginDraw(true);
        g_pShell->Draw();
        g_pShell->EndDraw();
    }
}

static pongRenderThread* GetRunningRenderThread() {
    pongRenderThread* const thread = g_pShell->m_pRenderThread;
    return thread != nullptr && thread->m_bRunning ? thread : nullptr;
}

/** GameMain @ 0x820C0378 | size: 0x7C8 */
static int GameMain() {
    const char* const assetPath = IsStartedFromDisc() ? s_discAssetFolder : s_devkitAssetFolder;
    grcDirtyDisc* const dirtyDisc = new grcDirtyDisc;
    g_dirtyDisc = dirtyDisc;
    dirtyDisc->m_pAssetPath = assetPath;
    SetupDirtyDisc();
    g_maxMounts = 20;
    g_packfileOpenFileCount = 100;
    XSetThreadProcessor(reinterpret_cast<void*>(intptr_t{-2}), 0);     // the current thread

    int ringBufferMegabytes = 8;
    int ringBufferSegments = 4;
    s_ringBufferSizeOption.Get(ringBufferMegabytes);
    s_ringBufferSegmentsOption.Get(ringBufferSegments);
    g_ringBufferPrimarySize = 0x8000;
    g_ringBufferSecondarySize = static_cast<uint32_t>(ringBufferMegabytes) << 20;
    g_ringBufferSegmentCount = static_cast<uint32_t>(ringBufferSegments);
    g_usesDoubleBuffer = !s_noDoubleBufferOption.IsSet();
    g_dynamicBufferCount = s_singleBufferVertsOption.IsSet() ? 1 : 4;

    // A second heap for the shell. The host's heap has no limits, so there it is not made.
    sysMemSimpleAllocator heap;
    g_hasGameHeap = true;
    if (!HOST_HEAP_IS_UNLIMITED) {
        sysMemSimpleAllocator_Constructor(&heap, 0x1B00000, 1);
    }

    const uint32_t seed = static_cast<uint32_t>(ReadTimeBase()) & 0x8FFFFFFF;
    g_prngState[0] = seed != 0 ? seed : 1;
    g_prngState[1] = (seed >> 16 | seed << 16) ^ seed;
    g_hasSpareNormalNumber = false;
    g_spareNormalNumber = 0.0f;

    if (!s_noClothNetOption.IsSet()) {
        g_clothNetOption.Set("");
    }
    g_optionNoFaceBlink.Set("");

    pgStreamer::Init();
    g_archiveRoot = s_discAssetFolder;
    CreateArchiveFolders();
    void* archiveMemory = nullptr;
    char mainArchive[0x100];        // the original leaves it uninitialized without a disc
    mainArchive[0] = '\0';
    if (IsStartedFromDisc()) {
        archiveMemory = LoadMainArchive(mainArchive);
    }
    MountArchives(mainArchive);

    g_pGameData = new gdGameData;
    g_pMatchData = new MatchScore;
    g_pGameData->CreateManagers();

    shShellParams params = {};
    params.m_maxContexts = 5;
    params.m_iopModuleFolder = "T:\\pong\\bin\\iop\\modules";
    params.m_assetFolder = GetAssetFolder();
    params.m_name = "pong";
    params.m_framelock = 1.0f;
    params.m_firstState = GAME_STATE_BOOT;
    params.m_callback = [] {};      // @ 0x8210CBD0, an empty function
    params.m_demoText = nullptr;
    params.m_maxShaderPresets = 0x200;
    params.m_heap = HOST_HEAP_IS_UNLIMITED ? nullptr : &heap;
    params.m_reservedAfterHeap = 0x40;
    params.m_reservedAtEnd = 4;
    g_pShell = new pongShell;
    g_pShell->Start(&params);
    g_isStarting = false;
    g_pShell->m_bUpdateEnabled = true;

    if (IsStartedFromDisc()) {
        UnmountMainArchive();
        sysMemAllocator_Free(archiveMemory);
    }

    g_pShell->m_bRunning = true;
    do {
        g_pShell->BeginUpdate();
        g_pShell->Update();
        g_pShell->EndUpdate();
        g_pShell->BeginRender();
        if (pongRenderThread* const thread = GetRunningRenderThread()) {
            thread->Sync();
        } else {
            DrawFrame();
        }
        g_pShell->EndFrame();
    } while (g_pShell->m_bRunning);

    if (pongRenderThread* const thread = GetRunningRenderThread()) {
        thread->Stop();
    }
    g_pShell->Stop();
    delete g_pShell;
    g_pShell = nullptr;
    delete static_cast<MatchScore*>(g_pMatchData);
    g_pMatchData = nullptr;
    delete g_pGameData;
    g_pGameData = nullptr;
    if (!HOST_HEAP_IS_UNLIMITED) {
        sysMemSimpleAllocator_Destroy(&heap);       // its destructor
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Start of the program
// ─────────────────────────────────────────────────────────────────────────────

static int s_mainDepth = 0;     // @ 0x82601E50

/** Part of rage_main_stub: starts the network. */
static void StartWinsock() {
    uint8_t params[13] = {sizeof(params), 1};   // XNetStartupParams: its size, then the flags
    XNetStartup(params);

    WSADATA data;
    if (xWSAStartup(2, &data) != 0) {
        rage_DebugLog("InitWinSock - Couldn't find a usable WinSock DLL");
    }
    if (data.wVersion != 2) {
        xWSACleanup();
        rage_DebugLog("InitWinSock - Couldn't find a usable WinSock DLL (version=%x)", data.wVersion);
    }
}

/** A file name from an option, or the default if the option has no value. */
static const char* GetPath(const sysParam& option, const char* defaultPath) {
    const char* const value = option.GetValue();
    return value != nullptr && value[0] != '\0' ? value : defaultPath;
}

/**
 * RunGame @ 0x82186780 | size: 0x5C
 *
 * Runs the game under an exception handler. Its filter (0x821867DC, compiler generated) takes every exception; the
 * result is then 1. Only Microsoft's compilers have such handlers: elsewhere the exception ends the program.
 */
static int RunGame() {
#ifdef _MSC_VER
    int result = 1;
    __try {
        result = GameMain();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rage_DebugLog("ExceptMain: Abnormal exit.");
    }
    return result;
#else
    return GameMain();
#endif
}

/**
 * rage_main_stub @ 0x82186970 | size: 0x278
 *
 * The arguments that the C runtime passes are replaced by the console's command
 * line. With the matching options, the heap reports what is allocated and what
 * has not been freed; the host's heap cannot do that.
 */
int rage_main_stub(void* argumentCountWord, void* argumentsPointer) {
    int argumentCount = static_cast<int>(reinterpret_cast<intptr_t>(argumentCountWord));
    const char** arguments = static_cast<const char**>(argumentsPointer);
    sysParam::GetArguments(argumentCount, arguments);

    if (++s_mainDepth <= 1) {
        StartWinsock();
    }
    sysParam::Parse(argumentCount, arguments);

    rageAllocator* const heap = rage_GetThreadAllocator();
    if (heap != nullptr) {
        if (s_breakOnAllocOption.IsSet()) {
            int allocId;
            s_breakOnAllocOption.Get(allocId);
            heap->vtable->SetBreakAllocId(heap, static_cast<uint32_t>(allocId));
        }
        heap->vtable->BeginLayer(heap);
        if (s_logMemoryOption.IsSet()) {
            heap->vtable->BeginLogging(heap, GetPath(s_logMemoryOption, "c:/logmemory.csv"),
                                       s_logAllocStackOption.IsSet());
        }
    }

    const int result = RunGame();

    if (heap != nullptr) {
        if (s_logMemoryOption.IsSet()) {
            heap->vtable->EndLogging(heap);
        }
        heap->vtable->EndLayer(heap, "Main()",
                               s_dumpLeaksOption.IsSet() ? GetPath(s_dumpLeaksOption, "c:/leaks.txt") : nullptr);
    }

    if (--s_mainDepth == 0) {
        xWSACleanup();
    }
    return result;
}
