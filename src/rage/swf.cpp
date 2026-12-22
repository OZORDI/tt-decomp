/**
 * swf.cpp — rage::swfBASE, swfCONTEXT, swfFILE, swfOBJECT and the globals of the SWF player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "swf_internal.hpp"

namespace rage {

// ===========================================================================
// swfBASE — Base class for all SWF objects
// ===========================================================================

/**
 * swfBASE::~swfBASE() @ 0x823F8A98 | size: 0x48
 *
 * Standard RAGE destructor pattern. Sets vtable pointer then conditionally
 * frees the object if the flags parameter has bit 0 set.
 *
 * @param flags  Bit 0 set → free this pointer after destructor runs
 */
swfBASE::~swfBASE() {
    // Vtable pointer is set by derived class destructors
}

void swfBASE_ScalarDestructor(swfBASE* obj, int flags) {
    // Set vtable to swfBASE vtable (0x82074CCC → points to 0x82074D0C + offset)
    // The lis + addi pattern: lis r11,-32249; addi r11,r11,19660
    // Calculation: (-32249 << 16) + 19660 = 0x82074D0C

    if (flags & 0x1) {
        rage_free(obj);
    }
}

// ===========================================================================
// swfCONTEXT — Flash execution context
// ===========================================================================

/**
 * swfCONTEXT::~swfCONTEXT() @ 0x823F8FF0 | size: 0x50
 *
 * Destructor. Cleans up the ActionScript execution context.
 */
swfCONTEXT::~swfCONTEXT() {
    swfContext_Cleanup(this);
}

void swfCONTEXT::ScalarDestructor(int flags) {
    swfContext_Cleanup(this);

    if (flags & 0x1) {
        rage_free(this);
    }
}

void swfCONTEXT::Execute() {
    // External function declaration
    extern void hudFlashBase_ExecuteFromContext(void* flashObj, void* param1, void* param2);  // @ 0x823F9CA8
    extern void* g_currentSwfContext;  // @ 0x8260281C (SDA offset 10268)

    // Store this context as the current global context
    g_currentSwfContext = this;

    // Call hudFlashBase processing with internal state
    // Offsets: +24 (flashObj), +28 (param1), +32 (param2)
    void* flashObj = *((void**)((char*)this + 24));
    void* param1 = *((void**)((char*)this + 28));
    void* param2 = *((void**)((char*)this + 32));

    hudFlashBase_ExecuteFromContext(flashObj, param1, param2);

    // Clear the global context pointer
    g_currentSwfContext = nullptr;
}

// ===========================================================================
// swfFILE — SWF file representation
// ===========================================================================

/**
 * swfFILE::~swfFILE() @ 0x823F8BE0 | size: 0xDC
 *
 * Destructor. Cleans up all resources in the SWF file including sprites,
 * fonts, shapes, and other display objects.
 */
swfFILE::~swfFILE() {
    // Set vtable pointer (lis r11,-32249; addi r11,r11,19820)
    // Calculation: (-32249 << 16) + 19820 = 0x82074D8C

    void** resourceArray = SwfGetResourceArray(this);
    uint16_t resourceCount = SwfGetResourceCount(this);

    // Destroy all child resources via virtual destructor dispatch.
    // The resource array holds pointers to swfOBJECT-derived items.
    if (resourceCount > 0) {
        for (uint16_t i = 0; i < resourceCount; i++) {
            swfOBJECT* resource = reinterpret_cast<swfOBJECT*>(resourceArray[i]);
            if (resource) {
                void** vtable = *((void***)resource);
                typedef void (*DestructorFn)(swfOBJECT*, int);
                ((DestructorFn)vtable[0])(resource, 1);
            }
        }
    }

    if (resourceArray) {
        rage_free(resourceArray);
    }
}

/**
 * swfFILE::FindExportFrame @ 0x823F9DC8 | size: 0xBC
 *
 * Searches the file's export/label table for a named frame label.
 * The export array is at +20, count at +46. Each entry with type
 * byte == 5 (at entry+4) has a name string at entry+192.
 * Comparison is case-insensitive via _stricmp.
 *
 * If found, computes the frame-relative position by calling a helper
 * that returns a normalized float, then scales by a global factor
 * and the input frameRate. If not found, logs an error and returns 0.0f.
 *
 * @param frameRate   Input time scale (passed in f1)
 * @param labelName   Frame label to search for
 * @param context     Timeline context for position computation
 * @return            Frame position scaled by frameRate, or 0.0f if not found
 */
float swfFILE::FindExportFrame(float frameRate, const char* labelName, void* context) {

    uint16_t exportCount = *(uint16_t*)((char*)this + 46);
    void** exportArray = *(void***)((char*)this + 20);

    for (int i = 0; i < exportCount; i++) {
        void* entry = exportArray[i];
        if (!entry) continue;

        uint8_t entryType = *(uint8_t*)((char*)entry + 4);
        if (entryType != 5) continue;

        const char* entryName = (const char*)((char*)entry + 192);
        if (_stricmp(entryName, labelName) == 0) {
            // Found — compute frame position and scale
            float outMin, outMax;
            float basePosition = swfComputeFramePosition(context, entry, &outMin, &outMax);
            // Scale: basePosition * globalFrameScale * inputFrameRate
            extern float g_swfFrameScale;  // @ 0x82079B90
            return basePosition * g_swfFrameScale * frameRate;
        }
    }

    // Not found — log and return zero
    // Error string @ 0x82076C80: "Couldn't find font with which..."
    // (reused for "not found" in this context)
    rage_DebugLog("Couldn't find frame label '%s'", labelName);
    return 0.0f;
}

// ===========================================================================
// swfOBJECT and derived display object classes
// ===========================================================================

// swfOBJECT/swfSPRITE destructors @ 0x82403518 / 0x82403560 just reseat
// the vtable pointer and return; any owned heap buffers are released by
// derived destructors (swfFONT / swfSHAPE / swfBUTTON / swfEDITTEXT).
swfOBJECT::~swfOBJECT() {}
swfSPRITE::~swfSPRITE() {}

// ===========================================================================
// swfCONTEXT Additional Methods
// ===========================================================================

/**
 * swfContext_IsGlobalSlot13AltMode @ 0x823FB1F0 | size: 0x64
 *
 * Checks if the global SWF object's slot 13 has mismatched sign bits
 * between byte[0] and byte[3], indicating an alternate execution mode.
 * Returns true if the XOR of two bytes exceeds 127 (sign bit differs).
 */
bool swfContext_IsGlobalSlot13AltMode() {
    // External declarations
    extern void* swfGlobalObject_GetSlotValuePtr(void* obj, int slotIndex);  // @ 0x823FB188
    extern void* g_swfGlobalObject;  // @ 0x82604848 (SDA offset 18504)

    // Get slot 13 value from the global SWF object
    uint8_t* result = (uint8_t*)swfGlobalObject_GetSlotValuePtr(g_swfGlobalObject, 13);

    // Load bytes at offsets +0 and +3
    uint8_t byte0 = result[0];
    uint8_t byte3 = result[3];

    // XOR the bytes and check if result > 127
    uint8_t xorResult = byte0 ^ byte3;
    return (xorResult > 127);
}

/**
 * swfCONTEXT_ProcessContextTree @ 0x823FCA50 | size: 0x118
 *
 * Recursive context processing function. Checks context state flags,
 * calls virtual methods, and manages a context stack. Recursively
 * processes child contexts in a linked list.
 */
void swfCONTEXT_ProcessContextTree(swfCONTEXT* ctx) {
    // External declarations
    extern void* g_currentSwfContext;  // @ 0x8260281C (SDA offset 10268)
    extern uint8_t g_contextStack[128];  // @ 0x82604C68 (SDA offset 19560)

    // Check flag at offset +173
    uint8_t flag173 = *((uint8_t*)((char*)ctx + 173));
    if (flag173 == 0) {
        return;
    }

    // Check nested object at offset +176
    void* nestedObj = *((void**)((char*)ctx + 176));
    bool shouldCallVirtual = true;

    if (nestedObj != nullptr) {
        uint8_t nestedFlag = *((uint8_t*)((char*)nestedObj + 170));
        if (nestedFlag != 0) {
            shouldCallVirtual = false;
        }
    }

    // Call virtual method slot 6 on object at offset +4 (a swfINSTANCE).
    // Slot 6 on swfINSTANCE is EnumerateMembers; in ProcessContextTree the
    // original binary reads the return value as a uint8_t — treat as bool.
    // The declared signature in rage_swf.hpp is `void EnumerateMembers()`,
    // but the binary leaves r3 populated from the internal walker so the
    // caller re-interprets it as a bool — we keep the explicit vtable
    // indirection to preserve the sampled return value.
    uint8_t callResult = 0;
    if (shouldCallVirtual) {
        swfINSTANCE* obj = *((swfINSTANCE**)((char*)ctx + 4));
        void** vtable = *((void***)obj);
        typedef uint8_t (*VirtualFn)(swfINSTANCE*);
        callResult = ((VirtualFn)vtable[6])(obj);
    }

    // If virtual call returned non-zero, push context onto stack
    if (callResult != 0) {
        // Access global context stack
        int* stackCount = (int*)((char*)g_contextStack + 128 - 1052);

        if (*stackCount < 32) {
            // Check if this context is the current global context
            if (g_currentSwfContext == ctx) {
                // Store previous stack top
                int* prevTop = (int*)((char*)g_contextStack + 128 - 4);
                *prevTop = *stackCount;
            }

            // Push context onto stack
            int index = *stackCount;
            void** stackArray = (void**)g_contextStack;
            stackArray[index] = ctx;
            (*stackCount)++;
        }
    } else {
        // If this is the current global context, call virtual slot 3.
        // On swfINSTANCE slot 3 is PrevFrame() but the original binary
        // passes (ctx, 2, 1) — indicating the real signature is a
        // different dispatch (likely ClipEvent / state transition) on
        // a derived display-list node. Keep explicit vtable indirection.
        if (g_currentSwfContext == ctx) {
            swfINSTANCE* obj = *((swfINSTANCE**)((char*)ctx + 4));
            void** vtable = *((void***)obj);
            typedef void (*VirtualFn3)(swfINSTANCE*, void*, int, int);
            ((VirtualFn3)vtable[3])(obj, ctx, 2, 1);

            // Clear global context
            g_currentSwfContext = nullptr;
        }
    }

    // Recursively process child contexts (linked list at offset +180/+184)
    void* childCtx = *((void**)((char*)ctx + 180));
    while (childCtx != nullptr) {
        swfCONTEXT_ProcessContextTree((swfCONTEXT*)childCtx);
        childCtx = *((void**)((char*)childCtx + 184));
    }
}

// ============================================================================
// SWF namespace-rage globals (moved from stubs.cpp)
// These are the canonical definitions used across the UI/SWF subsystem.
// ============================================================================
void*    g_currentSwfContext = nullptr;
uint32_t g_swfCallDepth = 0;
float    g_swfFrameScale = 1.0f / 1024.0f;  // @ 0x82079B90
void*    g_swfGlobalObject = nullptr;
void*    g_swfGlobalScope = nullptr;
void*    g_swfStringBuffer = nullptr;
void*    g_vtable_swfSCRIPTOBJECT = nullptr;

}  // namespace rage
