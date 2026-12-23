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
#include "rage/sys_mem_simple_allocator.h"
#include "globals.h"
#include "rage/archives.hpp"
#include "rage/dirty_disc.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiDevice.hpp"
#include "rage/fiPackfile.hpp"
#include "rage/game_loop_types.h"
#include "rage/pgStreamer.hpp"
#include "rage/rage_allocator.h"
#include "rage/sys_param.hpp"
#include "xam/winsock.h"
#include "xam/xapi.h"

extern "C" {
void rage_DebugLog(const char* format, ...);                // @ 0x8240E6D0, empty in the shipped game
int rage_main_stub(void* argumentCount, void* arguments);   // @ 0x82186970
void gameOptions_GetScreenSize(uint32_t* width, uint32_t* height);

// The game shell. These are the methods of the class of 0x820274B4, in src/rage/render_loop.c.
void gameLoop_init_C2D0(gameLoop* shell);                   // constructor @ 0x822BC2D0
void gameLoop_Init_8F30(gameLoop* shell, void* params);     // [1]  @ 0x82228F30
void gameLoop_Shutdown_94B8(gameLoop* shell);               // [2]  @ 0x822294B8
void gameLoop_Tick(gameLoop* shell);                        // [4]  @ 0x822297D8
void gameLoop_Update(gameLoop* shell);                      // [18] @ 0x82229768
void gameLoop_PreRender(gameLoop* shell);                   // [21] @ 0x82229938
void gameLoop_BeginRender(gameLoop* shell);                 // [23] @ 0x82229950
void gameLoop_Render(gameLoop* shell, uint8_t isForced);    // [25] @ 0x82229A58
void gameLoop_EndRender(gameLoop* shell);                   // [27] @ 0x82229AF8
void gameLoop_PostRender(gameLoop* shell);                  // [29] @ 0x82229BA0
void gameLoop_Present(gameLoop* shell);                     // [30] @ 0x82229F30
void rage_render_default(void);                             // @ 0x822C08D8
}

extern gameLoop* g_pShell;                                  // @ 0x825EAB30
extern void* g_pGameData;                                   // @ 0x825EAB28  the settings of the match
extern void* g_pMatchData;                                  // @ 0x825EAB2C  the score of the match

extern uint32_t g_ringBufferPrimarySize;                    // @ 0x825C9060
extern uint32_t g_ringBufferSecondarySize;                  // @ 0x825C9064
extern uint32_t g_ringBufferSegmentCount;                   // @ 0x825EB9E4
extern bool g_unk_825EB9EC;                                 // @ 0x825EB9EC  bit 0 of the flags that make the device
extern "C" int32_t g_dynamicBufferCount;                    // @ 0x825C9A6C
extern "C" uint32_t g_prngState[2];                         // @ 0x825CA2C8  value, carry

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
static sysParam s_noFaceBlinkOption("nofaceblink");                 // @ 0x825C9EC4
extern sysParam g_clothNetOption;                                   // @ 0x825CB958

static sysParam s_widthOption("width");                             // @ 0x825CB6F8
static sysParam s_heightOption("height");                           // @ 0x825CB70C

/** Part of the shell's Init, 0x82229048-0x82229074. Leaves a size without an option alone. */
void gameOptions_GetScreenSize(uint32_t* width, uint32_t* height) {
    s_widthOption.Get(reinterpret_cast<int&>(*width));
    s_heightOption.Get(reinterpret_cast<int&>(*height));
}

// ─────────────────────────────────────────────────────────────────────────────
// Main function of the game
// ─────────────────────────────────────────────────────────────────────────────

static const char s_discAssetFolder[] = "D:\\assets";               // @ 0x82027408
static const char s_devkitAssetFolder[] = "T:\\pong\\assets";       // @ 0x82027414

/** Draws the message about a disc that cannot be read (0x1D8 bytes, vtable @ 0x82034A68). */
struct grcDirtyDisc : fiDirtyDisc {
    ~grcDirtyDisc() override;
    void Draw() override;                   // TODO: @ 0x82150F70 and others, graphics code
    void Begin() override;

    const char* m_assetFolder;              // +0x04
    alignas(8) uint8_t m_setup[0x1D0];      // +0x08  grcSetup, constructor 0x8215CB60
};
/** new grcDirtyDisc, which is inlined in the original. */
grcDirtyDisc* grcDirtyDisc_Create();

/** Settings of the shell (0x30 bytes). */
struct GameShellParams {
    int32_t m_unk00;                // +0x00
    const char* m_iopModuleFolder;  // +0x04  not used on this console
    const char* m_assetFolder;      // +0x08
    const char* m_name;             // +0x0C
    float m_unk10;                  // +0x10
    int32_t m_unk14;                // +0x14
    void (*m_callback)();           // +0x18
    void* m_unk1C;                  // +0x1C
    int32_t m_unk20;                // +0x20
    sysMemSimpleAllocator* m_heap;             // +0x24
    int32_t m_unk28;                // +0x28
    int32_t m_unk2C;                // +0x2C
};

// Parts of the classes of 0x82027544 and 0x82027564. TODO: not decompiled.
void* pongMatchSettings_Create();                   // operator new(0x15C) and constructor 0x821C77E8
void pongMatchSettings_Init(void* settings);        // [1] @ 0x821C7948
void pongMatchSettings_Delete(void* settings);      // [0] @ 0x821C7900
void* pongMatchScore_Create();                      // operator new(0x130) and constructor 0x82100B78
void pongMatchScore_Delete(void* score);            // [0] @ 0x823083F8
gameLoop* gameShell_Create();                       // operator new(0x250) and constructor 0x822BC2D0
void gameShell_Delete(gameLoop* shell);             // [0] @ 0x822BC3D8

/** The thread that draws while a level is loaded. In src/game/match/render_thread.cpp. */
struct pongRenderThread;
extern "C" void rage_render_scene(void* thread);    // @ 0x822C0B18
extern "C" void rage_scene_cleanup(void* thread);   // @ 0x822C07E0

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
static void UnloadMainArchive(void* memory) {
    char root[0x100];
    std::snprintf(root, sizeof(root), "%s\\", g_archiveRoot);
    fiDevice::Unmount(root);
    delete g_archives[0].m_packfile;
    g_archives[0].m_packfile = nullptr;
    sysMemAllocator_Free(memory);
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
    rage_render_default();
    if (g_pShell->m_bFramePresented == 0) {
        gameLoop_Render(g_pShell, 1);
        gameLoop_EndRender(g_pShell);
        gameLoop_PostRender(g_pShell);
    }
}

/** The thread's byte +0x04 tells that it is running. */
static void* GetRunningRenderThread() {
    uint8_t* const thread = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(g_pShell->m_nUnknown556));
    return thread != nullptr && thread[4] != 0 ? thread : nullptr;
}

/** main @ 0x820C0378 | size: 0x7C8 */
static int GameMain() {
    grcDirtyDisc* const dirtyDisc = grcDirtyDisc_Create();
    g_dirtyDisc = dirtyDisc;
    dirtyDisc->m_assetFolder = IsStartedFromDisc() ? s_discAssetFolder : s_devkitAssetFolder;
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
    g_unk_825EB9EC = !s_noDoubleBufferOption.IsSet();
    g_dynamicBufferCount = s_singleBufferVertsOption.IsSet() ? 1 : 4;

    // A second heap for the shell. The host's heap has no limits, so there it is not made.
    static sysMemSimpleAllocator heap;         // on the stack in the original
    const bool hasHeap = rage_GetThreadAllocator() != nullptr;
    if (hasHeap) {
        sysMemSimpleAllocator_Constructor(&heap, 0x1B00000, 1);
    }

    int64_t ticks;
    QueryPerformanceCounter(&ticks);
    const uint32_t seed = static_cast<uint32_t>(ticks) & 0x8FFFFFFF;
    g_prngState[0] = seed != 0 ? seed : 1;
    g_prngState[1] = (seed >> 16 | seed << 16) ^ seed;

    if (!s_noClothNetOption.IsSet()) {
        g_clothNetOption.Set("");
    }
    s_noFaceBlinkOption.Set("");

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

    g_pGameData = pongMatchSettings_Create();
    g_pMatchData = pongMatchScore_Create();
    pongMatchSettings_Init(g_pGameData);

    GameShellParams params = {};
    params.m_unk00 = 5;
    params.m_iopModuleFolder = "T:\\pong\\bin\\iop\\modules";
    params.m_assetFolder = GetAssetFolder();
    params.m_name = "pong";
    params.m_unk10 = 1.0f;
    params.m_unk14 = 2;
    params.m_callback = [] {};      // @ 0x8210CBD0, an empty function
    params.m_unk1C = nullptr;
    params.m_unk20 = 0x200;
    params.m_heap = hasHeap ? &heap : nullptr;
    params.m_unk28 = 0x40;
    params.m_unk2C = 4;
    g_pShell = gameShell_Create();
    gameLoop_Init_8F30(g_pShell, &params);
    g_pShell->m_bUpdateEnabled = 1;

    if (IsStartedFromDisc()) {
        UnloadMainArchive(archiveMemory);
    }

    g_pShell->m_bUnknown488 = 1;
    do {
        gameLoop_Update(g_pShell);
        gameLoop_Tick(g_pShell);
        gameLoop_PreRender(g_pShell);
        gameLoop_BeginRender(g_pShell);
        if (void* const thread = GetRunningRenderThread()) {
            rage_render_scene(thread);
        } else {
            DrawFrame();
        }
        gameLoop_Present(g_pShell);
    } while (g_pShell->m_bUnknown488 != 0);

    if (void* const thread = GetRunningRenderThread()) {
        rage_scene_cleanup(thread);
    }
    gameLoop_Shutdown_94B8(g_pShell);
    gameShell_Delete(g_pShell);
    g_pShell = nullptr;
    pongMatchScore_Delete(g_pMatchData);
    g_pMatchData = nullptr;
    pongMatchSettings_Delete(g_pGameData);
    g_pGameData = nullptr;
    if (hasHeap) {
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

    // 0x82186780 puts an exception handler around the call that reports "ExceptMain: Abnormal exit."
    const int result = GameMain();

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
