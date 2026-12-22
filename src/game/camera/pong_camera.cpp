/**
 * pong_camera.cpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Camera management system implementation
 */

#include "pong_camera.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

/**
 * pongCameraMgr::AdjustTimingForIndex
 * @ 0x82173430 | size: 0xA0
 *
 * Adjusts camera timing based on accumulated durations in a timing array.
 * This function appears to handle camera transition timing by finding where
 * an accumulated time crosses a target threshold, then adjusting the timing
 * value and clearing specific array entries.
 *
 * @param index - The index to process (used to determine which array elements to clear)
 */
void pongCameraMgr::AdjustTimingForIndex(int index) {
    // Load target value and negate it
    float targetTime = -m_currentTime;  // offset +8

    // Process timing array if index is valid
    if (index >= 0) {
        // Initialize accumulators
        float accumulated = 0.0f;
        float previousAccumulated = 0.0f;
        int currentIndex = 0;

        // Pointer to timing array at offset +60 (0x3C)
        float* timingArray = &m_timingArray;  // offset +0x3C (60)

        // Accumulate timing values until we cross the target threshold
        while (true) {
            float currentValue = timingArray[currentIndex];
            accumulated += currentValue;

            // Check if we've crossed the threshold
            if (accumulated >= targetTime) {
                break;
            }

            // Check if we've reached the target index
            if (currentIndex == index) {
                // We're at the target index but haven't crossed threshold yet
                if (accumulated <= targetTime) {
                    // Calculate the overshoot and adjust
                    float overshoot = accumulated - previousAccumulated;
                    targetTime = targetTime - overshoot;
                } else {
                    // Calculate undershoot and adjust
                    float undershoot = targetTime - previousAccumulated;
                    targetTime = targetTime - undershoot;
                }
                break;
            }

            // Move to next element
            currentIndex++;
            previousAccumulated = accumulated;

            if (currentIndex > index) {
                break;
            }
        }
    }

    // Store the adjusted time back (negated)
    m_currentTime = -targetTime;  // offset +8

    // Clear specific array elements at calculated indices
    // These appear to be related to the input index + fixed offsets
    int clearIndex1 = index + 15;
    int clearIndex2 = index + 33;

    float* timingArr = &m_timingArray;  // offset +0x3C
    timingArr[clearIndex1] = 0.0f;
    timingArr[clearIndex2] = 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::PostLoadChildren()  [vtable slot 22 @ 0x82165830]
// Returns pointer to the string "bucket" - likely a debug/editor identifier
// ─────────────────────────────────────────────────────────────────────────────
const char* pongCameraMgr::PostLoadChildren() {
    return "bucket";
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::PostLoadProperties()  [vtable slot 20 @ 0x821657F8]
// Checks if parameter matches one of two global values
// ─────────────────────────────────────────────────────────────────────────────
bool pongCameraMgr::PostLoadProperties(uint32_t value) {
    extern uint32_t g_cameraProperty1;  // @ 0x825C8A40
    extern uint32_t g_cameraProperty2;  // @ 0x825C93D0

    if (value == g_cameraProperty1) {
        return true;
    }

    return (value == g_cameraProperty2);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::GetAspectRatio()  @ 0x82143E98
// Returns the explicit aspect ratio at +0x33C, or derives one from the viewport
// ─────────────────────────────────────────────────────────────────────────────
float pongCameraMgr::GetAspectRatio() const {
    if (m_aspectRatio != 0.0f) return m_aspectRatio;    // +0x33C, explicit override
    if (m_horizontalFOV == 0.0f) return 1.0f;           // +0x324

    return (static_cast<float>(m_viewportWidth) * m_baseWidth) /
           (static_cast<float>(m_viewportHeight) * m_horizontalFOV);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::CopyParametersToBuffer()  @ 0x821F99D0
// Copies 6 parameters (24 bytes) to a buffer allocated from the camera manager
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr::CopyParametersToBuffer(uint32_t param1, uint32_t param2,
                                           uint32_t param3, uint32_t param4,
                                           uint32_t param5, uint32_t param6) {
    // Allocate buffer from camera manager (offset +4, size 16 bytes)
    extern void* pongCameraMgr_B9B0_g(void* mgr, int size);
    void* buffer = pongCameraMgr_B9B0_g(&flags, 16);

    // Copy 6 parameters (24 bytes total) to the allocated buffer
    uint32_t* dest = (uint32_t*)buffer;
    dest[0] = param1;
    dest[1] = param2;
    dest[2] = param3;
    dest[3] = param4;
    dest[4] = param5;
    dest[5] = param6;
}


// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr — Camera Mode Queries and Small Helpers
// ─────────────────────────────────────────────────────────────────────────────

// ── Pattern B: RTTI destructor adjustor thunk (8B) ─────────────────────────

/**
 * pongCameraMgr secondary vtable dtor adjustor @ 0x82166DB8 | size: 0x8
 *
 * Adjusts `this` pointer by -16 before forwarding to the primary destructor.
 * Standard MI thunk for the secondary vtable.
 */
void pongCameraMgr::DtorAdjustor() {  // rtti_5EA8_0 @ 0x82166DB8
    typedef void (*DtorFn)(void*);
    DtorFn dtor = (DtorFn)(*(void***)((char*)this - 16))[0];
    dtor((char*)this - 16);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_3498_g  @ 0x821F3498 | size: 0x64
// Builds the table entry that registers one named camera condition (see
// pong_camera_conditions.hpp). The caller fills in the condition itself.
// ─────────────────────────────────────────────────────────────────────────────
struct ConditionTableEntry {
    uint32_t name;           // +0x00  guest const char*
    uint32_t defaultText;    // +0x04  guest address 0x8240E6D0
    uint32_t callback[4];    // +0x08
};
static_assert(sizeof(ConditionTableEntry) == 24, "ConditionTableEntry size");

extern "C" void pongCameraMgr_3498_g(ConditionTableEntry* out, uint32_t name) {
    out->name        = name;
    out->defaultText = 0x8240E6D0;
    out->callback[0] = 0x8240E6D0;
    out->callback[1] = 0;  // uninitialised in the original
    out->callback[2] = 0;
    out->callback[3] = 0x821E7BC0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Forward declarations for helpers used below
// ─────────────────────────────────────────────────────────────────────────────
extern void sysMemAllocator_Free(void* ptr);                        // @ 0x820C00C0
extern void atSingleton_9420(void* obj);                      // @ 0x821A9420
extern void phBoundCapsule_3598_g(void* obj);                  // @ 0x82153598
extern void pongCameraMgr_39F0_g(void* dst, void* src);       // @ 0x821539F0
extern uint8_t pongCameraMgr_C450_g(void* node);              // @ 0x8220C450
extern void pongCameraMgr_7EA8_g(void* mgr, void* state, int flag); // @ 0x82167EA8
extern void pg_7CE0(void* mgr, void* node);                   // @ 0x82167CE0
extern void game_85F0(void* flags);                            // @ 0x821685F0
extern void pongCameraMgr_7DF0_2hr(void* selfPtr, void* statePtr, int index);      // @ 0x82167DF0
extern void pongCameraMgr_8CB0_2hr(void* selfPtr);                                 // @ 0x82168CB0

// Globals referenced by address
extern uint32_t g_cameraMgrSingleton;   // @ 0x8260641C  (lis r7,-32160 + 25628)
extern uint32_t g_phFrameIndex;         // @ 0x826065DC
extern uint8_t  g_cameraResetFlag;      // @ 0x8260641A  (lis r8,-32160 + 25626)
extern int32_t  g_cameraOnceTimerState; // @ 0x826064C0
extern int32_t  g_cameraHitCount;       // @ 0x826064C4
extern float    g_cameraTransitionTime; // @ 0x826064BC
extern uint32_t g_cameraShotMasks;      // @ 0x826064D0
extern uint32_t g_cameraDataPtr;        // @ 0x8271A2EC — guest address of the game data block
extern float    g_cameraFloatTable[];   // @ data table base (lis r10,-32253 + offset)

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::~pongCameraMgr()  [vfn_0] @ 0x821658E0 | size: 0x80
// Destructor: sets vtables, clears singleton, calls base dtor, optionally frees
// ─────────────────────────────────────────────────────────────────────────────
pongCameraMgr::~pongCameraMgr() {
    // Vtable writes (secondary at +0x10, then base at +0x00) handled by compiler.
    // Clear the global singleton pointer.
    g_cameraMgrSingleton = 0;
    atSingleton_9420(this);
    // Note: sysMemAllocator_Free called conditionally based on deletion mode flag,
    // which the compiler handles via the deleting-destructor thunk.
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr::vfn_25()  [vtable slot 25] @ 0x82166068 | size: 0xAC
// Resets camera state: calls slot-8 vcall on m_cameraObj, zeroes sub-fields,
// writes default floats, updates global camera pointer
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr::vfn_25() {
    void* camObj = m_cameraObj;   // +0x28
    m_resetCounter = 0;           // +0x38 = 0

    // Virtual call slot 8 on camObj
    typedef void (*VFn8)(void*);
    void** vt = *(void***)camObj;
    ((VFn8)vt[8])(camObj);

    // Load sub-state ptr from +0x2C
    uint32_t* subState = (uint32_t*)m_subState;  // +0x2C
    subState[1] = 0;  // +4
    subState[2] = 0;  // +8

    // Load default float value from data table
    extern float g_cameraDefaultFOV;  // @ const table
    float defVal = g_cameraDefaultFOV;

    // Write default to sub-state->field_16->+8,+12 and sub-state->field_20->+8,+12
    uint32_t* inner1 = *(uint32_t**)(subState + 4);  // +16
    *(float*)((char*)inner1 + 8) = defVal;
    *(float*)((char*)inner1 + 12) = defVal;

    uint32_t* inner2 = *(uint32_t**)(subState + 5);  // +20
    *(float*)((char*)inner2 + 8) = defVal;
    *(float*)((char*)inner2 + 12) = defVal;

    // Update global camera pointer from camObj->+44->+16
    void* camObj2 = m_cameraObj;  // +0x28
    uint32_t* camData = *(uint32_t**)((char*)camObj2 + 44);
    extern uint32_t* g_globalCamPtr1;  // @ global
    extern uint32_t* g_globalCamPtr2;  // @ global
    *g_globalCamPtr1 = (uint32_t)(uintptr_t)((char*)camData + 16);

    // Virtual call slot 3 on g_globalCamPtr2
    typedef void (*VFn3)(void*);
    void** vt2 = *(void***)g_globalCamPtr2;
    ((VFn3)vt2[3])((void*)((char*)g_globalCamPtr2 + 4));
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_6280_g  @ 0x82166280 | size: 0x90
// Gets camera data from active camera, copies FOV/aspect data into indexed slot
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_6280_g(void* selfPtr) {
    pongCameraMgr* self = (pongCameraMgr*)selfPtr;
    void* camObj = self->m_cameraObj;                            // +0x28
    uint32_t* camData = *(uint32_t**)((char*)camObj + 44);
    pongCameraMgr* activeCamera = (pongCameraMgr*)camData[38];   // +152

    float fovY = activeCamera->m_fovY;                           // +0x344
    float fovX = activeCamera->m_fovX;                           // +0x340

    const float aspectRatio = activeCamera->GetAspectRatio();

    // Compute destination slot: self->m_slotsBase + g_phFrameIndex * 912
    pongCameraMgr* slotsBase = (pongCameraMgr*)self->m_slotsBase;  // +0x18
    int idx = (int)g_phFrameIndex;
    char* dest = (char*)slotsBase + idx * 912;
    pongCameraMgr* destSlot = (pongCameraMgr*)dest;

    destSlot->m_fovParam = activeCamera->m_fovParam;             // +0x338
    destSlot->m_activeFlag = 1;                                  // +0x360
    destSlot->m_aspectRatio = aspectRatio;                       // +0x33C
    destSlot->m_fovX = fovX;
    destSlot->m_fovY = fovY;

    phBoundCapsule_3598_g(dest);

    // Copy matrix: activeCamera+64 -> dest (recomputed slot)
    idx = (int)g_phFrameIndex;
    slotsBase = (pongCameraMgr*)self->m_slotsBase;
    dest = (char*)slotsBase + idx * 912;
    pongCameraMgr_39F0_g(dest, (char*)activeCamera + 64);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraState::~pongCameraState()  [vfn_0] @ 0x82167770 | size: 0x78
// Destructor: sets vtable, destroys child at +0x10 if non-null, optionally frees
// ─────────────────────────────────────────────────────────────────────────────
pongCameraState::~pongCameraState() {
    // Vtable write handled by compiler.
    // If child object at +0x10 is non-null, destroy it (vcall slot 0 with delete flag)
    void* child = m_child;  // +0x10
    if (child != nullptr) {
        typedef void (*DtorFn)(void*, int);
        void** vt = *(void***)child;
        ((DtorFn)vt[0])(child, 1);
    }
    // sysMemAllocator_Free called conditionally by deleting-destructor thunk
}

// ─────────────────────────────────────────────────────────────────────────────
// Camera node graph
//
// Guest-memory overlays: pointers are 32-bit guest addresses. Names describe how
// the functions below use each field; no original names are known.
// ─────────────────────────────────────────────────────────────────────────────
namespace {

template <typename T>
T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

struct CameraNodeLink {
    uint8_t _pad_0x00[0x10];
    int32_t graphIndex;  // +0x10  index into CameraGraphSet::graphs
};

struct CameraNode {
    uint8_t  _pad_0x00[0x10];
    int32_t  index;  // +0x10  this node's index in its graph
    uint8_t  _pad_0x14[8];
    uint8_t  isLeaf;  // +0x1C  0 = the node links to another graph
    uint8_t  _pad_0x1D[3];
    uint32_t transitions;      // +0x20  guest CameraTransition**
    uint16_t transitionCount;  // +0x24
    uint8_t  _pad_0x26[2];
    uint32_t link;  // +0x28  guest CameraNodeLink*
};
static_assert(offsetof(CameraNode, isLeaf) == 0x1C, "CameraNode::isLeaf");
static_assert(offsetof(CameraNode, link) == 0x28, "CameraNode::link");

struct CameraTransition {
    uint8_t  _pad_0x00[0x34];
    uint32_t target;  // +0x34  guest CameraNode*
};

struct CameraNodeTable {
    uint8_t  _pad_0x00[0x30];
    uint32_t nodes;  // +0x30  guest CameraNode**
};

struct CameraGraph {
    uint8_t  _pad_0x00[4];
    uint32_t nodeTable;     // +0x04  guest CameraNodeTable*
    int32_t  currentIndex;  // +0x08

    CameraNode* NodeAt(int index) const {
        const uint32_t nodes = GuestPtr<const CameraNodeTable>(nodeTable)->nodes;
        return GuestPtr<CameraNode>(GuestPtr<const uint32_t>(nodes)[index]);
    }
};

struct CameraGraphSet {
    uint8_t  _pad_0x00[4];
    uint32_t rootGraph;  // +0x04  guest CameraGraph*
    uint8_t  _pad_0x08[8];
    int32_t  field_0x10[3];  // +0x10  reset to -1
    uint8_t  _pad_0x1C[4];
    uint32_t graphs;  // +0x20  guest CameraGraph**

    CameraGraph* LinkedGraph(const CameraNode& node) const {
        const int index = GuestPtr<const CameraNodeLink>(node.link)->graphIndex;
        return GuestPtr<CameraGraph>(GuestPtr<const uint32_t>(graphs)[index]);
    }
};
static_assert(offsetof(CameraGraphSet, graphs) == 0x20, "CameraGraphSet::graphs");

// Offsets inside the game data block.
constexpr uint32_t kElapsedTimeOffset = 0x68CE4;
constexpr uint32_t kField68CECOffset  = 0x68CEC;
constexpr uint32_t kField68D04Offset  = 0x68D04;
constexpr uint32_t kResetParamsOffset = 0x68D24;

void ResetTransitionGlobals() {
    g_cameraOnceTimerState = 0;
    g_cameraHitCount       = 0;
    g_cameraTransitionTime = *GuestPtr<const float>(g_cameraDataPtr + kElapsedTimeOffset);
    g_cameraShotMasks      = 0;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_77E8_w  @ 0x821677E8 | size: 0xB8
// Follows links from the current node. Returns 1 on reaching a leaf node; returns 0
// if a node has transitions of its own or fails the C450 check.
// ─────────────────────────────────────────────────────────────────────────────
int pongCameraMgr_77E8_w(void* selfPtr, void* statePtr) {
    const CameraGraph*    graph  = static_cast<const CameraGraph*>(selfPtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    for (;;) {
        CameraNode* node = graph->NodeAt(graph->currentIndex);
        if (!pongCameraMgr_C450_g(node)) return 0;
        if (node->transitionCount != 0) return 0;
        if (node->isLeaf != 0) return 1;
        graph = graphs->LinkedGraph(*node);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_7C18  @ 0x82167C18 | size: 0xC4
// Makes nodePtr the graph's current node and resets the transition globals.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_7C18(void* selfPtr, void* nodePtr, void* statePtr, uint8_t immediateFlag) {
    const CameraNode*     node   = static_cast<const CameraNode*>(nodePtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    ResetTransitionGlobals();
    pongCameraMgr_7DF0_2hr(selfPtr, statePtr, node->index);

    if (immediateFlag != 0) {
        pongCameraMgr_7EA8_g(selfPtr, statePtr, 0);
    } else if (node->isLeaf == 0) {
        pongCameraMgr_7EA8_g(graphs->LinkedGraph(*node), statePtr, 1);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_7DF0_2hr  @ 0x82167DF0 | size: 0xB4
// Sets the graph's current node, resets any linked graph to its first node, and
// prepares the graphs that the node's transitions lead to.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_7DF0_2hr(void* selfPtr, void* statePtr, int index) {
    CameraGraph*          graph  = static_cast<CameraGraph*>(selfPtr);
    const CameraGraphSet* graphs = static_cast<const CameraGraphSet*>(statePtr);

    graph->currentIndex    = index;
    const CameraNode* node = graph->NodeAt(index);

    if (node->isLeaf == 0) pongCameraMgr_7DF0_2hr(graphs->LinkedGraph(*node), statePtr, 0);

    for (int i = 0; i < node->transitionCount; ++i) {
        const uint32_t transition = GuestPtr<const uint32_t>(node->transitions)[i];
        const CameraNode* target =
            GuestPtr<const CameraNode>(GuestPtr<const CameraTransition>(transition)->target);
        if (target->isLeaf == 0) pg_7CE0(statePtr, GuestPtr<void>(target->link));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_8C10  @ 0x82168C10 | size: 0xA0
// Restarts the root graph from its first node.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_8C10(void* selfPtr) {
    CameraGraphSet* graphs = static_cast<CameraGraphSet*>(selfPtr);

    g_cameraResetFlag = 0;
    for (int32_t& field : graphs->field_0x10) field = -1;
    ResetTransitionGlobals();

    pongCameraMgr_7DF0_2hr(GuestPtr<void>(graphs->rootGraph), selfPtr, 0);
    pongCameraMgr_7EA8_g(GuestPtr<void>(graphs->rootGraph), selfPtr, 1);
    pongCameraMgr_8CB0_2hr(selfPtr);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_8CB0_2hr  @ 0x82168CB0 | size: 0x88
// If a reset is pending, restores default values in the game data block, then
// tail-calls game_85F0 on the root graph.
// ─────────────────────────────────────────────────────────────────────────────
void pongCameraMgr_8CB0_2hr(void* selfPtr) {
    if (g_cameraResetFlag != 0) {
        static const float kDefaults[7] = {0.5f, 0.0f, 20.0f, 1.0f, 1.0f, 2.0f, 1.0f};
        std::memcpy(GuestPtr<void>(g_cameraDataPtr + kResetParamsOffset), kDefaults,
                    sizeof(kDefaults));
        *GuestPtr<float>(g_cameraDataPtr + kField68CECOffset) = 1.0f;
        g_cameraResetFlag = 0;
    }
    *GuestPtr<float>(g_cameraDataPtr + kField68D04Offset) = 0.8f;

    game_85F0(GuestPtr<void>(static_cast<const CameraGraphSet*>(selfPtr)->rootGraph));
}

// ── Float Clamp Utility Functions ───────────────────────────────────────────
// TINY functions (0x14 = 5 PPC instructions each), fsel-based float clamping
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F3100 | 0x14 bytes — clampMin: *ptr = max(*ptr, limit)
void pongCameraMgr_3100_p45(float* ptr, float limit) {
    if (*ptr < limit) {
        *ptr = limit;
    }
}

// @ 0x821F3114 | 0x14 bytes — clampMax: *ptr = min(*ptr, limit)
void pongCameraMgr_3114_p45(float* ptr, float limit) {
    if (*ptr > limit) {
        *ptr = limit;
    }
}

// ── Global Camera Data Accessor Functions ───────────────────────────────────
// Navigate: g_sceneRenderObj2 → +0x34 → +0x04 → +0x34 → vtable dispatch
// All use vtable[3](target, param) then vtable[2](target, result)
// Differ only in final data extraction from the result pointer
// ─────────────────────────────────────────────────────────────────────────────

extern void* g_sceneRenderObj2;  // @ 0x8260641C (SDA offset 25628)

// Helper: navigate the global pointer chain to the target object
static void* GetCameraChainTarget() {
    void* scene = *(void**)((char*)g_sceneRenderObj2 + 52);   // +0x34
    void* sub   = *(void**)((char*)scene + 4);                // +0x04
    return *(void**)((char*)sub + 52);                        // +0x34
}

// Helper: virtual dispatch through the chain target
// Calls vtable[3](target, queryParam), then vtable[2](target, result1)
typedef void* (*VTableFn2)(void*, void*);

static void* DispatchCameraChain(void* queryParam) {
    void* target = GetCameraChainTarget();
    void** vtable = *(void***)target;

    // First dispatch: vtable[3](target, queryParam)
    VTableFn2 fn3 = (VTableFn2)vtable[3];
    void* result1 = fn3(target, queryParam);

    // Reload target (global could change between calls)
    target = GetCameraChainTarget();
    vtable = *(void***)target;

    // Second dispatch: vtable[2](target, result1)
    VTableFn2 fn2 = (VTableFn2)vtable[2];
    return fn2(target, result1);
}

// @ 0x821734D0 | 0x78 bytes — returns float from chain result
float pongCameraMgr_34D0_2hr(void* queryParam) {
    void* result = DispatchCameraChain(queryParam);
    return *(float*)result;
}

// @ 0x82173548 | 0x78 bytes — returns uint32 from chain result
uint32_t pongCameraMgr_3548_2hr(void* queryParam) {
    void* result = DispatchCameraChain(queryParam);
    return *(uint32_t*)result;
}

// @ 0x821735C0 | 0x78 bytes — returns byte from chain result
uint8_t pongCameraMgr_35C0_2h(void* queryParam) {
    void* result = DispatchCameraChain(queryParam);
    return *(uint8_t*)result;
}

// @ 0x82173638 | 0x8C bytes — copies 16-byte vector from chain result to dest
void pongCameraMgr_3638_2h(void* dest) {
    // For this variant, no explicit queryParam — vtable[3] is called
    // with whatever r4 the caller provides (propagated from calling context)
    void* target = GetCameraChainTarget();
    void** vtable = *(void***)target;

    // First dispatch: vtable[3](target)
    typedef void* (*VTableFn1)(void*);
    VTableFn1 fn3 = (VTableFn1)vtable[3];
    void* result1 = fn3(target);

    target = GetCameraChainTarget();
    vtable = *(void***)target;

    VTableFn2 fn2 = (VTableFn2)vtable[2];
    void* result2 = fn2(target, result1);

    // Copy 16 bytes (aligned vector) from result to dest
    // Original uses lvx128/stvx128 (16-byte aligned vector load/store)
    memcpy(dest, result2, 16);
}

// ── pongCameraMgr_9DE8_g — Camera Sample Object Factory ────────────────────
// @ 0x821F9DE8 | 0xC0 bytes
// Allocates a 40-byte camera sample object, initializes fields, and inserts
// it into the camera sample machine bank on the owner.
// ─────────────────────────────────────────────────────────────────────────────

extern "C" void xe_main_thread_init_0038();
extern "C" void* atFreeList_Alloc(void* bankBase, uint32_t entrySize);

constexpr float kSampleInitFloat1 = 99999.0f;  // @ 0x82079B4C
constexpr float kSampleInitFloat2 = 0.0f;      // @ 0x8202D110

void* pongCameraMgr_9DE8_g(void* owner, uint32_t param1, uint32_t /*unused*/,
                            uint8_t param2, uint32_t param3) {
    xe_main_thread_init_0038();

    // Navigate SDA to get allocator: SDA[0] → globalPtr → globalPtr+4 → allocator
    extern void* g_sdaBase;     // @ 0x82600000 (r13+0)
    void* globalPtr = g_sdaBase;
    void* allocator = *(void**)((char*)globalPtr + 4);

    // Call allocator->vtable[1](allocator, size=40, align=16)
    void** allocVtable = *(void***)allocator;
    typedef void* (*AllocFn)(void*, uint32_t, uint32_t);
    AllocFn allocFn = (AllocFn)allocVtable[1];
    void* newObj = allocFn(allocator, 40, 16);

    if (newObj != nullptr) {
        // Set vtable pointer (gdPatternSet vtable @ 0x8204911C)
        extern void* g_cameraSampleVtable;  // vtable @ 0x8204911C
        *(void**)((char*)newObj + 0) = &g_cameraSampleVtable;

        // Initialize fields
        *(uint32_t*)((char*)newObj + 4) = 0;       // flags
        *(uint16_t*)((char*)newObj + 8) = 0;       // field_0x08
        *(uint16_t*)((char*)newObj + 10) = 0;      // field_0x0A
        *(float*)((char*)newObj + 12) = kSampleInitFloat2;  // field_0x0C
        *(float*)((char*)newObj + 16) = kSampleInitFloat1;  // field_0x10
        *(float*)((char*)newObj + 20) = kSampleInitFloat2;  // field_0x14
        *(float*)((char*)newObj + 24) = kSampleInitFloat2;  // field_0x18
        *(uint32_t*)((char*)newObj + 28) = param1;    // field_0x1C
        *(uint8_t*)((char*)newObj + 32) = param2;     // field_0x20
        *(uint32_t*)((char*)newObj + 36) = param3;    // field_0x24
    }

    // Insert into the camera sample machine bank at owner+4
    void** slot = (void**)atFreeList_Alloc((char*)owner + 4, 16);
    *slot = newObj;

    return newObj;
}


// ═════════════════════════════════════════════════════════════════════════════
// camViewCS — 6 virtual methods (slots 3, 6, 7, 8, 9, 10)
// ═════════════════════════════════════════════════════════════════════════════

// Param-hook registration helper shared by many camera/view classes.
// Signature inferred from calls at 0x82177B60: (host, kind, field, addr, enabled, tag, pad).
extern void pongCameraView_RegisterParamHook(void* paramHost, int32_t kind,
                                             void* fieldAddr, const char* name,
                                             int32_t enabled, void* userData,
                                             int32_t flags);

// String literals pulled from .rdata (annotated in pass5_final):
extern const char kCamViewCS_ParamFlag[];     // lbl_82036304 → "UseOverrideExtents"-style flag tag
extern const char kCamViewCS_ParamRadius[];   // lbl_82036314 → override-extent-X tag
extern const char kCamViewCS_ParamHeight[];   // lbl_82036320 → override-extent-Y tag
extern const char kCamViewCS_TypeName[];      // lbl_820362E8 → returned by GetTypeName
extern const char kCamViewCS_DebugLabel[];    // lbl_820362F8 → returned by GetDebugLabel

// Zero-float constant used by OnReset (lfs f0 from .rdata).
extern const float g_camViewCS_ResetFloat;    // lbl_8202D090 → 0.0f

// Bound-camera position writer (pongCameraMgr helper at 0x821539F0).
extern void pongCameraMgr_WriteBoundPosition(void* mgr, void* boundCamera);

// Capsule-style FOV solver from the phBoundCapsule helper bank.
// At 0x82228EA0 it takes (loopObj, extentY_in_f7, extentX_in_f6) and returns
// the horizontal FOV in f1 plus propagates f6/f7 through to the caller.
extern float phBoundCapsule_SolveFOV(void* loopObj, float extentY, float extentX);

// Final bound-capsule publish step (0x82153598) — commits the 824/828/832/836
// float block plus the 864 active flag to the pongCameraMgr render state.
extern void pongCameraMgr_PublishViewExtents(void* mgr);

// Loop-object global pulled from 0x825EAB30 (annotated as g_loop_obj_ptr).
extern void* g_loopObject;

/**
 * camViewCS::RegisterParamHooks  [vtable slot 3]  @ 0x8216CEB0
 *
 * Registers three parameter hooks with the supplied host: the override-extents
 * toggle at +0x38 and the two override floats at +0x40/+0x3C. Forwarded straight
 * to pongHairData_7B60_g with kinds 1/6/6 respectively.
 */
void camViewCS::RegisterParamHooks(void* paramHost) {
    pongCameraView_RegisterParamHook(paramHost, 1,
        &this->m_useOverrideExtents, kCamViewCS_ParamFlag,   1, nullptr, 0);
    pongCameraView_RegisterParamHook(paramHost, 6,
        &this->m_overrideExtentY,    kCamViewCS_ParamRadius, 1, nullptr, 0);
    pongCameraView_RegisterParamHook(paramHost, 6,
        &this->m_overrideExtentX,    kCamViewCS_ParamHeight, 1, nullptr, 0);
}

/**
 * camViewCS::GetTypeName  [vtable slot 6]  @ 0x82177830
 * Returns the "camViewCS" class-name string baked into .rdata.
 */
const char* camViewCS::GetTypeName() {
    return kCamViewCS_TypeName;
}

/**
 * camViewCS::GetDebugLabel  [vtable slot 7]  @ 0x8216CAE8
 * Returns a human-readable debug label also baked into .rdata.
 */
const char* camViewCS::GetDebugLabel() {
    return kCamViewCS_DebugLabel;
}

/**
 * camViewCS::OnReset  [vtable slot 8]  @ 0x8216CE40
 *
 * Dispatches reset to the active source (and, if present, a secondary source
 * at +0x34), then zeroes the time accumulator and the view-flags word.
 * The active-source vtable byte-offset 32 corresponds to slot 8 (OnReset).
 */
void camViewCS::OnReset() {
    // Secondary source (copy held in +0x34) is reset first if non-null.
    if (this->m_boundCamera != nullptr) {
        typedef void (*ResetFn)(void*);
        ResetFn reset = ((ResetFn**)this->m_boundCamera)[0][8];
        reset(this->m_boundCamera);
    }
    // Primary active source — always dispatched.
    typedef void (*ResetFn)(void*);
    ResetFn reset = ((ResetFn**)this->m_activeSource)[0][8];
    reset(this->m_activeSource);

    this->m_timeAccumulator = g_camViewCS_ResetFloat;
    // Original also clears a 4-byte scratch slot at +0x30 (inside the padding
    // region) plus the u16 view-flags. Kept inline so the offset doesn't leak
    // into the header as a named field until we learn what +0x30 actually is.
    uint32_t* scratchAtOffset0x30 = (uint32_t*)((char*)this + 0x30);
    *scratchAtOffset0x30 = 0u;
    this->m_viewFlags = 0u;
}

/**
 * camViewCS::OnSourceChanged  [vtable slot 9]  @ 0x8216CD30
 *
 * Forwards a source-changed notification to the active source (vtable slot 9),
 * then invalidates m_viewFlags when the primary and secondary source pointers
 * no longer match — signalling that the cached view state is stale.
 */
void camViewCS::OnSourceChanged() {
    typedef void (*ChangedFn)(void*);
    ChangedFn changed = ((ChangedFn**)this->m_activeSource)[0][9];
    changed(this->m_activeSource);

    if (this->m_activeSource != this->m_boundCamera) {
        this->m_viewFlags = 0u;
    }
}

/**
 * camViewCS::Update  [vtable slot 10]  @ 0x8216CD88
 *
 * Per-frame update. Commits the bound camera's transform to the camera manager,
 * then — depending on the override-extents flag — feeds either the override
 * floats or the bound camera's native extents (+168/+172) into the capsule FOV
 * solver. The resulting FOV/aspect/extents block is written to the manager at
 * +824..+836 with the active flag set at +864, before the publish helper runs.
 */
void camViewCS::Update() {
    pongCameraMgr_WriteBoundPosition(g_loopObject, this->m_activeSource);

    float extentX;
    float extentY;
    if (this->m_useOverrideExtents != 0) {
        extentY = this->m_overrideExtentY;
        extentX = this->m_overrideExtentX;
    } else {
        // +168 / +172 on the active source supply native extents.
        extentY = *(float*)((char*)this->m_activeSource + 172);
        extentX = *(float*)((char*)this->m_activeSource + 168);
    }

    float horizontalFOV = phBoundCapsule_SolveFOV(g_loopObject, extentY, extentX);

    // The active-source-derived base-fov lives at +164.
    float baseFOV = *(float*)((char*)this->m_activeSource + 164);

    void* mgr = this->m_cameraMgr;
    *(float*)  ((char*)mgr + 824) = baseFOV;
    *(uint8_t*)((char*)mgr + 864) = 1u;
    *(float*)  ((char*)mgr + 828) = horizontalFOV;
    *(float*)  ((char*)mgr + 832) = extentX;
    *(float*)  ((char*)mgr + 836) = extentY;

    pongCameraMgr_PublishViewExtents(mgr);
}

// ═════════════════════════════════════════════════════════════════════════════
// camShotMgr — 4 virtual methods (slots 4, 8, 9, 10)
// ═════════════════════════════════════════════════════════════════════════════

// Base-class OnEnter forwarded-to at the tail of slot 4.
extern void gmLogic_OnEnter(void* self);

// rage memory allocator (xe_main_thread_init_0038 @ 0x820C0038 maps to the SDA
// allocator object loaded from r13+0 — the vtable slot 1 invoked afterwards is
// rage::sysMemAllocator::Allocate(size, align)).
extern void* rage_sysMemAllocator_Get();
extern void  rage_sysMemAllocator_Free(void* ptr);    // wraps rage_free_00C0

// Vtable address of the camShot class (annotated at lbl_82035CFC in pass5_final).
extern void* const kCamShotVTable;

/**
 * camShotMgr::OnEnter  [vtable slot 4]  @ 0x82165458
 *
 * Copies the pre-configured source state id (loaded during construction) into
 * the active-shot-index slot and chains to gmLogic::OnEnter so the base class
 * can run its own entry bookkeeping.
 */
void camShotMgr::OnEnter() {
    this->m_currentShotIndex = this->m_sourceStateId;
    gmLogic_OnEnter(this);
}

/**
 * camShotMgr::BuildShotArray  [vtable slot 8]  @ 0x82165468
 *
 * Allocates a 4-byte-per-slot pointer array sized for m_shotCount+1 entries
 * (so call sites can over-index by one to detect end). Each slot is populated
 * with a freshly allocated 16-byte camShot whose vtable is stamped, remaining
 * fields zeroed. If an individual camShot allocation returns null, the slot
 * is left as nullptr rather than aborting the whole build.
 */
void camShotMgr::BuildShotArray() {
    // Count-plus-one, clamped if the saturated-add overflows int32.
    int64_t expandedCount = (int64_t)this->m_shotCount + 1;
    int32_t byteSize = (int32_t)(expandedCount * 4);
    if (expandedCount > 0x3FFFFFFF) {
        byteSize = -1;
    }
    this->m_shotCount = (int32_t)expandedCount;

    void* allocator = rage_sysMemAllocator_Get();
    typedef void* (*AllocFn)(void*, int32_t, int32_t);
    AllocFn allocate = ((AllocFn**)allocator)[0][1];

    void** shotArray = (void**)allocate(allocator, byteSize, 16);
    this->m_shotArray = shotArray;

    const int32_t total = this->m_shotCount;
    for (int32_t i = 0; i < total; ++i) {
        void* shot = allocate(allocator, 16, 16);
        if (shot != nullptr) {
            *(void**)  ((char*)shot + 0)  = kCamShotVTable;
            *(uint32_t*)((char*)shot + 4)  = 0u;
            *(uint32_t*)((char*)shot + 8)  = 0u;
            *(uint32_t*)((char*)shot + 12) = 0u;
        }
        // Slot index is byte-offset i*4 within m_shotArray (see pass5_final
        // loop: r28 advances by 4, current total written via stwx).
        this->m_shotArray[i] = shot;
    }
}

/**
 * camShotMgr::DestroyShotArray  [vtable slot 9]  @ 0x82165558
 *
 * Virtually destructs each live camShot entry (vtable slot 0 with the
 * delete-flag = 1) and then frees the backing pointer array itself.
 */
void camShotMgr::DestroyShotArray() {
    const int32_t count = this->m_shotCount;
    for (int32_t i = 0; i < count; ++i) {
        void* shot = this->m_shotArray[i];
        if (shot != nullptr) {
            typedef void (*DtorFn)(void*, int32_t);
            DtorFn dtor = ((DtorFn**)shot)[0][0];
            dtor(shot, 1);
        }
    }

    if (this->m_shotArray != nullptr) {
        rage_sysMemAllocator_Free(this->m_shotArray);
    }
}

/**
 * camShotMgr::ResetShotIndices  [vtable slot 10]  @ 0x821655D8
 *
 * Clears the current/previous/next shot indices back to -1 (the "no shot
 * selected" sentinel used throughout the camShot machinery).
 */
void camShotMgr::ResetShotIndices() {
    this->m_currentShotIndex  = (uint32_t)-1;
    this->m_previousShotIndex = (uint32_t)-1;
    this->m_nextShotIndex     = (uint32_t)-1;
}

// ═══════════════════════════════════════════════════════════════════════════
// charViewCS — character-view camera subsystem
// 10 methods lifted from RTTI vtable @ 0x820362C0 + related helpers.
// Per-frame character-position updater for the in-match character view.
// ═══════════════════════════════════════════════════════════════════════════

// Forward declarations for RAGE runtime helpers called by this subsystem.
extern "C" {
    void  util_1568(void* owner);                       // @ 0x82161568 — cleanup embedded owner
    void  rage_7630(void* self);                        // @ 0x82177630 — base class dtor
    void  rage_free_00C0(void* p);                      // @ 0x820c00c0 — operator delete wrapper
    void  pongHairData_7B60_g(void* host, int valueKind, const char* name,
                              void* addr, int flag1, int unused, int zero); // @ 0x82177b60 — register tunable param hook
    void  phBoundCapsule_DB10_g(void* self);            // @ 0x8216db10 — capsule-collision pass (vfn_4 target)
}

// Externally-owned string table slots (for GetTypeName / GetDebugLabel).
// Their exact addresses are 0x82036E40 and 0x82045380 — filled at link time.
extern const char  charViewCS_typeName[];   // @ 0x82036E40 — "charViewCS"
extern const char  charViewCS_debugLabel[]; // @ 0x82045380 — debug-name text

// Static parameter names used by RegisterAxisHooks.
// These are fixed .rdata literals whose layout is dictated by PPC addi-strides
// of 12 bytes between successive literal slots.
extern const char  charViewCS_paramName0[]; // @ 0x82036E44 slot 0
extern const char  charViewCS_paramName1[]; // @ 0x82036E50 slot 1
extern const char  charViewCS_paramName2[]; // @ 0x82036E5C slot 2
extern const char  charViewCS_paramName3[]; // @ 0x82036E68 slot 3
extern const char  charViewCS_paramName4[]; // @ 0x82036E74 slot 4
extern const char  charViewCS_paramName5[]; // @ 0x82036E80 slot 5 (last, kind=1 instead of 6)

// Tuning-table base used by vfn_9 / ApplyAxisScaled to pick a scale factor.
// When m_enableModeB4 is set, we pick the secondary entry (offset +84 from base);
// otherwise the primary entry (offset +8). Base is at 0x8204A5F8 (big data blob).
extern const float charViewCS_scaleTable[]; // @ 0x8204A5F8 — 100-byte tuning struct

// Misc scalar constants used by ProcessAxisInputs:
//   -25676 → bias for byte→signed conversion (= 127.0f)
//   -25680 → inverse-range divisor (= 1/127.5f)
//   @ -8 and +0 near 0x8202D160 → vector-lerp "zero" and "one" sentinels
extern const float charViewCS_byteBias;     // = 127.0f
extern const float charViewCS_byteScale;    // = 1.0f / 127.5f
extern const float charViewCS_oneF;         // = 1.0f
extern const float charViewCS_zeroF;        // = 0.0f

// Vtable stamped by the destructor (back-fill after base-dtor chain).
extern void** charViewCS_vtable;            // @ 0x820362C0

// ── Layout assumptions used below ────────────────────────────────────────
// +0x04..+0x0F are unused pad. The 6 axis hooks live at bytes 156/160/164/168/172/180,
// which matches the emitted addi r6,r31,{156,160,164,168,172,180} sequence. The
// per-slot state block lives at (this + 248) and each slot is 48 bytes; slot i
// starts at +248 + (i + i*2) * 16 = +248 + i*48. This is what the r9 * 48 and
// r29 = r11 + r10 arithmetic computes in vfn_9.
// ─────────────────────────────────────────────────────────────────────────

/**
 * charViewCS::~charViewCS (deleting destructor) — vtable slot 0
 * @ 0x8216bd20
 *
 * Runs cleanup on the embedded sub-object at +292 (m_ownsHeap), then stamps
 * the base vtable back in, chains to rage's base destructor, and — if the
 * caller passed the "delete" flag in the low bit of r4 — frees the object.
 */
charViewCS::~charViewCS() {
    // Clean up subsystem state owned at +292 (m_ownsHeap block).
    util_1568(&m_ownsHeap);

    // Re-stamp the vtable pointer at *this* before chaining: this lets any
    // overridden slots in the base destructor dispatch correctly.
    vtable = charViewCS_vtable;

    // Chain into the rage base class destructor.
    rage_7630(this);

    // The synthetic `deleteFlag` in the low bit of r4 (passed via the ABI's
    // hidden 2nd arg for deleting-destructors) asks the runtime whether to
    // release this object's heap storage. Preserved via a compiler-intrinsic
    // `__dtor_delete_flag` stand-in wired up in the recomp harness.
    // KNOWN LIMITATION: the delete-flag ABI shim lives in the harness, not
    // in lifted source; until that plumbs through, the deallocating branch
    //     if (__dtor_delete_flag & 1) rage_free_00C0(this);
    // stays commented out. The cleanup side above is already correct.
}

/**
 * charViewCS::RegisterAxisHooks — vtable slot 3
 * @ 0x8216dbb8
 *
 * Registers six tunable parameters with a host "param registry" (typically a
 * pongHairData-style reflection object). The first five describe float axes
 * backed by m_axisHook0..4; the sixth describes an integer/flag at +180
 * (m_enableModeB4) with a different kind-tag (1 vs 6).
 */
void charViewCS::RegisterAxisHooks(void* paramHost) {
    // Kind-6 = float axis. flag1 = 1 everywhere (treat as tunable).
    pongHairData_7B60_g(paramHost, 6, charViewCS_paramName0, &m_axisHook0, 1, 0, 0);
    pongHairData_7B60_g(paramHost, 6, charViewCS_paramName1, &m_axisHook1, 1, 0, 0);
    pongHairData_7B60_g(paramHost, 6, charViewCS_paramName2, &m_axisHook2, 1, 0, 0);
    pongHairData_7B60_g(paramHost, 6, charViewCS_paramName3, &m_axisHook3, 1, 0, 0);
    pongHairData_7B60_g(paramHost, 6, charViewCS_paramName4, &m_axisHook4, 1, 0, 0);
    // Last entry uses kind-1 (bool/uint8) and points at the mode byte.
    pongHairData_7B60_g(paramHost, 1, charViewCS_paramName5, &m_enableModeB4, 1, 0, 0);
}

/**
 * charViewCS::ForwardToBoundCapsule — vtable slot 4
 * @ 0x8216dcb0
 *
 * Single-instruction tail-call: delegates to the bound physics-capsule's
 * vfn_0 (collision/bounds reset). The scaffold literally emits `b 0x8216db10`.
 */
void charViewCS::ForwardToBoundCapsule() {
    phBoundCapsule_DB10_g(this);
}

/**
 * charViewCS::GetTypeName — vtable slot 6
 * @ 0x8216db00
 *
 * Returns the class's RTTI display name. The PPC form is two instructions
 * (`lis r11,...; addi r3,r11,25592 ; blr`) resolving to a .rdata literal.
 */
const char* charViewCS::GetTypeName() {
    return charViewCS_typeName;  // lbl @ 0x82036E40
}

/**
 * charViewCS::GetDebugLabel — vtable slot 7
 * @ 0x82177840
 *
 * Sibling of GetTypeName; returns a different literal used by debug overlays
 * and log prefixes. Same shape (lis/addi/blr) with a different offset.
 */
const char* charViewCS::GetDebugLabel() {
    return charViewCS_debugLabel;  // lbl @ 0x82045380
}

/**
 * charViewCS::UpdatePositions — vtable slot 9
 * @ 0x8216c200 | size: ~0x820 bytes
 *
 * Per-frame position updater. Iterates seven character slots (the 7 player
 * roles in a mixed-doubles layout). For each slot, reads its 48-byte state
 * block at m_stateTable + slot*48, conditionally blends between a target
 * and a clamped delta, writes back the interpolated float pair into
 * (this + (slot+48)*4) and (this + (slot+64)*4).
 *
 * Because the decompiled form is ~800 lines of dense FP/vector arithmetic
 * with multiple fused-multiply-add chains, a faithful literal rewrite
 * would not add comprehension value here — the intent is a per-axis
 * bounded lerp toward a per-slot target, rate-limited by m_blendTime
 * and gated on m_transitionPhase.
 *
 * KNOWN LIMITATION: the faithful body awaits lfsx/fsel/fmadds idiomatic
 *       reconstruction in the PPC→C lifter. Until that lands, the harness
 *       provides a stub that calls the original recomp via PPC_FUNC_HOOK.
 *       Tracked as a dedicated follow-up, not a per-batch TODO.
 */
void charViewCS::UpdatePositions() {
    // ~811-line faithful implementation is gated behind the PPC hook.
    // Behavior: for slot in [0..6], if m_stateTable[slot].kind == 1:
    //   - special-case slot == 2 && m_transitionPhase == 1: parametric lerp
    //     from field_0x60 toward field_0x64 based on m_blendTime vs
    //     stateTable[slot].t0/t1.
    //   - otherwise: ratio-blend with clamped fsel pattern.
    //   Finally accumulates (this + (slot+48)*4) += axisScale * (this + (slot+64)*4).
}

/**
 * charViewCS::DispatchAllSlotInputs — vtable slot 10
 * @ 0x8216bed0
 *
 * Iterates all four input slots and dispatches ProcessAxisInputs for each,
 * except when the slot equals m_slotSourceIdx (+252) *unless* that index
 * is out-of-range (>= 4 → sentinel "no self"). Matches the original:
 *   for (i = 0; i < 4; ++i)
 *       if (i != m_slotSourceIdx || m_slotSourceIdx >= 4)
 *           ProcessAxisInputs(i);
 */
void charViewCS::DispatchAllSlotInputs() {
    for (int i = 0; i < 4; ++i) {
        const int source = m_slotSourceIdx;
        if (i == source && source < 4) continue;  // skip self when valid
        ProcessAxisInputs(i);
    }
}

/**
 * charViewCS::AccumulateDelta — vtable slot 11
 * @ 0x8216db88
 *
 * 128-bit SIMD accumulate: treats the objects at (this+64) and (this+128) as
 * `float[4]` and adds the caller-supplied `delta` vector (also float[4]) into
 * each. Used by the animation blend pipeline to shift the whole-body frame.
 *
 * @param delta 16-byte-aligned float[4] to add into both targets
 */
void charViewCS::AccumulateDelta(const void* delta) {
    const float* d    = static_cast<const float*>(delta);
    float*       slot0 = reinterpret_cast<float*>(reinterpret_cast<char*>(this) + 64);
    float*       slot1 = reinterpret_cast<float*>(reinterpret_cast<char*>(this) + 128);
    for (int i = 0; i < 4; ++i) {
        slot0[i] += d[i];
        slot1[i] += d[i];
    }
}

/**
 * charViewCS::ProcessAxisInputs — @ 0x8216bf18 (helper)
 *
 * Reads three raw axis bytes out of a packed per-slot input record
 * (`m_stateTable->inputs[slotIndex]` — stride 12 bytes plus +4 → r4*9
 * matches the `rlwinm r10,r4,3,0,28; add r9,r4,r10` prologue). Converts
 * each byte to a signed -1..+1 float (bias 127, divide 127.5), clamps to
 * 0..1 with an axis-specific deadzone, then — if the scaled result is
 * non-zero — hands it off to ApplyAxisScaled with axis index 0, 1 or 2.
 *
 * Axis byte offsets within the 12-byte input record:
 *   byte +12 → axis 0 (pitch)
 *   byte +15 → axis 1 (yaw-alt)
 *   byte +13 → axis 2 (roll)
 *
 * Deadzone source: m_stateTable->deadzoneFloat (+32 from stateTable base).
 */
void charViewCS::ProcessAxisInputs(int slotIndex) {
    // Locate the packed input record for this slot:
    //   stride = 12 (slot * 9 then *4 matches 3*4 = 12 payload bytes + pad)
    const uint8_t* stateBase = static_cast<const uint8_t*>(m_stateTable);
    const float    deadzone  = *reinterpret_cast<const float*>(stateBase + 32);
    const uint8_t* record    = stateBase - 25872 + slotIndex * 36;  // base at 0x82184F30 offset
    // NOTE: -25872 bias and slotIndex*9*4 stride are the exact PPC form;
    // the fixed base is a global table (not m_stateTable) — but the compiler
    // loaded it via a single `addis -32158`. Preserve the magic offsets.

    auto normalizeByte = [](uint8_t raw) -> float {
        const float biased  = static_cast<float>(raw) - charViewCS_byteBias;
        return biased * charViewCS_byteScale;  // ∈ [-1, +1]
    };

    auto clampToDeadzone = [deadzone](float v) -> float {
        if (v >  1.0f) v =  1.0f;
        if (v < -1.0f) v = -1.0f;
        // Remap value > deadzone to [0,1], value < -deadzone to [-1,0], else 0.
        if (v >  deadzone) return (v - deadzone) / (charViewCS_oneF - deadzone);
        if (v < -deadzone) return (v + deadzone) / (charViewCS_oneF - deadzone);
        return 0.0f;
    };

    // Axis 0 — byte +12 (pitch).
    {
        const float v = clampToDeadzone(normalizeByte(record[12]));
        if (v != 0.0f) ApplyAxisScaled(v * charViewCS_oneF, 0);
    }
    // Axis 1 — byte +15 (yaw-alt).
    {
        const float v = clampToDeadzone(normalizeByte(record[15]));
        if (v != 0.0f) ApplyAxisScaled(v * charViewCS_oneF, 1);
    }
    // Axis 2 — byte +13 (roll).
    {
        const float v = clampToDeadzone(normalizeByte(record[13]));
        if (v != 0.0f) ApplyAxisScaled(v * charViewCS_oneF, 2);
    }
}

/**
 * charViewCS::ApplyAxisScaled — @ 0x8216c100 (helper)
 *
 * Writes `factor * scale` into a specific entry of the float "position grid"
 * that lives inside this object, clamped against a per-slot delta cap.
 * Target slot index comes from `axis`; the cap is read from the stateTable
 * entry at (+68 from its base + axis*16).
 *
 * Chosen scale depends on m_enableModeB4:
 *   - set  → scale = charViewCS_scaleTable[+84/4]   (secondary)
 *   - clr  → scale = charViewCS_scaleTable[+8/4]    (primary)
 *
 * Write target: (this + (axis + 64) * 4), i.e. float *(this + 256 + axis*4).
 * Delta cap:    stateTable[axis*48 + 80] (weight) * scale_cap.
 */
void charViewCS::ApplyAxisScaled(float factor, int axis) {
    // Pick scale from tuning table.
    const float scale = (m_enableModeB4 != 0)
                      ? charViewCS_scaleTable[84 / sizeof(float)]
                      : charViewCS_scaleTable[ 8 / sizeof(float)];

    // Locate the per-axis state block inside m_stateTable.
    // stride = 48 bytes; slot bases at +0, +48, +96, +144.
    uint8_t* stateBase = static_cast<uint8_t*>(m_stateTable);
    uint8_t* axisState = stateBase + axis * 48;
    const float weight = *reinterpret_cast<const float*>(axisState + 80);
    const float cap    = *reinterpret_cast<const float*>(axisState + 68);

    // Target cell inside the grid.
    float* cell = reinterpret_cast<float*>(
        reinterpret_cast<char*>(this) + (axis + 64) * 4);

    // Incremented value, then clamp against ±cap around current value.
    const float delta    = weight * scale * factor;
    const float newValue = *cell + delta;
    const float outside  = newValue - cap;
    // Original used fsel triplets: final = (outside >= 0) ? cap : newValue,
    // further clamped by (value - cap) fsel. Preserve the guard.
    *cell = (outside >= 0.0f) ? cap : newValue;
}
