/**
 * sysMemSimpleAllocator.cpp — rage::sysMemSimpleAllocator, the general heap
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The heap is a row of nodes, each a 16-byte header and its memory, up to the
 * end of the block. Neighbouring free nodes are always merged. The original
 * also checks the nodes on every call and reports damage to the debug print,
 * which is empty in this build; only SanityCheck has those checks here.
 *
 * Every free list but the last holds one size, so the best fit is nearly always
 * the first node of the first list that is not empty.
 */

#include "rage/debug_log.h"
#include "rage/sys_mem_simple_allocator.h"

#include "crt/crt_internal.h"
#include "rage/fiStreamBuf.h"
#include "rage/spin_lock.h"
#include "platform/host_address.h"
#include "rage/rage_allocator.h"

#include <cstddef>
#include <cstring>

extern "C" {
void MmFreePhysicalMemory(uint32_t type, void* address);    // @ 0x8258635C
}

/** Number of heaps whose log is open and counted. @ 0x825EBD20 */
uint32_t g_activeLoggingAllocatorCount = 0;

/** Bucket that new allocations belong to; only the low four bits count. @ 0x825EBCE4 */
uint32_t g_currentMemoryBucket = 0;

// Taken by Allocate, Free and SanityCheck of every heap. @ 0x825EBCF8
uint32_t g_allocatorLock = 0;

// Selects what new memory is filled with. @ 0x8260642D
extern "C" uint8_t g_fillWithAddresses = 0;

namespace {

// All pointers are 32-bit guest addresses, like in the heap object.
struct Node {
    uint32_t m_self;      // +0x00  own address, a guard against overruns
    uint32_t m_size;      // +0x04  bytes after the header
    uint32_t m_previous;  // +0x08  node before this one in memory
    uint32_t m_flags;     // +0x0C  bits 0-3 bucket, 4 allocated, 5 visited, 6-31 allocation number

    // Only in free nodes; the first bytes of the memory otherwise
    uint32_t m_previousFree;  // +0x10
    uint32_t m_nextFree;      // +0x14

    static constexpr uint32_t kHeaderSize = 0x10;
    static constexpr uint32_t kBucketMask = 0x0F;
    static constexpr uint32_t kAllocated = 0x10;
    static constexpr uint32_t kVisited = 0x20;      // only during SanityCheck
    static constexpr uint32_t kAllocIdShift = 6;
};

constexpr uint32_t kVtable = 0x82038C4C;
static_assert(offsetof(sysMemSimpleAllocator, m_logStream) == 0xBC, "offset of m_logStream");
static_assert(sizeof(sysMemSimpleAllocator) == 0xC4, "size of sysMemSimpleAllocator");
constexpr uint32_t kBaseVtable = 0x820332C4;    // rage::sysMemAllocator
constexpr uint8_t kOwnsMemory = 0x80;           // in m_flags

constexpr int kNumFreeLists = 16;
constexpr uint32_t kGranularity = 16;
constexpr uint32_t kAllocIdLimit = 0x04000000;  // does not fit in the flags any more

Node* ToNode(uint32_t address) {
    return static_cast<Node*>(HostPointer(address));
}

uint32_t ToAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

uint32_t HeapEnd(const sysMemSimpleAllocator* heap) {
    return heap->m_heapStart + heap->m_heapSize;
}

/** Address after a node, where the next one starts unless this is the last. */
uint32_t NodeEnd(const Node* node) {
    return ToAddress(node) + node->m_size + Node::kHeaderSize;
}

/** Node that follows in memory, or null. */
Node* NextNode(const sysMemSimpleAllocator* heap, const Node* node) {
    const uint32_t end = NodeEnd(node);
    return end < HeapEnd(heap) ? ToNode(end) : nullptr;
}

/** Free list for a size. The last one takes everything too large for the others. */
int FreeListIndex(uint32_t size) {
    const int index = static_cast<int32_t>(size) / static_cast<int32_t>(kGranularity);
    return index < kNumFreeLists - 1 ? index : kNumFreeLists - 1;
}

void RemoveFromFreeList(sysMemSimpleAllocator* heap, Node* node) {
    if (node->m_previousFree != 0) {
        ToNode(node->m_previousFree)->m_nextFree = node->m_nextFree;
    } else {
        heap->m_freeLists[FreeListIndex(node->m_size)] = node->m_nextFree;
    }
    if (node->m_nextFree != 0) {
        ToNode(node->m_nextFree)->m_previousFree = node->m_previousFree;
    }
}

void AddToFreeList(sysMemSimpleAllocator* heap, Node* node) {
    uint32_t& head = heap->m_freeLists[FreeListIndex(node->m_size)];
    node->m_nextFree = head;
    if (head != 0) {
        ToNode(head)->m_previousFree = ToAddress(node);
    }
    node->m_previousFree = 0;
    head = ToAddress(node);
}

/** Moves bytes from available to in use. */
void AddMemoryUsed(sysMemSimpleAllocator* heap, uint32_t size) {
    heap->m_bytesUsed += size;
    heap->m_bytesAvailable -= size;
}

/** Smallest free node with room for `size` bytes, or null. */
Node* FindFreeNode(const sysMemSimpleAllocator* heap, uint32_t size) {
    for (int list = FreeListIndex(size); list < kNumFreeLists; ++list) {
        Node* best = nullptr;
        uint32_t bestSize = UINT32_MAX;
        for (Node* node = ToNode(heap->m_freeLists[list]); node != nullptr; node = ToNode(node->m_nextFree)) {
            if (node->m_self != ToAddress(node)) {
                rage_DebugLog("sysMemSimpleAllocator::Allocate - memory node at %p had guard word trashed!\n\n"
                              "This usually means somebody overran an array between this Allocate call and the\n"
                              "immediately previous Allocate or Free call.", node);
            }
            if (node->m_size == size) {
                return node;
            }
            if (node->m_size > size && node->m_size < bestSize) {
                best = node;
                bestSize = node->m_size;
            }
        }
        if (best != nullptr) {
            return best;
        }
    }
    return nullptr;
}

/** Cuts a node down to `size` bytes and frees the rest, if that is worth a node. */
void SplitNode(sysMemSimpleAllocator* heap, Node* node, uint32_t size) {
    if (node->m_size <= size + Node::kHeaderSize) {
        return;
    }
    Node* rest = ToNode(ToAddress(node) + Node::kHeaderSize + size);
    rest->m_self = ToAddress(rest);
    rest->m_size = node->m_size - size - Node::kHeaderSize;
    rest->m_previous = ToAddress(node);
    rest->m_flags = 0;
    if (Node* next = NextNode(heap, rest)) {
        next->m_previous = ToAddress(rest);
    }
    node->m_size = size;
    AddToFreeList(heap, rest);
    AddMemoryUsed(heap, Node::kHeaderSize);
}

/** Adds the free node after `node` to it. `next` must be off the free lists. */
void MergeWithNext(sysMemSimpleAllocator* heap, Node* node, const Node* next) {
    node->m_size += next->m_size + Node::kHeaderSize;
    AddMemoryUsed(heap, 0u - Node::kHeaderSize);
    if (Node* afterNext = NextNode(heap, node)) {
        afterNext->m_previous = ToAddress(node);
    }
}

}  // namespace

/**
 * sysMemSimpleAllocator_Init @ 0x82187AE8 | size: 0xB8
 *
 * The heap starts with a single free node.
 */
void sysMemSimpleAllocator_Init(sysMemSimpleAllocator* heap, void* memory, uint32_t size) {
    const uint32_t start = (ToAddress(memory) + kGranularity - 1) & ~(kGranularity - 1);
    heap->m_allocation = ToAddress(memory);
    heap->m_heapStart = start;
    heap->m_heapSize = size + (heap->m_allocation - start);

    const uint32_t freeSize = heap->m_heapSize - Node::kHeaderSize;
    memset(heap->m_freeLists, 0, sizeof(heap->m_freeLists));
    heap->m_freeLists[FreeListIndex(freeSize)] = start;
    heap->m_bytesUsed = Node::kHeaderSize;
    heap->m_bytesAvailable = freeSize;
    memset(heap->m_bucketBytesUsed, 0, sizeof(heap->m_bucketBytesUsed));

    *ToNode(start) = {start, freeSize, 0, 0, 0, 0};

    heap->m_allocCount = 0;
    heap->m_breakAllocIndex = UINT32_MAX;
    heap->m_layerCount = 0;
    heap->m_logStream = 0;
}

/** sysMemSimpleAllocator_Constructor @ 0x82186CA8 | size: 0x94 — the size is rounded up to 64 KB */
void sysMemSimpleAllocator_Constructor(sysMemSimpleAllocator* heap, uint32_t heapSize, uint32_t reservedOption) {
    constexpr uint32_t kProtect = 0x20000004;
    const uint32_t alignedSize = (heapSize + 0xFFFF) & 0xFFFF0000;

    heap->m_vtable = kVtable;
    heap->m_requestedSize = heapSize;
    heap->m_reservedOption = static_cast<uint8_t>(reservedOption);
    heap->m_isLocked = 0;
    heap->m_flags |= kOwnsMemory;

    void* const memory = XPhysicalAlloc(alignedSize, -1, 0, kProtect);
    if (memory == nullptr) {
        rage_DebugLog("Unable to allocate %dK heap", static_cast<int32_t>(alignedSize) >> 10);
        return;     // The original goes on and writes the first node at address 0.
    }
    sysMemSimpleAllocator_Init(heap, memory, alignedSize);
}

void sysMemSimpleAllocator_ConstructorInPlace(sysMemSimpleAllocator* heap, void* memory, uint32_t heapSize,
                                              uint8_t reservedOption) {
    heap->m_vtable = kVtable;
    heap->m_requestedSize = heapSize;
    heap->m_reservedOption = reservedOption;
    heap->m_isLocked = 0;
    heap->m_flags &= static_cast<uint8_t>(~kOwnsMemory);
    sysMemSimpleAllocator_Init(heap, memory, heapSize);
}

/** sysMemSimpleAllocator_Destroy @ 0x82186D40 | size: 0x58 */
void sysMemSimpleAllocator_Destroy(sysMemSimpleAllocator* heap) {
    heap->m_vtable = kVtable;
    if ((heap->m_flags & kOwnsMemory) != 0) {
        MmFreePhysicalMemory(0, HostPointer(heap->m_allocation));
    }
    heap->m_vtable = kBaseVtable;
}

/**
 * FillNewMemory @ 0x821862A0 | size: 0xB8
 *
 * Fills new memory with 0xCD, or with the low byte of each
 * address if g_fillWithAddresses is set.
 */
extern "C" void FillNewMemory(uint8_t* memory, uint32_t size) {
    if (g_fillWithAddresses != 0) {
        for (uint32_t i = 0; i < size; ++i) {
            memory[i] = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(memory + i));
        }
        return;
    }
    for (uint32_t i = 0; i < size; ++i) {
        memory[i] = 0xCD;
    }
}

/**
 * AllocateNode @ 0x82186E40 | size: 0x338
 *
 * All memory is 16-byte aligned; the requested alignment is not looked at. When
 * no node is large enough the original reports it and then writes to the null
 * node; this returns null.
 */
static void* AllocateNode(sysMemSimpleAllocator* heap, uint32_t size) {
    if (heap->m_isLocked) {
        rage_DebugLog("Attempting to allocate %u bytes on a locked heap", size);
    }
    if (++heap->m_allocCount == heap->m_breakAllocIndex) {
        __builtin_debugtrap();
    }
    if (heap->m_allocCount == kAllocIdLimit) {
        rage_DebugLog("Alloc id counter wrapped, may get false hits on leaks.");
        heap->m_allocCount = 1;
    }

    if (size == 0) {
        size = 1;
    }
    size = (size + kGranularity - 1) & ~(kGranularity - 1);
    if (size > heap->m_bytesAvailable) {
        rage_DebugLog("Not enough memory to allocate %u bytes", size);
    }

    Node* node = FindFreeNode(heap, size);
    if (node == nullptr) {
        rage_DebugLog("Not enough memory to allocate %u bytes (fragmented) (largest available block = %u bytes)", size,
                      sysMemSimpleAllocator_GetLargestAvailableBlock(heap));
        return nullptr;
    }

    constexpr uint32_t kLowFlags = (1u << Node::kAllocIdShift) - 1;
    node->m_flags = ((node->m_flags | Node::kAllocated) & kLowFlags) |
                    (heap->m_allocCount << Node::kAllocIdShift);
    RemoveFromFreeList(heap, node);
    SplitNode(heap, node, size);
    AddMemoryUsed(heap, node->m_size);

    const uint32_t bucket = g_currentMemoryBucket & Node::kBucketMask;
    node->m_flags = (node->m_flags & ~Node::kBucketMask) | bucket;
    heap->m_bucketBytesUsed[bucket] += node->m_size;

    auto* memory = reinterpret_cast<uint8_t*>(node) + Node::kHeaderSize;
    FillNewMemory(memory, node->m_size);
    return memory;
}

/** sysMemSimpleAllocator_Allocate @ 0x82186DA0 | size: 0x50 */
void* sysMemSimpleAllocator_Allocate(sysMemSimpleAllocator* heap, uint32_t size, uint32_t /*alignment*/) {
    sysSpinLock_Enter(&g_allocatorLock);
    void* memory = AllocateNode(heap, size);
    sysSpinLock_Leave(&g_allocatorLock);
    return memory;
}

/**
 * FreeNode @ 0x821871C0 | size: 0x318
 *
 * Fills the memory with 0xDD, except its last 16 bytes, and merges the node
 * with free neighbors.
 */
static void FreeNode(sysMemSimpleAllocator* heap, void* memory) {
    if (heap->m_isLocked) {
        rage_DebugLog("Attempting to free memory from a locked heap (%p)", memory);
    }
    if (!sysMemSimpleAllocator_IsValidPointer(heap, memory)) {
        rage_DebugLog("Attempting to free memory not allocated from this heap");
    }
    Node* node = ToNode(ToAddress(memory) - Node::kHeaderSize);
    if ((node->m_flags & Node::kAllocated) == 0) {
        rage_DebugLog("sysMemSimpleAllocator::Free - memory at %p already marked free", memory);
    }
    node->m_flags &= ~Node::kAllocated;
    if (node->m_self != ToAddress(node)) {
        rage_DebugLog("sysMemSimpleAllocator::Free - memory at %p had guard word trashed!\n\n"
                      "This usually means somebody overran an array between this Free call\n"
                      "and the immediately previous Allocate or Free call.", memory);
    }

    auto* bytes = static_cast<uint8_t*>(memory);
    const uint32_t fillSize = node->m_size - Node::kHeaderSize;
    __builtin_memset(bytes, 0xDD, fillSize);

    AddMemoryUsed(heap, 0u - node->m_size);
    heap->m_bucketBytesUsed[node->m_flags & Node::kBucketMask] -= node->m_size;

    Node* next = NextNode(heap, node);
    if (next != nullptr && (next->m_flags & Node::kAllocated) == 0) {
        RemoveFromFreeList(heap, next);
        MergeWithNext(heap, node, next);
    }
    Node* previous = ToNode(node->m_previous);
    if (previous != nullptr && (previous->m_flags & Node::kAllocated) == 0) {
        RemoveFromFreeList(heap, previous);
        MergeWithNext(heap, previous, node);
        node = previous;
    }
    AddToFreeList(heap, node);
}

/** sysMemSimpleAllocator_Free @ 0x82187178 | size: 0x48 */
void sysMemSimpleAllocator_Free(sysMemSimpleAllocator* heap, void* memory) {
    sysSpinLock_Enter(&g_allocatorLock);
    FreeNode(heap, memory);
    sysSpinLock_Leave(&g_allocatorLock);
}

/**
 * GetSize @ 0x821874D8 | size: 0x80
 *
 * Size of an allocation, at least what was asked for; 0 if this heap has none
 * at that address.
 */
uint32_t sysMemSimpleAllocator_GetSize(const sysMemSimpleAllocator* heap, const void* memory) {
    const uint32_t address = ToAddress(memory);
    if (address < heap->m_heapStart || address >= HeapEnd(heap)) {
        return 0;
    }
    const Node* node = ToNode(address - Node::kHeaderSize);
    if ((node->m_flags & Node::kAllocated) == 0 || node->m_self != ToAddress(node)) {
        rage_DebugLog("sysMemSimpleAllocator::GetSize called on a free block or bogus pointer?");
        return 0;
    }
    return node->m_size;
}

/** GetMemoryUsed @ 0x82187840 | size: 0x20 — by one bucket, or in all for any other number */
uint32_t sysMemSimpleAllocator_GetMemoryUsed(const sysMemSimpleAllocator* heap, uint32_t bucket) {
    return bucket <= Node::kBucketMask ? heap->m_bucketBytesUsed[bucket] : heap->m_bytesUsed;
}

/** GetMemoryAvailable @ 0x82187838 | size: 0x8 */
uint32_t sysMemSimpleAllocator_GetMemoryAvailable(const sysMemSimpleAllocator* heap) {
    return heap->m_bytesAvailable;
}

/** GetLargestAvailableBlock @ 0x82186DF0 | size: 0x50 — it is in the last list that is not empty. The first list is not looked at. */
uint32_t sysMemSimpleAllocator_GetLargestAvailableBlock(const sysMemSimpleAllocator* heap) {
    uint32_t largest = 0;
    for (int list = kNumFreeLists - 1; list > 0; --list) {
        if (heap->m_freeLists[list] == 0) {
            continue;
        }
        for (const Node* node = ToNode(heap->m_freeLists[list]); node != nullptr; node = ToNode(node->m_nextFree)) {
            if (node->m_size > largest) {
                largest = node->m_size;
            }
        }
        break;
    }
    return largest;
}

/** SetBreakAllocId @ 0x82186D98 | size: 0x8 — stops in the debugger at that allocation */
void sysMemSimpleAllocator_SetBreakAllocId(sysMemSimpleAllocator* heap, uint32_t allocId) {
    heap->m_breakAllocIndex = allocId;
}

/** Lock @ 0x82187860 | size: 0x10 — a locked heap only reports when it is used */
void sysMemSimpleAllocator_Lock(sysMemSimpleAllocator* heap) {
    heap->m_isLocked = 1;
}

/** Unlock @ 0x82187870 | size: 0x10 */
void sysMemSimpleAllocator_Unlock(sysMemSimpleAllocator* heap) {
    heap->m_isLocked = 0;
}

/** SetLocked @ 0x82187880 | size: 0x30 — calls Lock or Unlock through the vtable */
void sysMemSimpleAllocator_SetLocked(sysMemSimpleAllocator* heap, bool locked) {
    if (locked) {
        sysMemSimpleAllocator_Lock(heap);
    } else {
        sysMemSimpleAllocator_Unlock(heap);
    }
}

/** IsLocked @ 0x821878B0 | size: 0x8 */
bool sysMemSimpleAllocator_IsLocked(const sysMemSimpleAllocator* heap) {
    return heap->m_isLocked != 0;
}

/** BeginLayer @ 0x821878B8 | size: 0x28 — there is room for four layers; this is not checked */
void sysMemSimpleAllocator_BeginLayer(sysMemSimpleAllocator* heap) {
    heap->m_layerStart[heap->m_layerCount] = heap->m_allocCount;
    ++heap->m_layerCount;
}

/**
 * EndLayer @ 0x821879B8 | size: 0x130
 *
 * Reports the allocations made since the matching BeginLayer that still exist,
 * and writes their numbers to a file if there is a path.
 */
void sysMemSimpleAllocator_EndLayer(sysMemSimpleAllocator* heap, const char* name, const char* path) {
    --heap->m_layerCount;
    const uint32_t firstAllocId = heap->m_layerStart[heap->m_layerCount];
    sysMemSimpleAllocator_SanityCheck(heap);

    fiStreamBuf* stream = path != nullptr ? fiStream_Create(path) : nullptr;
    rage_DebugLog("Memory leaks in layer '%s':", name);

    int numLeaks = 0;
    for (uint32_t address = heap->m_heapStart; address != HeapEnd(heap); address = NodeEnd(ToNode(address))) {
        const Node* node = ToNode(address);
        const uint32_t allocId = node->m_flags >> Node::kAllocIdShift;
        if ((node->m_flags & Node::kAllocated) == 0 || allocId <= firstAllocId) {
            continue;
        }
        rage_DebugLog("Leak allocid=%u, bucket=%u, size=%u bytes", allocId,
                      node->m_flags & Node::kBucketMask, node->m_size);
        if (stream != nullptr) {
            fiStreamBuf_Printf(stream, "%u\r\n", allocId);
        }
        ++numLeaks;
    }
    if (numLeaks != 0) {
        rage_DebugLog("%d leak(s) total", numLeaks);
    }
    if (stream != nullptr) {
        fiStreamBuf_Close(stream);
    }
}

/**
 * BeginLogging @ 0x821878E0 | size: 0x78
 *
 * Opens a log and writes its heading. Nothing found so far writes the lines
 * that the heading describes.
 */
void sysMemSimpleAllocator_BeginLogging(sysMemSimpleAllocator* heap, const char* path, bool counted) {
    if (counted) {
        ++g_activeLoggingAllocatorCount;
    }
    fiStreamBuf* stream = fiStream_Create(path);
    heap->m_logStream = ToAddress(stream);
    if (stream != nullptr) {
        fiStreamBuf_Printf(stream, "op,ptr,allocId,size,bucket,stack...\r\n");
    }
    heap->m_isLogCounted = counted;
}

/** EndLogging @ 0x82187958 | size: 0x60 */
void sysMemSimpleAllocator_EndLogging(sysMemSimpleAllocator* heap) {
    if (heap->m_logStream != 0) {
        fiStreamBuf_Close(static_cast<fiStreamBuf*>(HostPointer(heap->m_logStream)));
        heap->m_logStream = 0;
    }
    if (heap->m_isLogCounted != 0) {
        --g_activeLoggingAllocatorCount;
    }
}

/**
 * CheckNodes @ 0x821875E0 | size: 0x258
 *
 * Walks all nodes and all free lists and reports what is wrong. Nodes on a free
 * list are marked, so that a loop is seen and free nodes on no list are found.
 */
static void CheckNodes(sysMemSimpleAllocator* heap) {
    const uint32_t end = HeapEnd(heap);
    uint32_t overhead = 0;
    uint32_t free = 0;
    uint32_t used = 0;
    uint32_t address = heap->m_heapStart;
    for (uint32_t previous = 0; address < end; ) {
        const Node* const node = ToNode(address);
        if (node->m_size == 0) {
            rage_DebugLog("Node with size of zero found, this should never happen");
        }
        if (node->m_self != address) {
            rage_DebugLog("Trashed guard word found (maybe previous size was bad?)");
        }
        if (node->m_previous != previous) {
            rage_DebugLog("Prev node invalid %p->Prev=%p, expected %p", node, ToNode(node->m_previous), ToNode(previous));
        }
        overhead += Node::kHeaderSize;
        ((node->m_flags & Node::kAllocated) != 0 ? used : free) += node->m_size;
        previous = address;
        address = NodeEnd(node);
    }
    if (address != end) {
        rage_DebugLog("Last node had bad size, went off end of heap");
    }
    if (overhead + free + used != heap->m_heapSize) {
        rage_DebugLog("Counted up %u used, %u free, %u overhead, total was %u, expected %u", used, free, overhead,
                      overhead + free + used, heap->m_heapSize);
    }
    if (heap->m_bytesUsed + heap->m_bytesAvailable != heap->m_heapSize) {
        rage_DebugLog("Accumulated free counters don't match up");
    }
    if (free != heap->m_bytesAvailable) {
        rage_DebugLog("Accumulated free count doesn't match actual free");
    }

    for (const uint32_t head : heap->m_freeLists) {
        uint32_t previousFree = 0;
        for (uint32_t item = head; item != 0; item = ToNode(item)->m_nextFree) {
            Node* const node = ToNode(item);
            if (node->m_self != item) {
                rage_DebugLog("Trashed guard word found (free list is bad?)");
            }
            if ((node->m_flags & Node::kVisited) != 0) {
                rage_DebugLog("Loop in free list");
            }
            if ((node->m_flags & Node::kAllocated) != 0) {
                rage_DebugLog("Used item on free list");
            }
            if (node->m_previousFree != previousFree) {
                rage_DebugLog("Prev free isn't what we expected");
            }
            node->m_flags |= Node::kVisited;
            previousFree = item;
        }
    }

    for (address = heap->m_heapStart; address != end; ) {
        Node* const node = ToNode(address);
        const bool isAllocated = (node->m_flags & Node::kAllocated) != 0;
        const bool isVisited = (node->m_flags & Node::kVisited) != 0;
        if (isAllocated == isVisited) {
            rage_DebugLog("Used node not visited or vice versa");
        }
        address = NodeEnd(node);
        node->m_flags &= ~Node::kVisited;
    }
}

/** SanityCheck @ 0x82187588 | size: 0x58 */
void sysMemSimpleAllocator_SanityCheck(sysMemSimpleAllocator* heap) {
    sysSpinLock_Enter(&g_allocatorLock);
    CheckNodes(heap);
    sysSpinLock_Leave(&g_allocatorLock);
}

/** IsValidPointer @ 0x82187558 | size: 0x30 — whether an address is in the heap, after the first header */
bool sysMemSimpleAllocator_IsValidPointer(const sysMemSimpleAllocator* heap, const void* memory) {
    const uint32_t address = ToAddress(memory);
    return address >= heap->m_heapStart + Node::kHeaderSize && address < HeapEnd(heap);
}

/**
 * sysMemSimpleAllocator_DeletingDestructor @ 0x82186C58 | size: 0x50 — deleting destructor
 */
void sysMemSimpleAllocator_DeletingDestructor(sysMemSimpleAllocator* heap, uint32_t flags) {
    sysMemSimpleAllocator_Destroy(heap);
    if ((flags & 1) != 0) {
        rage_free(heap);
    }
}

/**
 * sysMemAllocator_DeletingDestructor @ 0x8212B098 | size: 0x48 — deleting
 * destructor of the base class rage::sysMemAllocator
 */
void sysMemAllocator_DeletingDestructor(sysMemSimpleAllocator* heap, uint32_t flags) {
    heap->m_vtable = kBaseVtable;
    if ((flags & 1) != 0) {
        rage_free(heap);
    }
}
