/**
 * sysMemSimpleAllocator.cpp — rage::sysMemSimpleAllocator, the general heap
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The heap is a row of nodes, each a 16-byte header and its memory, up to the
 * end of the block. Neighbouring free nodes are always merged. The original
 * also checks the nodes on every call and reports damage to the debug print,
 * which is empty in this build; those checks are left out here.
 *
 * Every free list but the last holds one size, so the best fit is nearly always
 * the first node of the first list that is not empty.
 */

#include "sys_mem_simple_allocator.hpp"

extern "C" {
extern "C" void  rage_free(void* ptr);                                                // @ 0x820C00C0
void  rage_DebugLog(const char* format, ...);                              // @ 0x8240E6D0
void* sysMemSimpleAllocator_3650(const char* path);                        // @ 0x822E3650, creates a file stream
void  parStreamOutXml_vprintf(void* stream, const char* format, ...);      // @ 0x822E3E40
void  fiStreamBuf_Close_stub(void* stream);                                // @ 0x822E3B38
}

/** Number of heaps whose log is open and counted. @ 0x825EBD20 */
uint32_t g_activeLoggingAllocatorCount = 0;

/** Bucket that new allocations belong to; only the low four bits count. @ 0x825EBCE4 */
uint32_t g_currentMemoryBucket = 0;

namespace rage {

// Taken by Allocate, Free and SanityCheck of every heap. @ 0x825EBCF8
uint32_t g_sysMemAllocatorInitLock = 0;

// Selects what new memory is filled with. @ 0x8260642D
extern "C" uint8_t g_sysMemDebugFillFlag = 0;

namespace {

// All pointers are 32-bit guest addresses, like in XeTlsBlock.
struct Node {
    uint32_t m_self;      // +0x00  own address, a guard against overruns
    uint32_t m_size;      // +0x04  bytes after the header
    uint32_t m_previous;  // +0x08  node before this one in memory
    uint32_t m_flags;     // +0x0C  bits 0-3 bucket, 4 allocated, 6-31 allocation number

    // Only in free nodes; the first bytes of the memory otherwise
    uint32_t m_previousFree;  // +0x10
    uint32_t m_nextFree;      // +0x14

    static constexpr uint32_t kHeaderSize = 0x10;
    static constexpr uint32_t kBucketMask = 0x0F;
    static constexpr uint32_t kAllocated = 0x10;
    static constexpr uint32_t kAllocIdShift = 6;
};

constexpr int kNumFreeLists = 16;
constexpr uint32_t kGranularity = 16;
constexpr uint32_t kAllocIdLimit = 0x04000000;  // does not fit in the flags any more

Node* ToNode(uint32_t address) {
    return reinterpret_cast<Node*>(static_cast<uintptr_t>(address));
}

uint32_t ToAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

uint32_t HeapEnd(const XeTlsBlock* heap) {
    return heap->m_heapStart + heap->m_heapSize;
}

/** Address after a node, where the next one starts unless this is the last. */
uint32_t NodeEnd(const Node* node) {
    return ToAddress(node) + node->m_size + Node::kHeaderSize;
}

/** Node that follows in memory, or null. */
Node* NextNode(const XeTlsBlock* heap, const Node* node) {
    const uint32_t end = NodeEnd(node);
    return end < HeapEnd(heap) ? ToNode(end) : nullptr;
}

/** Free list for a size. The last one takes everything too large for the others. */
int FreeListIndex(uint32_t size) {
    const int index = static_cast<int32_t>(size) / static_cast<int32_t>(kGranularity);
    return index < kNumFreeLists - 1 ? index : kNumFreeLists - 1;
}

void RemoveFromFreeList(XeTlsBlock* heap, Node* node) {
    if (node->m_previousFree != 0) {
        ToNode(node->m_previousFree)->m_nextFree = node->m_nextFree;
    } else {
        heap->m_freeLists[FreeListIndex(node->m_size)] = node->m_nextFree;
    }
    if (node->m_nextFree != 0) {
        ToNode(node->m_nextFree)->m_previousFree = node->m_previousFree;
    }
}

void AddToFreeList(XeTlsBlock* heap, Node* node) {
    uint32_t& head = heap->m_freeLists[FreeListIndex(node->m_size)];
    node->m_nextFree = head;
    if (head != 0) {
        ToNode(head)->m_previousFree = ToAddress(node);
    }
    node->m_previousFree = 0;
    head = ToAddress(node);
}

/** Moves bytes from available to in use. */
void AddMemoryUsed(XeTlsBlock* heap, uint32_t size) {
    heap->m_unk54 += size;
    heap->m_largestFreeBlock -= size;
}

/** Smallest free node with room for `size` bytes, or null. */
Node* FindFreeNode(const XeTlsBlock* heap, uint32_t size) {
    for (int list = FreeListIndex(size); list < kNumFreeLists; ++list) {
        Node* best = nullptr;
        uint32_t bestSize = UINT32_MAX;
        for (Node* node = ToNode(heap->m_freeLists[list]); node != nullptr; node = ToNode(node->m_nextFree)) {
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
void SplitNode(XeTlsBlock* heap, Node* node, uint32_t size) {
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
void MergeWithNext(XeTlsBlock* heap, Node* node, const Node* next) {
    node->m_size += next->m_size + Node::kHeaderSize;
    AddMemoryUsed(heap, 0u - Node::kHeaderSize);
    if (Node* afterNext = NextNode(heap, node)) {
        afterNext->m_previous = ToAddress(node);
    }
}

}  // namespace

/**
 * sysMemSimpleAllocator_SpinAcquire @ 0x82187D90 | size: 0xB8
 *
 * Takes a lock that is 0 when free. Waits longer after each failure.
 */
extern "C" void sysMemSimpleAllocator_SpinAcquire(uint32_t* lock) {
    uint32_t delay = 8;
    while (!__sync_bool_compare_and_swap(lock, 0u, 1u)) {
        for (volatile uint32_t i = 0; i < delay; i = i + 1) {
        }
        if (delay < 0x4000) {
            delay <<= 1;
        }
    }
    __sync_synchronize();
}

static void ReleaseLock(uint32_t* lock) {
    __sync_synchronize();
    *lock = 0;
}

/**
 * rage_stricmp_6358 @ 0x821862A0 | size: 0xB8
 *
 * Despite its name, fills new memory: with 0xCD, or with the low byte of each
 * address if g_sysMemDebugFillFlag is set.
 */
extern "C" void rage_stricmp_6358(uint8_t* memory, uint32_t size) {
    if (g_sysMemDebugFillFlag != 0) {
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
 * Allocate @ 0x82186E40 | size: 0x338, called by vtable slot 1 (0x82186DA0 |
 * size: 0x50) with the lock taken
 *
 * All memory is 16-byte aligned; the requested alignment is not looked at. When
 * no node is large enough the original reports it and then writes to the null
 * node; this returns null.
 */
static void* AllocateNode(XeTlsBlock* heap, uint32_t size) {
    if (++heap->m_allocCount == heap->m_breakAllocIndex) {
        __builtin_debugtrap();
    }
    if (heap->m_allocCount == kAllocIdLimit) {
        heap->m_allocCount = 1;
    }

    if (size == 0) {
        size = 1;
    }
    size = (size + kGranularity - 1) & ~(kGranularity - 1);

    Node* node = FindFreeNode(heap, size);
    if (node == nullptr) {
        rage_DebugLog("Not enough memory to allocate %u bytes, largest block %u", size,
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
    heap->m_unk58[bucket] += node->m_size;

    auto* memory = reinterpret_cast<uint8_t*>(node) + Node::kHeaderSize;
    rage_stricmp_6358(memory, node->m_size);
    return memory;
}

void* sysMemSimpleAllocator_Allocate(XeTlsBlock* heap, uint32_t size, uint32_t /*alignment*/) {
    sysMemSimpleAllocator_SpinAcquire(&g_sysMemAllocatorInitLock);
    void* memory = AllocateNode(heap, size);
    ReleaseLock(&g_sysMemAllocatorInitLock);
    return memory;
}

/**
 * Free @ 0x821871C0 | size: 0x318, called by vtable slot 2 (0x82187178 | size:
 * 0x48) with the lock taken
 *
 * Fills the memory with 0xDD, except its last 16 bytes, and merges the node
 * with free neighbours.
 */
static void FreeNode(XeTlsBlock* heap, void* memory) {
    Node* node = ToNode(ToAddress(memory) - Node::kHeaderSize);
    node->m_flags &= ~Node::kAllocated;

    auto* bytes = static_cast<uint8_t*>(memory);
    const uint32_t fillSize = node->m_size - Node::kHeaderSize;
    __builtin_memset(bytes, 0xDD, fillSize);

    AddMemoryUsed(heap, 0u - node->m_size);
    heap->m_unk58[node->m_flags & Node::kBucketMask] -= node->m_size;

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

void sysMemSimpleAllocator_Free(XeTlsBlock* heap, void* memory) {
    sysMemSimpleAllocator_SpinAcquire(&g_sysMemAllocatorInitLock);
    FreeNode(heap, memory);
    ReleaseLock(&g_sysMemAllocatorInitLock);
}

/**
 * GetSize @ 0x821874D8 | size: 0x80
 *
 * Size of an allocation, at least what was asked for; 0 if this heap has none
 * at that address.
 */
uint32_t sysMemSimpleAllocator_GetSize(const XeTlsBlock* heap, const void* memory) {
    const uint32_t address = ToAddress(memory);
    if (address < heap->m_heapStart || address >= HeapEnd(heap)) {
        return 0;
    }
    const Node* node = ToNode(address - Node::kHeaderSize);
    if ((node->m_flags & Node::kAllocated) == 0 || node->m_self != ToAddress(node)) {
        return 0;
    }
    return node->m_size;
}

/** GetMemoryUsed @ 0x82187840 | size: 0x20 — by one bucket, or in all for any other number */
uint32_t sysMemSimpleAllocator_GetMemoryUsed(const XeTlsBlock* heap, uint32_t bucket) {
    return bucket <= Node::kBucketMask ? heap->m_unk58[bucket] : heap->m_unk54;
}

/** GetMemoryAvailable @ 0x82187838 | size: 0x8 */
uint32_t sysMemSimpleAllocator_GetMemoryAvailable(const XeTlsBlock* heap) {
    return heap->m_largestFreeBlock;
}

/** GetLargestAvailableBlock @ 0x82186DF0 | size: 0x50 — it is in the last list that is not empty */
uint32_t sysMemSimpleAllocator_GetLargestAvailableBlock(const XeTlsBlock* heap) {
    uint32_t largest = 0;
    for (int list = kNumFreeLists - 1; list >= 0; --list) {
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
void sysMemSimpleAllocator_SetBreakAllocId(XeTlsBlock* heap, uint32_t allocId) {
    heap->m_breakAllocIndex = allocId;
}

/** Lock @ 0x82187860 | size: 0x10 — a locked heap only reports when it is used */
void sysMemSimpleAllocator_Lock(XeTlsBlock* heap) {
    heap->m_isLocked = 1;
}

/** Unlock @ 0x82187870 | size: 0x10 */
void sysMemSimpleAllocator_Unlock(XeTlsBlock* heap) {
    heap->m_isLocked = 0;
}

/** SetLocked @ 0x82187880 | size: 0x30 — calls Lock or Unlock through the vtable */
void sysMemSimpleAllocator_SetLocked(XeTlsBlock* heap, bool locked) {
    if (locked) {
        sysMemSimpleAllocator_Lock(heap);
    } else {
        sysMemSimpleAllocator_Unlock(heap);
    }
}

/** IsLocked @ 0x821878B0 | size: 0x8 */
bool sysMemSimpleAllocator_IsLocked(const XeTlsBlock* heap) {
    return heap->m_isLocked != 0;
}

/** BeginLayer @ 0x821878B8 | size: 0x28 — there is room for four layers; this is not checked */
void sysMemSimpleAllocator_BeginLayer(XeTlsBlock* heap) {
    heap->m_unkA4[heap->m_snapshotIndex] = heap->m_allocCount;
    ++heap->m_snapshotIndex;
}

/**
 * EndLayer @ 0x821879B8 | size: 0x130
 *
 * Reports the allocations made since the matching BeginLayer that still exist,
 * and writes their numbers to a file if there is a path.
 */
void sysMemSimpleAllocator_EndLayer(XeTlsBlock* heap, const char* name, const char* path) {
    --heap->m_snapshotIndex;
    const uint32_t firstAllocId = heap->m_unkA4[heap->m_snapshotIndex];
    sysMemSimpleAllocator_SanityCheck(heap);

    void* stream = path != nullptr ? sysMemSimpleAllocator_3650(path) : nullptr;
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
            parStreamOutXml_vprintf(stream, "%u\r\n", allocId);
        }
        ++numLeaks;
    }
    if (numLeaks != 0) {
        rage_DebugLog("%d leak(s) total", numLeaks);
    }
    if (stream != nullptr) {
        fiStreamBuf_Close_stub(stream);
    }
}

/**
 * BeginLogging @ 0x821878E0 | size: 0x78
 *
 * Opens a log and writes its heading. Nothing found so far writes the lines
 * that the heading describes.
 */
void sysMemSimpleAllocator_BeginLogging(XeTlsBlock* heap, const char* path, bool counted) {
    if (counted) {
        ++g_activeLoggingAllocatorCount;
    }
    void* stream = sysMemSimpleAllocator_3650(path);
    heap->m_logStream = ToAddress(stream);
    if (stream != nullptr) {
        parStreamOutXml_vprintf(stream, "op,ptr,allocId,size,bucket,stack...\r\n");
    }
    heap->m_unkBA[0] = counted;
}

/** EndLogging @ 0x82187958 | size: 0x60 */
void sysMemSimpleAllocator_EndLogging(XeTlsBlock* heap) {
    if (heap->m_logStream != 0) {
        fiStreamBuf_Close_stub(ToNode(heap->m_logStream));
        heap->m_logStream = 0;
    }
    if (heap->m_unkBA[0] != 0) {
        --g_activeLoggingAllocatorCount;
    }
}

/**
 * SanityCheck @ 0x82187588 | size: 0x58, body @ 0x821875E0 | size: 0x258
 *
 * The original walks all nodes and free lists and only reports what is wrong
 * ("Prev node invalid", "Loop in free list", ...). As that goes to the empty
 * debug print the walk is left out.
 */
void sysMemSimpleAllocator_SanityCheck(XeTlsBlock* /*heap*/) {
    sysMemSimpleAllocator_SpinAcquire(&g_sysMemAllocatorInitLock);
    ReleaseLock(&g_sysMemAllocatorInitLock);
}

/** IsValidPointer @ 0x82187558 | size: 0x30 — whether an address is in the heap, after the first header */
bool sysMemSimpleAllocator_IsValidPointer(const XeTlsBlock* heap, const void* memory) {
    const uint32_t address = ToAddress(memory);
    return address >= heap->m_heapStart + Node::kHeaderSize && address < HeapEnd(heap);
}

/**
 * sysMemSimpleAllocator_vfn_0 @ 0x82186C58 | size: 0x50 — deleting destructor
 */
void sysMemSimpleAllocator_vfn_0(XeTlsBlock* heap, uint32_t flags) {
    XeTlsBlock_BindMainThread(heap);
    if ((flags & 1) != 0) {
        rage_free(heap);
    }
}

/**
 * sysMemAllocator_ScalarDtor_impl @ 0x8212B098 | size: 0x48 — deleting
 * destructor of the base class rage::sysMemAllocator
 */
void sysMemAllocator_ScalarDtor_impl(XeTlsBlock* heap, uint32_t flags) {
    heap->m_vtable = 0x820332C4;
    if ((flags & 1) != 0) {
        rage_free(heap);
    }
}

}  // namespace rage
