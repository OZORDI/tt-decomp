/**
 * entry.c - program entry and main thread heap creation
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 *   __mainCRTStartup                       (startup.c)
 *     __crt_main_entry
 *       sysMemAllocator_InitMainThread     makes the main heap
 *       rage_main_stub                     runs the game
 *
 * On the console r13 points to per-thread data. Word 0 of that data points to
 * the thread's static block, whose words +4 and +8 hold the thread's current
 * and base heap. g_sda_base stands for r13.
 */

#include "crt/crt_internal.h"
#include "rage/sys_mem_simple_allocator.h"

int  rage_main_stub(void* argc, void* argv);          /* @ 0x82186970 */
int  atexit(void (*fn)(void));
void rage_DebugLog(const char* format, ...);          /* @ 0x8240E6D0 */

extern uint32_t* g_sda_base;                          /* r13 */
extern uint32_t  g_allocatorInitFlag;                 /* @ 0x8271B1D8, bit 0: heap made */

/* @ 0x8271B114 */
static sysMemSimpleAllocator s_mainHeap;

enum {
    kMainHeapSize = 0x02C00000
};

/**
 * sysMemAllocator_DestroyMainHeap @ 0x825836E8 (was xe_get_thread_ctx_36E8) | size: 0x0C
 *
 * atexit handler that destroys the main heap.
 */
void sysMemAllocator_DestroyMainHeap(void)
{
    sysMemSimpleAllocator_Destroy(&s_mainHeap);
}

/**
 * sysMemAllocator_InitMainThread @ 0x820C0038 | size: 0x88
 *
 * Gives the calling thread the main heap if it has no heap yet. The heap is
 * created on first use.
 */
void sysMemAllocator_InitMainThread(void)
{
    /* On the host the block of a thread has its heap from the start, see
     * src/platform/host_thread.c, and there is nothing to set up. */
    if (g_sda_base == NULL || g_sda_base[0] == 0u) {
        return;
    }

    uint32_t* const threadData = (uint32_t*)(uintptr_t)g_sda_base[0];
    if (threadData[1] != 0u) {
        return;
    }

    if ((g_allocatorInitFlag & 1u) == 0u) {
        g_allocatorInitFlag |= 1u;
        sysMemSimpleAllocator_Constructor(&s_mainHeap, kMainHeapSize, 0u);
        atexit(sysMemAllocator_DestroyMainHeap);
    }

    threadData[1] = (uint32_t)(uintptr_t)&s_mainHeap;
    threadData[2] = (uint32_t)(uintptr_t)&s_mainHeap;
}

/**
 * __crt_main_entry @ 0x820C0128 | size: 0x44
 *
 * Sets up the main heap and runs the game. Returns the game's exit code.
 */
int __crt_main_entry(int argc, char** argv)
{
    sysMemAllocator_InitMainThread();
    return rage_main_stub((void*)(intptr_t)argc, argv);
}
