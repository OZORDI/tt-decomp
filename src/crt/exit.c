/**
 * exit.c - atexit table and program exit
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The table is one heap block. g_atexit_table_end points to its FIRST entry
 * (the name is misleading) and g_atexit_table_cur to the next free one, so the
 * used entries are [g_atexit_table_end, g_atexit_table_cur).
 *
 * This atexit() replaces the host library's within the program. Its handlers
 * run from _doexit, so they do not run if the host simply returns from main().
 */

#include "crt/crt_internal.h"

typedef void (*CrtExitFn)(void);

extern void**   g_atexit_table_cur;   /* @ 0x82733048 */
extern void**   g_atexit_table_end;   /* @ 0x8273304C - start of the table */

extern uint32_t g_doexit_flag;        /* @ 0x825E6E6C - third argument of _doexit */
extern uint32_t g_doexit_type;        /* @ 0x825E6E70 - 1 once _doexit has begun  */
extern uint8_t  g_doexit_called;      /* @ 0x825E6E74 - 1 once it has finished    */

/* Bounds of two linker tables of exit functions. In the image
 * [0x825B0A0C, 0x825B0A14) holds one library function (0x82433570), and
 * [0x825B0A18, 0x825B0A1C) is empty. The host library does its own clean-up, so
 * all four pointers stay NULL here. */
extern void** g_on_exit_start;
extern void** g_on_exit_end;
extern void** g_exit_start;
extern void** g_exit_end;

void KeBugCheck(uint32_t code);       /* @ 0x8258627C */

enum {
    kExitLock        = 8,
    kMaxGrowthBytes  = 0x800,
    kMinGrowthCount  = 4,             /* 16 bytes in the original */
    kFirstTableCount = 32
};

/* Size of the table. The original asks the heap for it (_msize, 0x82433B28). */
static size_t s_tableBytes = 0;

/** Enlarges the table to newBytes, keeping its contents. */
static int ExitTable_Resize(size_t newBytes)
{
    const size_t used = (size_t)(g_atexit_table_cur - g_atexit_table_end);
    void** table = (void**)_realloc_crt(g_atexit_table_end, newBytes);
    if (table == NULL) {
        return 0;
    }
    g_atexit_table_end = table;
    g_atexit_table_cur = table + used;
    s_tableBytes = newBytes;
    return 1;
}

/** Makes sure that one more entry fits. */
static int ExitTable_Reserve(void)
{
    if (g_atexit_table_end == NULL) {
        /* The original makes the first table in a start-up initializer. */
        return ExitTable_Resize(kFirstTableCount * sizeof(void*));
    }

    const size_t needed =
        (size_t)(g_atexit_table_cur - g_atexit_table_end + 1) * sizeof(void*);
    if (s_tableBytes >= needed) {
        return 1;
    }

    /* Double the table, by at most 2 KB, or else add a few entries. */
    const size_t growth =
        s_tableBytes < kMaxGrowthBytes ? s_tableBytes : (size_t)kMaxGrowthBytes;
    return ExitTable_Resize(s_tableBytes + growth)
        || ExitTable_Resize(s_tableBytes + kMinGrowthCount * sizeof(void*));
}

/**
 * _onexit @ 0x8242F6B0 | size: 0x100
 *
 * Adds a function to the table. Returns the function, or NULL if out of memory.
 */
void* _onexit(void (*fn)(void))
{
    void* result = NULL;

    _crt_spinlock_acquire(kExitLock);
    if (g_atexit_table_cur >= g_atexit_table_end && ExitTable_Reserve()) {
        *g_atexit_table_cur++ = (void*)(uintptr_t)fn;
        result = (void*)(uintptr_t)fn;
    }
    _crt_spinlock_release(kExitLock);
    return result;
}

/** atexit @ 0x8242F7D0 | size: 0x28 - returns 0, or -1 on failure. */
int atexit(void (*fn)(void))
{
    return _onexit(fn) != NULL ? 0 : -1;
}

/**
 * _run_table @ 0x8242F970 | size: 0x58
 *
 * Calls every non-NULL function in [start, end), first to last.
 */
void _run_table(void** start, void** end)
{
    for (void** entry = start; entry < end; ++entry) {
        if (*entry != NULL) {
            ((CrtExitFn)(uintptr_t)*entry)();
        }
    }
}

/**
 * _doexit @ 0x8242F9D0 | size: 0x10C
 *
 * Runs the exit functions, newest first.
 *
 * @param exitCode        Not used; the original ignores it too.
 * @param quick           Nonzero skips the atexit table.
 * @param returnToCaller  Zero ends the title through KeBugCheck(0).
 */
void _doexit(int exitCode, int quick, int returnToCaller)
{
    (void)exitCode;

    _crt_spinlock_acquire(kExitLock);
    if (g_doexit_called != 1) {
        if (g_doexit_type == 1) {
            /* A second call. The original leaves without releasing the lock,
             * which only works because KeBugCheck does not return. */
            KeBugCheck(0);
            return;
        }

        g_doexit_type = 1;
        g_doexit_flag = (uint8_t)returnToCaller;

        if (quick == 0) {
            if (g_atexit_table_end != NULL) {
                /* The globals are read again on each pass because a handler may
                 * register another one. */
                while (--g_atexit_table_cur >= g_atexit_table_end) {
                    if (*g_atexit_table_cur != NULL) {
                        ((CrtExitFn)(uintptr_t)*g_atexit_table_cur)();
                    }
                }
            }
            _run_table(g_on_exit_start, g_on_exit_end);
        }
        _run_table(g_exit_start, g_exit_end);
    }

    if (returnToCaller != 0) {
        _crt_spinlock_release(kExitLock);
        return;
    }
    KeBugCheck(0);
}
