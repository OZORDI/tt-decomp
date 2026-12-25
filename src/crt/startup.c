/**
 * startup.c — CRT phase-1 startup helpers
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * This file lifts the CRT bootstrap routines executed from xstart:
 *   - __mainCRTStartup (the XEX entry point / CRT startup driver)
 *   - _heap_init_check
 *   - _initterm_e
 *   - _initterm
 *   - _initterm_e2
 *   - _cinit_setup
 *
 * Address notes:
 *   __mainCRTStartup @ 0x8242BD20
 *   _heap_init_check @ 0x8242C2C0
 *   _initterm_e      @ 0x8242C118
 *   _initterm        @ 0x8242C0A0
 *   _initterm_e2     @ 0x8242BFC0
 *   _cinit_setup     @ 0x8242FDC8
 */

#include "crt/crt_internal.h"

typedef int (*CrtInitResultFn)(void);
typedef void (*CrtInitVoidFn)(void);

typedef struct CrtListEntry {
    struct CrtListEntry* m_pNext;
    struct CrtListEntry* m_pPrev;
} CrtListEntry;

typedef struct CrtInitCallbackNode {
    CrtListEntry m_links;
    void (*m_callback)(int initFlag);
} CrtInitCallbackNode;

/* Per-thread CRT data (_tiddata), 0xCC bytes. */
typedef struct CrtFiberContext {
    uint32_t m_threadId;           /* +0x00 */
    int32_t  m_threadHandle;       /* +0x04  -1: none                     */
    uint8_t  m_errorStates[12];          /* +0x08 */
    uint32_t m_randSeed;           /* +0x14 */
    uint8_t  m_skippedAfterRandSeed[68];          /* +0x18 */
    uint32_t m_exceptionActions;   /* +0x5C  address of the default table */
    uint8_t  m_skippedAfterExceptionActions[108];         /* +0x60 */
} CrtFiberContext;

typedef struct CrtTlsDispatch {
    int (*m_tlsAlloc)(void (*destructor)(void*));
    void* (*m_tlsGetValue)(uint32_t tlsIndex);
    int (*m_tlsSetValue)(uint32_t tlsIndex, void* value);
    int (*m_tlsFree)(uint32_t tlsIndex);
} CrtTlsDispatch;

/* Tables of functions that the linker collects. Those of the image hold guest
 * addresses, which host code cannot call. The host runs its own constructors
 * before main(), so the tables are empty here. In the image they are:
 *   first  0x825B0000..0x825B000C   0x8242F650 (atexit table), 0x82436678
 *   second 0x825B09F4..0x825B0A00   0x82433448, 0x8243B380
 *   third  0x825B0010..0x825B09F0   C++ constructors of global objects */
static const CrtInitResultFn s_firstInitializers[]  = { NULL };
static const CrtInitResultFn s_secondInitializers[] = { NULL };
static const CrtInitVoidFn   s_constructors[]       = { NULL };
#define CRT_TABLE_END(table) ((table) + sizeof(table) / sizeof((table)[0]))

/* The kernel's debug monitor (import KeDebugMonitorData @ 0x820008F4). NULL
 * means that none is attached. Function 6 takes a stop notification. */
static void** s_debugMonitor = NULL;

/* Default exception action table, only ever compared by address. */
static const uint32_t kExceptionActionTable = 0x825B1090u;

/* Globals mirrored from binary data area */
void (*g_single_init_fn)(void) = NULL;                     /* @ 0x825B1298 */
int g_cinit_retval = -1;                                   /* @ 0x825B0A74 */
/* @ 0x825B0A30. As large as the RTL_CRITICAL_SECTION of xam/kernel.h. */
static uint64_t g_crt_init_critical_section[8];
static CrtListEntry g_crt_init_callback_list = {           /* @ 0x825B0A4C */
    &g_crt_init_callback_list,
    &g_crt_init_callback_list
};
static CrtInitCallbackNode g_cinit_list_node;              /* @ 0x825E6E78 */
static CrtTlsDispatch g_tls_dispatch;                      /* @ 0x825E6E84 */

void HalReturnToFirmware(uint32_t routine);                /* @ 0x82585E4C */
void RtlEnterCriticalSection(void* criticalSection);       /* @ 0x82585E0C */
void RtlLeaveCriticalSection(void* criticalSection);       /* @ 0x82585DFC */
int _KeTlsAlloc_thunk(void (*destructor)(void*));          /* @ 0x8242FB70 */
void* KeTlsGetValue_stub(uint32_t tlsIndex);               /* @ 0x8258621C (was ke_KeTlsGetValue_621C) */
int KeTlsSetValue_stub(uint32_t tlsIndex, void* value); /* @ 0x8258622C */
int KeTlsFree_stub(uint32_t tlsIndex);                  /* @ 0x8258624C */
extern const char* __imp_ExLoadedCommandLine;              /* @ 0x820008D4 */

/**
 * _crt_critsec_init @ 0x8242C178 | size: 0x6C
 *
 * Inserts/removes a callback node from the CRT init list under lock.
 */
void _crt_critsec_init(CrtListEntry* entry, int insert)
{
    RtlEnterCriticalSection(g_crt_init_critical_section);

    if (insert != 0) {
        CrtListEntry* head = &g_crt_init_callback_list;
        CrtListEntry* tail = head->m_pPrev;
        entry->m_pNext = head;
        entry->m_pPrev = tail;
        tail->m_pNext = entry;
        head->m_pPrev = entry;
    } else {
        CrtListEntry* next = entry->m_pNext;
        CrtListEntry* prev = entry->m_pPrev;
        prev->m_pNext = next;
        next->m_pPrev = prev;
    }

    RtlLeaveCriticalSection(g_crt_init_critical_section);
}

/**
 * _initterm_e @ 0x8242C118 | size: 0x60
 *
 * Runs every callback currently registered in the CRT init list.
 */
void _initterm_e(int initFlag)
{
    RtlEnterCriticalSection(g_crt_init_critical_section);

    CrtListEntry* head = &g_crt_init_callback_list;
    CrtListEntry* current = head->m_pNext;
    while (current != head) {
        CrtInitCallbackNode* node = (CrtInitCallbackNode*)current;
        current = current->m_pNext;
        node->m_callback(initFlag);
    }

    RtlLeaveCriticalSection(g_crt_init_critical_section);
}

/**
 * _initterm @ 0x8242C0A0 | size: 0x74
 *
 * Runs the first table of initializers.
 * Stops early if any initializer returns nonzero.
 */
int _initterm(void)
{
    const CrtInitResultFn* current = s_firstInitializers;
    const CrtInitResultFn* end = CRT_TABLE_END(s_firstInitializers);
    int result = 0;

    while (current < end && result == 0) {
        CrtInitResultFn fn = *current++;
        if (fn != NULL) {
            result = fn();
        }
    }

    return result;
}

/**
 * _initterm_e2 @ 0x8242BFC0 | size: 0xE0
 *
 * Executes staged startup tables:
 *   1) optional g_single_init_fn
 *   2) the second table, stopping at the first error
 *   3) the constructors (entries 0 and -1 are skipped)
 */
int _initterm_e2(int unused)
{
    (void)unused;

    if (g_single_init_fn != NULL) {
        g_single_init_fn();
    }

    const CrtInitResultFn* stage = s_secondInitializers;
    const CrtInitResultFn* stageEnd = CRT_TABLE_END(s_secondInitializers);
    int result = 0;

    while (stage < stageEnd) {
        if (result != 0) {
            return result;
        }

        CrtInitResultFn fn = *stage++;
        if (fn != NULL) {
            result = fn();
        }
    }

    if (result != 0) {
        return result;
    }

    const CrtInitVoidFn* run = s_constructors;
    const CrtInitVoidFn* runEnd = CRT_TABLE_END(s_constructors);
    while (run < runEnd) {
        intptr_t raw = (intptr_t)(*run++);
        if (raw != 0 && raw != -1) {
            ((CrtInitVoidFn)raw)();
        }
    }

    return 0;
}

/**
 * _get_xex_cmdline @ 0x8242BFB0 | size: 0x0C
 *
 * Returns the Xbox loader-provided command-line pointer imported through
 * __imp_ExLoadedCommandLine in the XEX import table.
 */
const char* _get_xex_cmdline(void)
{
    return __imp_ExLoadedCommandLine;
}

/**
 * _doexit_error @ 0x8242FB78 | size: 0x50
 *
 * Undoes _cinit_setup: frees the TLS slot and deletes the CRT's locks.
 */
void _doexit_error(void)
{
    if (g_cinit_retval != -1) {
        g_tls_dispatch.m_tlsFree((uint32_t)g_cinit_retval);
        g_cinit_retval = -1;
    }

    _tls_dtor_cleanup();
}

/**
 * _cinit_setup @ 0x8242FDC8 | size: 0x108
 *
 * Sets up TLS dispatch callbacks, runs __cinit_impl, allocates one TLS slot
 * with destructor thunk _crt_fiber_destroy, creates the fiber context,
 * and registers _crt_tls_callback in the CRT init callback list.
 */
int _cinit_setup(void)
{
    g_tls_dispatch.m_tlsAlloc = _KeTlsAlloc_thunk;
    g_tls_dispatch.m_tlsGetValue = KeTlsGetValue_stub;
    g_tls_dispatch.m_tlsSetValue = KeTlsSetValue_stub;
    g_tls_dispatch.m_tlsFree = KeTlsFree_stub;

    if (__cinit_impl() == 0) {
        _doexit_error();
        return 0;
    }

    g_cinit_retval = g_tls_dispatch.m_tlsAlloc(_crt_fiber_destroy);
    if (g_cinit_retval == -1) {
        _doexit_error();
        return 0;
    }

    CrtFiberContext* fiberContext = (CrtFiberContext*)_calloc_crt(1, sizeof(CrtFiberContext));
    if (fiberContext == NULL) {
        _doexit_error();
        return 0;
    }

    if (g_tls_dispatch.m_tlsSetValue((uint32_t)g_cinit_retval, fiberContext) == 0) {
        _doexit_error();
        return 0;
    }

    fiberContext->m_randSeed = 1;
    fiberContext->m_exceptionActions = kExceptionActionTable;
    fiberContext->m_threadId = (uint32_t)(uintptr_t)GetCurrentThreadId();
    fiberContext->m_threadHandle = -1;

    g_cinit_list_node.m_callback = _crt_tls_callback;
    _crt_critsec_init(&g_cinit_list_node.m_links, 1);
    return 1;
}

/**
 * _heap_init_check @ 0x8242C2C0 | size: 0x58
 *
 * Runs _heap_init_impl; on failure, notifies KeDebugMonitorData slot 6
 * with (2, 0), then returns to firmware routine 1.
 */
void _heap_init_check(void)
{
    if (_heap_init_impl() != 0) {
        return;
    }

    if (s_debugMonitor != NULL) {
        void (*notifyFailure)(int, int) = (void (*)(int, int))s_debugMonitor[6];
        notifyFailure(2, 0);
    }

    HalReturnToFirmware(1);
}

/**
 * _doexit_entry @ 0x8242FB60 | size: 0x10
 *
 * Runs the exit functions and returns to the caller.
 */
void _doexit_entry(void)
{
    _doexit(0, 0, 1);
}

/* ── Program entry ─────────────────────────────────────────────────────── */

void DbgPrint(const char* fmt, ...);                      /* @ 0x82585DCC */
void XamLoaderTerminateTitle(void);                       /* @ 0x82585D0C */

/* Nonzero if the title wants its command line split into arguments. */
extern void* g_xex_exec_info;                             /* @ 0x825E6E64 */

enum {
    kMaxArguments      = 16,   /* parsing stops after this many + 1 */
    kArgumentSlots     = 20,   /* +0x70 of the original's stack frame */
    kArgumentTextBytes = 304   /* +0xC0 of the original's stack frame */
};

static int IsBlank(char c)
{
    return c == ' ' || c == '\t';
}

/**
 * Splits a command line at blanks. A double quote switches "inside quotes" on or
 * off and is not copied; blanks inside quotes are kept.
 *
 * The original has this inline in __mainCRTStartup and does not check for the
 * end of the text buffer. Here the rest of the line is dropped.
 */
static int SplitCommandLine(const char* line, char* text, size_t textSize, char** argv)
{
    char* const textEnd = text + textSize - 1;
    int argc = 0;

    while (argc <= kMaxArguments) {
        while (IsBlank(*line)) {
            ++line;
        }
        if (*line == '\0' || text >= textEnd) {
            break;
        }

        argv[argc++] = text;
        int inQuotes = 0;
        for (; *line != '\0' && (inQuotes || !IsBlank(*line)); ++line) {
            if (*line == '"') {
                inQuotes = !inQuotes;
            } else if (text < textEnd) {
                *text++ = *line;
            }
        }
        *text = '\0';
        if (text < textEnd) {
            ++text;
        }
    }

    argv[argc] = NULL;
    return argc;
}

/**
 * __mainCRTStartup @ 0x8242BD20 | size: 0x1C8
 *
 * First function of the image. The host build does not use it: its C library
 * calls main() in rage_core_utils.cpp instead.
 *
 * The original first marks the atexit table as missing (both pointers -1), and
 * an initializer then creates it. Here _onexit creates it when needed, and the
 * pointers are left alone because constructors may have registered handlers.
 */
void __mainCRTStartup(void)
{
    char* argv[kArgumentSlots];
    char  argumentText[kArgumentTextBytes];
    int   argc = 0;
    char** arguments = NULL;

    _heap_init_check();
    _initterm_e(1);
    _cinit_setup();
    _initterm();          /* the original ignores all of these results */
    _initterm_e2(1);

    /* Nonzero: the title cannot run with the console's video settings. */
    if (_check_pal50_display() != 0) {
        _doexit_entry();
        XamLoaderTerminateTitle();
        return;
    }

    if (g_xex_exec_info != NULL) {
        const char* const commandLine = _get_xex_cmdline();
        argv[0] = NULL;
        arguments = argv;
        if (commandLine != NULL) {
            argc = SplitCommandLine(commandLine, argumentText,
                                    sizeof(argumentText), argv);
        }
    }

    const int exitCode = __crt_main_entry(argc, arguments);
    _doexit_entry();
    DbgPrint("[XAPI RETURN VALUE] %d\n", exitCode);
    XamLoaderTerminateTitle();
}
