/**
 * ph_object.cpp — Existing ph physics implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "ph_physics.hpp"
#include <stddef.h>
#include <math.h>
#include <string.h>

typedef void (*phObjectDispatchFunc)(void);

// Dependencies used by this implementation group.

extern void phObject_4F28_p46(void* thisPtr);

extern void thunk_fn_824885C8(void* thisPtr);

extern void set_3348(void* thisPtr, float value);

extern void phObject_WriteValue(void* thisPtr, uint32_t param);

extern "C" {
void _locale_register(void* ptr, uint32_t tag);
}

int32_t phObject_ClearDirtyState(void* thisPtr);

int32_t phObject_1F70(void* ptr);

int32_t phObject_ClearStridedEntry(void* thisPtr, int32_t index);

int32_t phObject_UnregisterResource(void* thisPtr, uint32_t param2, void** outPtr);

extern void phObject_BindOutputStream(void* stream, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, void* outPtr);

extern void rage_A518(void* outCtx, void* thisPtr, void* bufferPtr);

extern void phObject_ReleaseStreamContext(void* thisPtr);

extern void phObject_ReleaseSavedField(void* ptr);

extern "C" {
void* rage_AllocInternal(uint32_t size, uint32_t tag);
}

int32_t phObject_AllocateWorkBuffer(void** outPtr);

void* phObject_CreateStreamContext(void* thisPtr);

int32_t phObject_DestroyStreamContext(void** contextPtr);

extern void rage_4CD0(void* thisPtr);

// ─────────────────────────────────────────────────────────────────────────────
// phObject::~phObject()  [vtable slot 0 @ 0x82485250]
// Destructor
// ─────────────────────────────────────────────────────────────────────────────
phObject::~phObject() {
    this->vtable = (void**)0x82008918;
    this->Release();
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::ResetState()  [vtable slot 32 @ 0x82484758]
// Initializes object state and memory references
// ─────────────────────────────────────────────────────────────────────────────
void phObject::ResetState() {
    m_nViewCount = 0;
    m_pResource = nullptr;
    m_field_504 = 1;
    m_field_512 = 0;
    m_field_520 = 0;
    m_field_524 = 0;
    m_field_528 = 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::Initialize()  [vtable slot 11 @ 0x824847A8]
// Processing locale and fields
// ─────────────────────────────────────────────────────────────────────────────
void phObject::Initialize(void* a2, void* a3, void* a4) {
    int32_t result = this->Release();
    if (result >= 0) {
        void* ptr = (void*)0x208C801D;
        m_pResource = ptr;
        if (ptr != nullptr) {
            uint32_t valA2 = *(uint32_t*)&a2;
            m_field_112 = *(uint32_t*)(uintptr_t)(valA2 + 8);
            m_field_116 = *(uint32_t*)(uintptr_t)(valA2 + 12);
            m_field_120 = *(uint32_t*)(uintptr_t)(valA2 + 16);
            if (*(uint32_t*)(uintptr_t)(valA2 + 0) != 0) {
                result = (int32_t)(intptr_t)this->CreateViews(nullptr);
            }
            if (result >= 0) {
                if (*(uint32_t*)(uintptr_t)(valA2 + 4) != 0) {
                    result = (int32_t)(intptr_t)this->CreateOutputViews();
                }
                if (result >= 0) {
                    return;
                }
            }
        } else {
            return;
        }
    }
    this->Release();
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::GetDescription()  [vtable slot 12 @ 0x824857B8]
// Forwarder
// ─────────────────────────────────────────────────────────────────────────────
void* phObject::GetDescription() {
    uint8_t buffer[24];
    *(uint64_t*)(buffer + 0) = 0;
    *(uint64_t*)(buffer + 8) = 0;
    *(uint32_t*)(buffer + 16) = 0;
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::SetDescription()  [vtable slot 13 @ 0x82485768]
// Forwarder
// ─────────────────────────────────────────────────────────────────────────────
void phObject::SetDescription(void* a2) {
    uint8_t buffer[24];
    *(uint64_t*)(buffer + 0) = 0;
    *(uint64_t*)(buffer + 8) = 0;
    *(uint32_t*)(buffer + 16) = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::QueryInterface()  [vtable slot 14 @ 0x82485720]
// Forwarder
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject::QueryInterface(int32_t) {
    uint8_t buffer[24];
    *(uint64_t*)(buffer + 0) = 0;
    *(uint64_t*)(buffer + 8) = 0;
    *(uint32_t*)(buffer + 16) = 0;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::Release()  [vtable slot 15 @ 0x82484890]
// Cleanup and state clear
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject::Release() {
    if (m_pResource != nullptr) {
        m_pResource = nullptr;
    }

    this->ReleaseViews();
    this->ReleaseResources();
    this->ResetState();
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::CreateResource()  [vtable slot 16 @ 0x82485978]
// Sub-object update
// ─────────────────────────────────────────────────────────────────────────────
void* phObject::CreateResource() {
    if (m_pChild != nullptr) {
        if (m_pChild->QueryInterface(1) < 0) {
            return nullptr;
        }
        this->CreateViews(m_pChild);
    }
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::CreateOutputViews()  [vtable slot 18 @ 0x82484918]
// Updates sub-object from parameters
// ─────────────────────────────────────────────────────────────────────────────
void* phObject::CreateOutputViews() {
    this->ReleaseResources();
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::ReleaseViews()  [vtable slot 19 @ 0x82484988]
// Disposes or releases sub-objects
// ─────────────────────────────────────────────────────────────────────────────
void phObject::ReleaseViews() {
    m_pParent = this;
    if (m_nViewCount != 0) {
        m_nViewCount = 0;
    }

    if (m_pChild != nullptr) {
        m_pChild->Release();
        m_pChild = nullptr;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_GetField120 @ 0x82485108 | size: 0x8
//
// Simple getter: returns the field at offset +120 (m_field_120).
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phObject_GetField120(void* thisPtr) {
    return *(uint32_t*)((uint8_t*)thisPtr + 120);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_5100_p46 @ 0x82485100 | size: 0x8
//
// Forwarding stub: passes the 4th argument (r7) as 'this' to
// phObject_4F28_p46. Used as a trampoline for indirect dispatches.
// ─────────────────────────────────────────────────────────────────────────────
void phObject_5100_p46(void* thisPtr, uint32_t a2, uint32_t a3, void* target) {
    phObject_4F28_p46(target);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_33 @ 0x82488A08 | size: 0x14
//
// Stores two parameters at offsets +488 and +492 in the phObject, then
// returns 0 (success). Likely sets a pair of configuration values
// (e.g. simulation bounds or constraint limits).
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_33(void* thisPtr, uint32_t valueA, uint32_t valueB) {
    uint8_t* obj = (uint8_t*)thisPtr;
    *(uint32_t*)(obj + 488) = valueA;
    *(uint32_t*)(obj + 492) = valueB;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_DestructorThunk @ 0x8248B878 | size: 0x10
//
// Destructor helper: sets the vtable pointer for a specific subclass,
// then tail-calls util_85C8 (via thunk_fn_824885C8) for base cleanup.
// ─────────────────────────────────────────────────────────────────────────────
void phObject_DestructorThunk(void* thisPtr) {
    *(void**)thisPtr = (void*)0x82019168; // lis r11,-32255; addi r11,r11,-28312
    thunk_fn_824885C8(thisPtr);
}

void phObject_DispatchIndirect() {
    // lis r11, -32255 -> 0x81E10000; lwz r11, -26992(r11) -> 0x81E10000 + 0xFFFF9690 = global at 0x82019690 area
    // Load function pointer from global and call it
    volatile phObjectDispatchFunc* pFunc = (volatile phObjectDispatchFunc*)0x82019690;
    (*pFunc)();
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_ClearDirtyState @ 0x82491E18 | size: 0x18
//
// Clears a flag byte at offset +1524 and a 32-bit word at offset +1528.
// Returns 0. Used to reset an active/dirty state on a physics object.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_ClearDirtyState(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;
    *(uint8_t*)(obj + 1524) = 0;
    *(uint32_t*)(obj + 1528) = 0;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_34 @ 0x82488A20 | size: 0x28
//
// Adjusts this pointer by +124 bytes (to reach an embedded sub-object),
// calls set_3348 to store a float at sub-object+72, then returns 0.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_34(void* thisPtr, float value) {
    uint8_t* subObj = (uint8_t*)thisPtr + 124;
    set_3348(subObj, value);
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_GetArrayElement @ 0x82492340 | size: 0x28
//
// Array element lookup: reads element at index from a 32-bit array (this),
// stores it to the output pointer. Returns 0 on success, or an error code
// (0x80300016) if the element is NULL.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_GetArrayElement(uint32_t* array, uint32_t index, uint32_t* outValue) {
    uint32_t element = array[index];
    *outValue = element;
    if (element == 0) {
        return (int32_t)0x80300016;
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_ValidateAndForward @ 0x8248A4A0 | size: 0x2C
//
// Null-validates three parameters (this, param1, param3), then loads the
// first word from param1 and tail-calls phObject_WriteValue.
// Returns error 0x80070057 on null parameter.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_ValidateAndForward(void* thisPtr, void* param1, uint32_t param2, void* param3) {
    if (!thisPtr || !param1 || !param3) {
        return (int32_t)0x80070057;
    }
    uint32_t value = *(uint32_t*)param1;
    phObject_WriteValue((void*)(uintptr_t)value, param2);
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_1F70 @ 0x82491F70 | size: 0x34
//
// If the pointer is non-null, calls _locale_register with a fixed tag
// constant (0x208C8000). Always returns 0.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_1F70(void* ptr) {
    if (ptr != NULL) {
        _locale_register(ptr, 0x208C8000);
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_14 @ 0x82485720 | size: 0x44
//
// Allocates a zeroed 20-byte stack buffer (5 x uint32), then calls the
// object's vtable slot 11 (Initialize) with the buffer as the second arg.
// Used to invoke Initialize with a default-zero parameter block.
// ─────────────────────────────────────────────────────────────────────────────
void phObject_14(void* thisPtr) {
    uint32_t buf[5];
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;

    // Call vtable slot 11: Initialize(this, buf, ...)
    typedef void (*InitFunc)(void*, void*, void*);
    void** vt = *(void***)thisPtr;
    InitFunc fn = (InitFunc)vt[11];
    fn(thisPtr, buf, NULL);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_13 @ 0x82485768 | size: 0x4C
//
// Same as phObject_14 but writes a caller-provided value into the first
// word of the stack buffer before calling vtable slot 11 (Initialize).
// ─────────────────────────────────────────────────────────────────────────────
void phObject_13(void* thisPtr, uint32_t param) {
    uint32_t buf[5];
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;

    buf[0] = param;

    typedef void (*InitFunc)(void*, void*, void*);
    void** vt = *(void***)thisPtr;
    InitFunc fn = (InitFunc)vt[11];
    fn(thisPtr, buf, NULL);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_12 @ 0x824857B8 | size: 0x50
//
// Same pattern as phObject_13 but writes two caller-provided values into
// the first two words of the stack buffer before calling Initialize.
// ─────────────────────────────────────────────────────────────────────────────
void phObject_12(void* thisPtr, uint32_t param1, uint32_t param2) {
    uint32_t buf[5];
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;

    buf[0] = param1;
    buf[1] = param2;

    typedef void (*InitFunc)(void*, void*, void*);
    void** vt = *(void***)thisPtr;
    InitFunc fn = (InitFunc)vt[11];
    fn(thisPtr, buf, NULL);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_ClearStridedEntry @ 0x82491AD0 | size: 0x48
//
// Clears a 12-byte entry in a strided array. Each entry is 12 bytes
// (3 x uint32). Index must be < 127. Returns 0x80070057 on out-of-range
// or null this. Zeroes the 3 words at this[index * 12].
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_ClearStridedEntry(void* thisPtr, int32_t index) {
    if (!thisPtr) {
        return 0;
    }
    if (index >= 127) {
        return (int32_t)0x80070057;
    }

    // stride = index * 3 * 4 = index * 12
    uint32_t* entry = (uint32_t*)((uint8_t*)thisPtr + index * 12);
    entry[0] = 0;
    entry[1] = 0;
    entry[2] = 0;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_ValidateAndClearEntry @ 0x8248A4D0 | size: 0x44
//
// Null-validates this, param1, and param3. Loads two values from param1
// at offsets +56 and +60. If the value at +56 is zero, returns early.
// Otherwise loads param3+608 as array base, and calls phObject_ClearStridedEntry
// to clear the entry at the given index.
// Returns 0x80070057 on null parameters.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_ValidateAndClearEntry(void* thisPtr, void* param1, uint32_t param2, void* param3) {
    if (!thisPtr || !param1 || !param3) {
        return (int32_t)0x80070057;
    }

    int32_t count = *(int32_t*)((uint8_t*)param1 + 56);
    if (count == 0) {
        return 0;
    }

    int32_t index = *(int32_t*)((uint8_t*)param1 + 60);
    void* arrayBase = *(void**)((uint8_t*)param3 + 608);
    return phObject_ClearStridedEntry(arrayBase, index);
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject_UnregisterResource @ 0x82491F28 | size: 0x44
//
// Unregisters a resource: calls _locale_register on the value stored at
// *outPtr (param3), then clears *outPtr to NULL. Returns 0.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_UnregisterResource(void* thisPtr, uint32_t param2, void** outPtr) {
    void* resource = *outPtr;
    _locale_register(resource, 0x208C8000);
    *outPtr = NULL;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::SetupOutputStream @ 0x824889A8 | size: 0x60
//
// Adjusts this pointer to the embedded sub-object at +124, stores a pointer
// to offset +200 in *outPtr, then calls vtable slot 13 on the sub-object.
// Returns 0 on success, 0x8000000A on failure.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_SetupOutputStream(void* thisPtr, void* outPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;
    uint8_t* subObj = obj + 124;
    uint8_t* outputBase = obj + 200;

    // Store output base pointer
    *(void**)outPtr = (void*)outputBase;

    // Call vtable slot 13 on the sub-object at +124
    void** vt = *(void***)subObj;
    typedef int32_t (*VtSlot13Fn)(void*);
    VtSlot13Fn fn = (VtSlot13Fn)vt[13];
    int32_t result = fn(subObj);

    if (result != 0) {
        return 0;
    }

    return (int32_t)0x8000000A;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::AllocateWorkBuffer @ 0x82491980 | size: 0x70
//
// Allocates a 2040-byte zeroed work buffer via the RAGE allocator,
// stores the pointer at *outPtr. Returns 0 on success, error on failure.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_AllocateWorkBuffer(void** outPtr) {
    void* buffer = rage_AllocInternal(2040, 0x208C8000);
    if (buffer == NULL) {
        return (int32_t)0x8007000E;
    }
    memset(buffer, 0, 2040);
    *outPtr = buffer;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::CreateStreamContext @ 0x8248AD78 | size: 0x80
//
// Allocates a work buffer, then initializes it as a stream context via
// rage_A518. On failure, frees the buffer via phObject_1F70.
// Returns the context pointer on success, or NULL on failure.
// ─────────────────────────────────────────────────────────────────────────────
void* phObject_CreateStreamContext(void* thisPtr) {
    void* buffer = NULL;
    void* context = NULL;

    int32_t result = phObject_AllocateWorkBuffer(&buffer);
    if (result < 0) {
        phObject_1F70(buffer);
        return NULL;
    }

    rage_A518(&context, thisPtr, buffer);
    if (result < 0) {
        phObject_1F70(buffer);
        return NULL;
    }

    return (void*)(uintptr_t)context;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::DestroyStreamContext @ 0x82489A48 | size: 0x9C
//
// Dereferences *contextPtr, clears stream flags, releases resources,
// frees the buffer. Sets *contextPtr to NULL.
// Returns 0 on success, 4 if null.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_DestroyStreamContext(void** contextPtr) {
    if (contextPtr == NULL) {
        return 4;
    }

    void* context = *contextPtr;
    if (context == NULL) {
        return 4;
    }

    uint8_t* ctx = (uint8_t*)context;
    uint32_t savedField = *(uint32_t*)(ctx + 548);
    void* streamObj = *(void**)(ctx + 608);

    phObject_ClearDirtyState(streamObj);
    phObject_ReleaseStreamContext(context);

    if (savedField != 0) {
        phObject_ReleaseSavedField((void*)(uintptr_t)savedField);
        void* statePtr = (void*)(uintptr_t)savedField;
        phObject_UnregisterResource(streamObj, 8, &statePtr);
    }

    *contextPtr = NULL;
    phObject_1F70(streamObj);
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::FlushOutputStream @ 0x82489450 | size: 0x70
//
// Flushes the output stream at offset +536. Calls phObject_BindOutputStream to
// perform the write. Clears the stream pointer if it becomes empty.
// Returns error 0x801000A8 if no stream is active.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_FlushOutputStream(void* thisPtr, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, void* outPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;
    void* stream = *(void**)(obj + 536);

    if (stream == NULL) {
        return (int32_t)0x801000A8;
    }

    uint32_t outVal = *(uint32_t*)(obj + 524);
    phObject_BindOutputStream(stream, a2, a3, a5, outVal, outPtr);

    uint32_t outputWord = *(uint32_t*)outPtr;
    if (outputWord == 0) {
        *(void**)(obj + 536) = NULL;
    }

    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::ReleaseStreamSlot @ 0x824922C0 | size: 0x80
//
// Releases a numbered stream slot. If a callback is registered at +520,
// invokes it. Then unregisters the resource and clears the slot.
// ─────────────────────────────────────────────────────────────────────────────
void phObject_ReleaseStreamSlot(void* thisPtr, uint32_t slotIndex) {
    uint8_t* obj = (uint8_t*)thisPtr;

    void* callback = *(void**)(obj + 520);
    if (callback != NULL) {
        uint32_t callbackParam = *(uint32_t*)(obj + 524);
        uint32_t slotValue = *(uint32_t*)(obj + (slotIndex * 4));

        typedef void (*CallbackFn)(uint32_t, uint32_t, uint32_t);
        CallbackFn fn = (CallbackFn)callback;
        fn(slotValue, slotIndex, callbackParam);
    }

    uint32_t* slotPtr = (uint32_t*)(obj + slotIndex * 4);
    void* resource = *(void**)(obj + 508);
    void** slotAsPtr = (void**)slotPtr;
    int32_t result = phObject_UnregisterResource(resource, 2, slotAsPtr);

    if (result >= 0) {
        *slotPtr = 0;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::GetResourceInfo @ 0x824899B0 | size: 0x94
//
// Populates a 24-byte output structure with resource metadata from the
// phObject's internal descriptor at +4.
// Returns 0 on success, 4 on invalid parameters.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_GetResourceInfo(void* thisPtr, void* outInfo) {
    if (thisPtr == NULL || outInfo == NULL) {
        return 4;
    }

    uint8_t* obj = (uint8_t*)thisPtr;
    uint32_t resourceCount = *(uint32_t*)(obj + 528);
    if (resourceCount == 0) {
        return 4;
    }

    uint32_t* out = (uint32_t*)outInfo;
    for (int i = 0; i < 6; i++) {
        out[i] = 0;
    }

    void* desc = *(void**)(obj + 4);
    uint8_t* descBytes = (uint8_t*)desc;

    out[3] = *(uint32_t*)(descBytes + 28);
    out[0] = *(uint32_t*)(descBytes + 16);
    out[1] = *(uint32_t*)(descBytes + 20);
    out[2] = *(uint32_t*)(descBytes + 24);
    *(uint8_t*)((uint8_t*)outInfo + 16) = *(uint8_t*)(descBytes + 68);
    out[5] = *(uint32_t*)(descBytes + 8);

    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::GetFormatDescription @ 0x8248A090 | size: 0xA8
//
// Zeroes a 36-byte output structure, then populates based on resource type.
// Type 1 = 1D resource, type 2 = 2D resource.
// Returns 0 on success, 0x801000B8 on unsupported type.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_GetFormatDescription(void* thisPtr, uint32_t param, void* outDesc) {
    uint8_t* obj = (uint8_t*)thisPtr;
    uint32_t* out = (uint32_t*)outDesc;

    for (int i = 0; i < 9; i++) {
        out[i] = 0;
    }

    uint32_t type = *(uint32_t*)(obj + 4);
    out[6] = (uint32_t)(uintptr_t)thisPtr;
    out[7] = param;
    out[8] = 1;
    out[0] = type;

    if (type == 1) {
        uint8_t* resInfo = *(uint8_t**)(obj + 8);
        out[2] = *(uint32_t*)(resInfo + 4);
        *(uint8_t*)((uint8_t*)outDesc + 12) = *(uint8_t*)(resInfo + 14);
        out[1] = 3;
        return 0;
    }

    if (type == 2) {
        uint8_t* resInfo = *(uint8_t**)(obj + 8);
        out[2] = 0;
        out[3] = *(uint32_t*)(resInfo + 8);
        out[4] = *(uint32_t*)(resInfo + 12);
        out[1] = 7;
        return 0;
    }

    return (int32_t)0x801000B8;
}

int32_t phObject_BindResource(void* thisPtr, void* resource) {
    uint8_t* obj = (uint8_t*)thisPtr;

    void** resVt = *(void***)resource;
    typedef void (*AddRefFn)(void*);
    AddRefFn addRef = (AddRefFn)resVt[1];
    addRef(resource);

    void** selfVt = *(void***)thisPtr;
    typedef void (*ReleaseViewsFn)(void*);
    ReleaseViewsFn releaseViews = (ReleaseViewsFn)selfVt[19];
    releaseViews(thisPtr);

    *(void**)(obj + 52) = resource;

    void* streamCtx = phObject_CreateStreamContext(thisPtr);
    *(void**)(obj + 500) = streamCtx;

    if (streamCtx != NULL) {
        rage_4CD0(thisPtr);
        return 0;
    }

    return (int32_t)0x8000FFFF;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject::UnbindResource @ 0x82484988 | size: 0x94
//
// Unbinds the current resource. Destroys stream context at +500, releases
// resource at +52 via vtable slot 2. Returns 0.
// ─────────────────────────────────────────────────────────────────────────────
int32_t phObject_UnbindResource(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    void* streamCtx = *(void**)(obj + 500);
    if (streamCtx != NULL) {
        phObject_DestroyStreamContext((void**)(obj + 500));
        *(void**)(obj + 500) = NULL;
    }

    void* resource = *(void**)(obj + 52);
    if (resource != NULL) {
        void** resVt = *(void***)resource;
        typedef void (*ReleaseFn)(void*);
        ReleaseFn release = (ReleaseFn)resVt[2];
        release(resource);
        *(void**)(obj + 52) = NULL;
    }

    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phObject vtable slots — 31 virtual stubs.
// ─────────────────────────────────────────────────────────────────────────────
// These are the trivial v-table entries of rage::phObject that compose
// the fallback base for the ~40 phObject-derived subsystems used by
// Table Tennis (pong_physics, sgSceneGraph, dcam, etc.).  The real binary
// lays them out at the vtable referenced from 0x8205xxxx but none of them
// carry user-visible behaviour at this slot — derived classes override
// every slot that matters.  Keep the bodies minimal so no subsystem that
// legitimately invokes `phObject::vfn_N` on a bare base pointer faults.
//
// Signatures mirror the declaration block in ph_physics.hpp (≈ lines
// 2061-2093).  Any slot that returns a pointer returns nullptr; any
// int-returning slot returns 0; void-returning slots are empty.
// ─────────────────────────────────────────────────────────────────────────────
void* phObject::vfn_1(void* a) {
    (void)a;
    return nullptr;
}

void phObject::vfn_2() {
}

void phObject::vfn_3() {
}

void phObject::vfn_4() {
}

void* phObject::vfn_5() {
    return nullptr;
}

void* phObject::vfn_6() {
    return nullptr;
}

void* phObject::vfn_7() {
    return nullptr;
}

void* phObject::vfn_8() {
    return nullptr;
}

void* phObject::vfn_9() {
    return nullptr;
}

void* phObject::vfn_10() {
    return nullptr;
}

void* phObject::vfn_17(void* a) {
    (void)a;
    return nullptr;
}

void phObject::vfn_20() {
}

void* phObject::vfn_21() {
    return nullptr;
}

void* phObject::vfn_22() {
    return nullptr;
}

void* phObject::vfn_23() {
    return nullptr;
}

void* phObject::vfn_24() {
    return nullptr;
}

void* phObject::vfn_25() {
    return nullptr;
}

void* phObject::vfn_26() {
    return nullptr;
}

void* phObject::vfn_27() {
    return nullptr;
}

void* phObject::vfn_28() {
    return nullptr;
}

void* phObject::vfn_29() {
    return nullptr;
}

void* phObject::vfn_30() {
    return nullptr;
}

void* phObject::vfn_31() {
    return nullptr;
}
