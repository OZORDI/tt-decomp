/**
 * pong_misc.cpp — Small game functions without a file of their own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Several work on structures that are only partly known. Those are declared
 * here with just the fields used, laid out as in the original (32-bit
 * pointers); see each function for what has been established.
 */

#include "pong_misc.hpp"

#include <cstring>

extern void rage_debugLog(const char* fmt, ...);                      // @ 0x8240E6D0 - does nothing in the shipped game
extern void fsmMachine_SetNextState(void* hsmContext, int stateIndex);    // @ 0x82222800 (was hsmContext_SetNextState)
extern "C" void rage_free(void* ptr);                                            // @ 0x820C00C0

// Kernel wrappers. Handles are thread, event and semaphore handles.
extern "C" {
uint32_t sysThread_WaitTimeout(void* handle, uint32_t milliseconds) __asm__("_sysThread_WaitTimeout");  // @ 0x8242C3B8
uint32_t sysIpcThread_Suspend(void* threadHandle) __asm__("_pg_B850");                         // @ 0x8242B850
void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");                          // @ 0x82566F10
void pg_6EB0_g(int32_t exitCode) __asm__("_pg_6EB0_g");                                        // @ 0x82566EB0 - ends this thread
void sysIpcReleaseSema(void* semaphore, int32_t count, int32_t* outPrevious) __asm__("_sysIpcReleaseSema");  // @ 0x82566DC0 (was pg_6DC0_g) - releases
void* pg_B760(uint32_t access, int32_t inherit, int32_t threadId) __asm__("_pg_B760");         // @ 0x8242B760 - opens a thread
void sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");                                   // @ 0x82566C40 (was pg_6C40_g) - sets an event
void sysIpcResetEvent(void* event) __asm__("_sysIpcResetEvent");                               // @ 0x82566ED8 (was pg_6ED8_g) - clears an event
}

static const uint32_t kWaitForever = 0xFFFFFFFF;

// ─────────────────────────────────────────────────────────────────────────────
// State machines
// ─────────────────────────────────────────────────────────────────────────────

/**
 * fsmMachine::~fsmMachine @ 0x822227A8 | size: 0x58
 *
 * The deleting destructor @ 0x82222758 is this plus freeing the object.
 */
fsmMachine::~fsmMachine() {
    if (m_ppStates != nullptr) {
        rage_free(m_ppStates);
        m_ppStates = nullptr;
    }
}

namespace {

// An object, a function of it and two words copied with them.
struct SyncCallback {
    uint32_t m_object;                       // +0x00
    uint32_t m_function;                     // +0x04
    uint32_t m_unk08;                        // +0x08
    uint32_t m_unk0C;                        // +0x0C
};

struct SyncStateMachine {
    void** m_vtable;                         // +0x00
};

}  // namespace

/**
 * StartFromSyncState @ 0x823961F0 | size: 0x114
 *
 * Starts the state machine at ctx +0x408 in state 2, unless it has already been
 * started. The name comes from the function's own log message. ctx is passed on
 * as a raw pointer because its class has not been identified.
 */
void StartFromSyncState(void* ctx, uint32_t param, float time, const char* name) {
    uint8_t* const base = static_cast<uint8_t*>(ctx);
    uint8_t* const machine = base + 0x408;
    uint32_t& started = *reinterpret_cast<uint32_t*>(machine + 0x3C);
    if (started != 0) {
        return;
    }

    rage_debugLog("StartFromSyncState %s", name);

    typedef void (*ResetFn)(void* machine);
    reinterpret_cast<ResetFn>(reinterpret_cast<SyncStateMachine*>(machine)->m_vtable[3])(machine);

    // Guest addresses of two functions of ctx: the first copies out a word of the
    // object at +0x34 (0x82396690), the second the word at +0x3E0 (0x823966A0).
    const uint32_t object = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ctx));
    *reinterpret_cast<uint32_t*>(machine + 0x34) = param;
    started = 1;
    *reinterpret_cast<SyncCallback*>(machine + 0x14) = {object, 0x82396690, 0, 4};
    *reinterpret_cast<SyncCallback*>(machine + 0x24) = {object, 0x823966A0, 0, 4};

    fsmMachine_SetNextState(machine, 2);
    *reinterpret_cast<float*>(base + 0x440) = time;
}

/**
 * io_ProcessStateTransition @ 0x822F9B88 | size: 0x9C
 *
 * Handles a pending request once: marks it handled, performs the action, and
 * unless the game loop's flags at +0x240 and +0x242 are both clear, deactivates
 * the credits roll.
 */
void io_ProcessStateTransition(io* self) {
    if (self->m_stateFlag2 == 0) {
        return;
    }
    self->m_stateFlag1 = 1;
    self->m_stateFlag2 = 0;

    const uint8_t performed = io_ExecuteStateAction(self);
    LoopObject* const loop = g_pShell;
    if (performed != 0) {
        loop->m_counter--;
    }
    if (loop->m_pauseFlag != 0 || loop->m_activeFlag != 0) {
        CreditsRoll_Deactivate(g_creditsRoll, 0, 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Worker threads
// ─────────────────────────────────────────────────────────────────────────────

extern "C" void pg_1448_g(void* self) __asm__("_pg_1448_g");          // @ 0x823D1448

/** pg_1320_g @ 0x823D1320 | size: 0x18 — entry point of the network loading thread. */
void pg_1320_g(void* netLoadingThread) {
    pg_1448_g(netLoadingThread);
    pg_6EB0_g(0);
}

namespace {

struct ThreadChannel {
    uint8_t m_bThreadRunning;                // +0x00
    uint8_t m_unk01;                         // +0x01
    uint8_t m_pad02;                         // +0x02
    uint8_t m_unk03;                         // +0x03
    uint8_t m_pad04;                         // +0x04
    uint8_t m_unk05;                         // +0x05  set to 1 here
    uint8_t m_pad06[26];                     // +0x06
    int32_t m_threadId;                      // +0x20
    void* m_hThreadSemaphore;                // +0x24
    uint8_t m_pad28[4];                      // +0x28
    void* m_hIdleObject;                     // +0x2C
    void* m_hLock;                           // +0x30  semaphore held throughout
};

}  // namespace

/**
 * pg_8058 @ 0x822E8058 | size: 0xF0
 *
 * Under the channel's lock: if neither flag at +0x01 and +0x03 is set, waits
 * for the channel to go idle, then suspends its thread if one is running.
 */
void pg_8058(void* channelContext) {
    ThreadChannel* const channel = static_cast<ThreadChannel*>(channelContext);

    sysThread_WaitTimeout(channel->m_hLock, kWaitForever);
    if (channel->m_unk01 == 0 && channel->m_unk03 == 0) {
        sysThread_WaitTimeout(channel->m_hIdleObject, kWaitForever);
        channel->m_unk05 = 1;

        if (channel->m_bThreadRunning != 0 && channel->m_unk01 == 0 && channel->m_threadId != -1) {
            sysThread_WaitTimeout(channel->m_hThreadSemaphore, kWaitForever);
            void* const thread = pg_B760(0x001F03FF, 0, channel->m_threadId);
            if (thread != nullptr) {
                sysIpcThread_Suspend(thread);
                sysIpcHandle_Close(thread);
            }
            sysIpcReleaseSema(channel->m_hThreadSemaphore, 1, nullptr);
            channel->m_bThreadRunning = 0;
        }
    }
    sysIpcReleaseSema(channel->m_hLock, 1, nullptr);
}

namespace {

struct AsyncReader {
    uint8_t m_pad00[28];                     // +0x00
    uint32_t m_unk1C;                        // +0x1C
    uint32_t m_unk20;                        // +0x20
    uint32_t m_unk24;                        // +0x24
    uint32_t m_unk28;                        // +0x28
    int32_t m_state;                         // +0x2C  0 = reset, 1 = read pending
    void* m_hReadDone;                       // +0x30
    void* m_hFile;                           // +0x34
};

}  // namespace

// @ 0x82373368 - told about the state change; its arguments are not understood
extern "C" void xam_3368_g(void* self, void* owner, int32_t arg2, int32_t arg3) __asm__("_xam_3368_g");

/**
 * pg_6708_g @ 0x82426708 | size: 0xB8
 *
 * Resets a reader: waits up to five seconds for a pending read, closes its
 * handle and clears its counters.
 */
void pg_6708_g(void* resetContext) {
    AsyncReader* const reader = static_cast<AsyncReader*>(resetContext);

    if (reader->m_state == 1) {
        rage_debugLog("Reset() called while read is pending");
        sysThread_WaitTimeout(reader->m_hReadDone, 5000);
    }
    if (reader->m_hFile != nullptr) {
        sysIpcHandle_Close(reader->m_hFile);
        reader->m_hFile = nullptr;
    }

    reader->m_unk24 = 0;
    reader->m_unk20 = 0;
    reader->m_unk28 = 0;
    reader->m_unk1C = 0;
    if (reader->m_state != 0) {
        reader->m_state = 0;
        xam_3368_g(reader, reader, 0, 0);
    }
}

namespace {

struct ThreadStarter {
    uint8_t m_pad00[4];                      // +0x00
    uint8_t m_bRunning;                      // +0x04
    uint8_t m_pad05[2];                      // +0x05
    uint8_t m_unk07;                         // +0x07
    uint8_t m_pad08[12];                     // +0x08
    void* m_hEvent14;                        // +0x14
    uint8_t m_pad18[4];                      // +0x18
    void* m_hEvent1C;                        // +0x1C
    uint8_t m_pad20[4];                      // +0x20
    void* m_hStarted;                        // +0x24
    uint8_t m_pad28[20];                     // +0x28
    uint32_t m_params[4];                    // +0x3C
};

}  // namespace

extern "C" void game_7868(void* object, int32_t enable) __asm__("_game_7868");    // @ 0x82227868
extern "C" void* g_binkVideoPlayer;                                   // @ 0x825EB988 - in fact the graphics device
extern void* g_pDrawBucketManager;
extern void* lbl_82606600;                                            // event handle
extern uint8_t lbl_825C40FF;

/**
 * pg_0708_g @ 0x822C0708 | size: 0xD8
 *
 * Hands the graphics device over to a waiting worker thread, copies the four
 * parameter words to it, wakes it and waits for it to report that it started.
 * Which thread this is has not been worked out.
 */
void pg_0708_g(void* requestContext, const void* params, uint8_t flag) {
    ThreadStarter* const starter = static_cast<ThreadStarter*>(requestContext);

    if (starter->m_bRunning != 0) {
        rage_debugLog("attempting to start thread when it is already running");
        return;
    }

    game_7868(g_pDrawBucketManager, 1);
    sysIpcResetEvent(lbl_82606600);
    grcDevice_ReleaseThreadOwnership(g_binkVideoPlayer);

    std::memcpy(starter->m_params, params, sizeof(starter->m_params));
    starter->m_unk07 = flag;
    sysIpcSetEvent(starter->m_hEvent1C);
    sysIpcSetEvent(starter->m_hEvent14);
    sysThread_WaitTimeout(starter->m_hStarted, kWaitForever);
    if (starter->m_unk07 != 0) {
        sysIpcSetEvent(starter->m_hEvent14);
    }

    starter->m_bRunning = 1;
    lbl_825C40FF = 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Umpire
// ─────────────────────────────────────────────────────────────────────────────

namespace {

struct NamedNode {
    uint8_t m_pad00[20];                     // +0x00
    const char* m_pName;                     // +0x14
    uint8_t m_pad18[56];                     // +0x18
    float m_unk50;                           // +0x50
    uint8_t m_pad54[100];                    // +0x54
    NamedNode* m_pNext;                      // +0xB8
};

struct NamedNodeOwner {
    uint8_t m_pad00[20];                     // +0x00
    NamedNode* m_pFirst;                     // +0x14
};

struct RegistryRecord {
    uint8_t m_pad00[28];                     // +0x00
    const char* m_pName;                     // +0x1C
};

struct InputStatus {
    uint8_t m_pad00[40];                     // +0x00
    uint32_t m_recordKey;                    // +0x28
    uint8_t m_pad2C[20];                     // +0x2C
    uint8_t m_unk40;                         // +0x40  tested for message 0x82D
    uint8_t m_unk41;                         // +0x41  tested for message 0x82E
};

}  // namespace

extern "C" void* xmlNodeStruct_GetChild(void* registry, uint32_t key) __asm__("_xmlNodeStruct_GetChild");  // @ 0x821DC2A0 (was pg_C2A0_g) - looks up a record
extern "C" void util_E8E8(void* owner, const char* nodeName, const char* animName,
                          int32_t flag) __asm__("_util_E8E8");                      // @ 0x8237E8E8
extern void* g_pLevelDataManager;                                     // registry
extern void* g_pGameData;                                             // @ 0x825EAB28

/**
 * pg_EBC8_h @ 0x8237EBC8 | size: 0x160
 *
 * On message 0x82D or 0x82E, makes the judge point left or right and then sit.
 * The sides swap if the judge's node has a negative (or NaN) value at +0x50.
 */
void pg_EBC8_h(void* context, const void* message) {
    NamedNodeOwner* const owner = static_cast<NamedNodeOwner*>(context);
    const InputStatus* const input = static_cast<const InputStatus*>(g_pGameData);

    const char* const name = static_cast<RegistryRecord*>(xmlNodeStruct_GetChild(g_pLevelDataManager, input->m_recordKey))->m_pName;
    if (name == nullptr) {
        return;
    }

    bool keepSides = true;
    for (const NamedNode* node = owner->m_pFirst; node != nullptr; node = node->m_pNext) {
        if (std::strcmp(name, node->m_pName) == 0) {
            keepSides = node->m_unk50 >= 0.0f;
            break;
        }
    }

    bool selected;
    switch (*static_cast<const uint16_t*>(message)) {
    case 0x82D:
        selected = input->m_unk40 != 0;
        break;
    case 0x82E:
        selected = input->m_unk41 != 0;
        break;
    default:
        return;
    }

    util_E8E8(owner, name, selected == keepSides ? "jdg_pnt_lft" : "jdg_pnt_rgt", 1);
    util_E8E8(owner, name, "jdg_sit_stn", 0);
}
