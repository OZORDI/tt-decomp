/**
 * xapi_memory.c - the state of the memory
 * Rockstar Presents Table Tennis (Xbox 360)
 */

#include "xam/kernel.h"
#include "xam/xapi.h"

/** GlobalMemoryStatus @ 0x82566A48 | size: 0x80 */
void GlobalMemoryStatus(MEMORYSTATUS* status)
{
    const uint32_t kPageShift = 12;
    MM_STATISTICS statistics;
    statistics.Length = sizeof(statistics);
    MmQueryStatistics(&statistics);

    status->dwLength = sizeof(*status);
    status->dwMemoryLoad = 0;
    status->dwTotalPageFile = 0;
    status->dwAvailPageFile = 0;
    status->dwTotalPhys = statistics.TotalPhysicalPages << kPageShift;
    status->dwAvailPhys = statistics.TitleAvailablePages << kPageShift;
    status->dwTotalVirtual = statistics.TitleTotalVirtualMemoryBytes;
    status->dwAvailVirtual = statistics.TitleTotalVirtualMemoryBytes - statistics.TitleReservedVirtualMemoryBytes;
}
