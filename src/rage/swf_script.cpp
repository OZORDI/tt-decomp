/**
 * swf_script.cpp — rage::swfSCRIPTOBJECT, swfACTIONFUNC and swfSCRIPTARRAY
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "swf_internal.hpp"
#include "game/pong_strings.hpp"

namespace rage {

// ===========================================================================
// swfSCRIPTOBJECT — ActionScript object representation
// ===========================================================================

/**
 * swfSCRIPTOBJECT::swfSCRIPTOBJECT() @ 0x823F8AE0 | size: 0x64
 *
 * Constructor. Initializes the script object and links it into the global
 * script object pool. The pool is a doubly-linked list maintained in SDA.
 */
swfSCRIPTOBJECT::swfSCRIPTOBJECT() {
    // Set vtable pointer (lis r11,-32249; addi r11,r11,19732)
    // Calculation: (-32249 << 16) + 19732 = 0x82074D14

    // Initialize linked list pointers
    m_pNext = nullptr;  // +0x04
    m_pPrev = nullptr;  // +0x08

    // Link into global script object pool
    void* pool = g_swfScriptObjectPool;  // SDA offset 19540
    if (pool) {
        void* currentTail = *((void**)((char*)pool + 12));  // pool->tail

        // Walk to end of list
        while (currentTail) {
            void* next = *((void**)((char*)currentTail + 12));  // currentTail->next
            if (!next) break;
            currentTail = next;
        }

        // Link this object at the end
        if (currentTail) {
            *((void**)((char*)currentTail + 0)) = this;  // currentTail->next = this
        }
        *((void**)((char*)pool + 12)) = this;  // pool->tail = this

        // Increment pool count
        uint16_t count = *((uint16_t*)((char*)pool + 6));
        *((uint16_t*)((char*)pool + 6)) = count + 1;
    }

    // Update vtable to final swfSCRIPTOBJECT vtable
    // lis r11,-32249; addi r11,r11,19660 = 0x82074D0C
}

/**
 * swfSCRIPTOBJECT::~swfSCRIPTOBJECT() @ 0x823F8B70 | size: 0x70
 *
 * Destructor. Calls base constructor then conditionally frees if needed.
 * Also handles unlinking from the global script object pool.
 */
swfSCRIPTOBJECT::~swfSCRIPTOBJECT() {
    // Call base constructor (sets vtable)
    // The actual unlinking from pool happens in the scalar destructor
}

/**
 * swfSCRIPTOBJECT::EnumerateMembers @ 0x823FED10 | size: 0x8
 *
 * Delegates to the SYMTAB member table at +4 for property enumeration.
 */
void swfSCRIPTOBJECT::EnumerateMembers() {
    swfSymtab_Enumerate((char*)this + 4);
}

/**
 * swfSCRIPTOBJECT::GetMemberCount @ 0x823F8B48 | size: 0x24
 *
 * Returns the number of properties on this script object by walking
 * the SYMTAB linked list at +4. Each node's next pointer is at +12.
 */
int swfSCRIPTOBJECT::GetMemberCount() {
    int count = 0;
    void* node = m_pMemberTable;
    while (node) {
        count++;
        node = *(void**)((char*)node + 12);
    }
    return count;
}

/**
 * swfSCRIPTOBJECT::VisitMembers @ 0x823FC1A0 | size: 0x8
 *
 * No-op stub — intended for garbage collection or debug traversal.
 */
int swfSCRIPTOBJECT::VisitMembers() {
    // No-op
    return 0;
}

/**
 * swfSCRIPTOBJECT::GetMember @ 0x823FBFC0 | size: 0x1DC
 *
 * ActionScript GetMember — resolves a named property on this object.
 * Special-cases "this" (returns self as type 5/object) and "prototype"
 * (returns prototype chain entry at +12, allocating from pool if needed).
 * Falls back to SYMTAB lookup on the local member table, then the global
 * object table, then the global scope chain.
 *
 * @param name   Interned property name to look up
 * @param result Output: {value, type} pair written on success
 * @return       true if found, false otherwise
 */
bool swfSCRIPTOBJECT::GetMember(const char* name, void* result) {
    extern void* g_swfStringBuffer;       // @ 0x82604850
    extern void* g_swfGlobalObject;       // @ 0x82602818
    extern void* g_swfGlobalScope;        // @ 0x8260282C
    // Intern the property name
    const char* interned = swfInternString(name, &g_swfStringBuffer, SWF_INTERN_BUFFER_SIZE);

    // Special case: "this" — return self as object
    if (strcmp(interned, "this") == 0) {
        auto* pair = static_cast<swfValuePair*>(result);
        pair->data = ToGuestAddress(this);
        pair->type = SWF_VALUE_OBJECT;
        return true;
    }

    // Special case: "prototype" — return prototype chain object
    if (strcmp(interned, "prototype") == 0) {
        GuestAddress protoAddress =
            *reinterpret_cast<GuestAddress*>(reinterpret_cast<uint8_t*>(this) + 12);
        void* proto = FromGuestAddress<void>(protoAddress);
        if (!proto) {
            // Allocate a new prototype object from the pool
            auto* pool = static_cast<uint8_t*>(::g_swfScriptObjectPool);
            const GuestAddress freeAddress =
                *reinterpret_cast<GuestAddress*>(pool + 12);
            void* freeObj = FromGuestAddress<void>(freeAddress);
            if (freeObj == nullptr) return false;

            uint16_t count = *reinterpret_cast<uint16_t*>(pool + 6);
            const GuestAddress nextAddress = *static_cast<GuestAddress*>(freeObj);

            *reinterpret_cast<uint16_t*>(pool + 6) =
                static_cast<uint16_t>(count + 1u);
            *reinterpret_cast<GuestAddress*>(pool + 12) = nextAddress;

            if (freeObj) {
                // Initialize the new object
                extern void* g_vtable_swfSCRIPTOBJECT;  // @ 0x82074D14
                *(void**)freeObj = &g_vtable_swfSCRIPTOBJECT;
                *((uint32_t*)((char*)freeObj + 8)) = 0;
                *((uint32_t*)((char*)freeObj + 4)) = 0;
                *((uint32_t*)((char*)freeObj + 12)) = 0;
            }
            protoAddress = ToGuestAddress(freeObj);
            *reinterpret_cast<GuestAddress*>(
                reinterpret_cast<uint8_t*>(this) + 12) = protoAddress;
        }
        // Return prototype
        auto* pair = static_cast<swfValuePair*>(result);
        pair->data = protoAddress;
        pair->type = SWF_VALUE_OBJECT;
        return true;
    }

    // General case: search local SYMTAB
    void* entry = swfSymtab_Lookup((char*)this + 4, interned);
    if (entry) {
        *(uint32_t*)result = *(uint32_t*)entry;
        *((uint32_t*)result + 1) = *((uint32_t*)entry + 1);
        return true;
    }

    // Fallback: search global object table
    entry = swfSymtab_Lookup(g_swfGlobalObject, interned);
    if (entry) {
        *(uint32_t*)result = *(uint32_t*)entry;
        *((uint32_t*)result + 1) = *((uint32_t*)entry + 1);
        return true;
    }

    // Fallback: search global scope chain
    void* scopeSymtab = (char*)g_swfGlobalScope + 4;
    entry = swfSymtab_Lookup(scopeSymtab, interned);
    if (entry) {
        *(uint32_t*)result = *(uint32_t*)entry;
        *((uint32_t*)result + 1) = *((uint32_t*)entry + 1);
        return true;
    }

    return false;
}

/**
 * swfSCRIPTOBJECT::SetMember @ 0x823FC8A8 | size: 0x5C
 *
 * Sets a named property on this script object. Interns the name string,
 * then inserts the (name, value) pair into the SYMTAB member table at +4.
 */
void swfSCRIPTOBJECT::SetMember(const char* name, void* value) {
    extern void* g_swfStringBuffer;  // @ 0x82604850

    const char* internedName = swfInternString(name, &g_swfStringBuffer, SWF_INTERN_BUFFER_SIZE);
    swfSymtab_Insert((char*)this + 4, internedName, value);
}

/**
 * swfSCRIPTOBJECT::DeleteMember @ 0x823FC848 | size: 0x60
 *
 * Deletes a named property. Builds an {name, 1} "undefined" pair on
 * the stack, calls GetMember (vtable slot 10) to notify watchers,
 * then removes the key from the SYMTAB.
 */
void swfSCRIPTOBJECT::DeleteMember(const char* name) {
    // Build a stack pair: {name_ptr, type=1 (undefined)}
    struct { uint32_t nameRef; uint32_t type; } undefinedPair;
    undefinedPair.nameRef = (uint32_t)(uintptr_t)name;
    undefinedPair.type = SWF_VALUE_UNDEFINED;

    // Notify via GetMember (virtual slot 10) — virtual dispatch on this
    this->GetMember((const char*)&undefinedPair, &undefinedPair);

    // Remove from symbol table
    swfSymtab_Delete((char*)this + 4, name);
}

/**
 * swfSCRIPTOBJECT::Invoke @ 0x823FEA28 | size: 0x120
 *
 * ActionScript method invocation. Looks up the named method via
 * GetMember (vtable slot 10), then dispatches based on result type:
 *   type 6: native C function — direct call with (this, args, nArgs, outResult)
 *   type 5: script object — calls Execute (vtable slot 14) on it
 *   not found: logs "Unsupported script method: %s", sets result to {0, type=3}
 *
 * For type-5 calls, checks if the call stack depth increased (indicating
 * a return value was pushed), and copies the result from the stack.
 */
void swfSCRIPTOBJECT::Invoke(const char* methodName, void* args, int argCount, void* outResult) {

    // Set up GetMember call: lookupKey = {methodName, type=7 (string)}
    // lookupResult = {0, 0} (will be filled in)
    swfValuePair lookupKey = { (uint32_t)(uintptr_t)methodName, SWF_VALUE_STRING };
    swfValuePair lookupResult = { 0, 0 };
    swfValuePair* resultValue = (swfValuePair*)outResult;

    // Call GetMember (virtual slot 10) — virtual dispatch on this
    bool found = this->GetMember((const char*)&lookupKey, &lookupResult);

    if (!found) {
        // Method not found
        rage_DebugLog(g_str_swf_unsupportedMethod, methodName);
        resultValue->data = 0;
        resultValue->type = SWF_VALUE_DELETED;  // undefined
        return;
    }

    // Initialize result to {0, type=object}
    resultValue->data = 0;
    resultValue->type = SWF_VALUE_OBJECT;

    if (lookupResult.type == SWF_VALUE_NATIVE_FUNC) {
        // Type 6: native function pointer — call directly
        typedef void (*NativeFunc)(void*, void*, int, void*);
        NativeFunc fn = (NativeFunc)(uintptr_t)lookupResult.data;
        fn(this, args, argCount, outResult);
    } else if (lookupResult.type == SWF_VALUE_OBJECT) {
        // Type 5: script object — call its Execute method (vtable slot 14).
        // Callable script objects are always swfACTIONFUNC (slot 14 is only
        // defined there); virtual dispatch picks the right derived override.
        swfACTIONFUNC* callableObj = (swfACTIONFUNC*)(uintptr_t)lookupResult.data;
        if (callableObj == nullptr) {
            resultValue->data = 0;
            resultValue->type = SWF_VALUE_DELETED;
            return;
        }

        extern uint32_t g_swfCallDepth;  // @ 0x826064EC
        uint32_t prevDepth = g_swfCallDepth;

        callableObj->Execute(args, argCount, this, 0);

        // If call stack depth increased, a return value was pushed
        if ((int32_t)g_swfCallDepth > (int32_t)prevDepth) {
            swfPopResult(outResult);
        }
    }
    // Other types: return the default {0, 5}
}

void swfSCRIPTOBJECT_ScalarDestructor(swfSCRIPTOBJECT* obj, int flags) {
    // Call constructor to reset vtable
    new (obj) swfSCRIPTOBJECT();

    if (flags & 0x1) {
        if (obj) {
            // Unlink from global pool
            void* pool = g_swfScriptArrayPool;  // SDA offset 19552
            void* tail = *((void**)((char*)pool + 12));
            *((void**)((char*)obj + 0)) = tail;

            uint16_t count = *((uint16_t*)((char*)pool + 6));
            *((uint16_t*)((char*)pool + 6)) = count + 1;
            *((void**)((char*)pool + 12)) = obj;
        }
    }
}

// ===========================================================================
// ===========================================================================
// swfACTIONFUNC — ActionScript function object
//
// swfACTIONFUNC wraps an inner swfSCRIPTOBJECT (at +7332, m_pInnerObject)
// and extends it with a local variable table for ActionScript closures.
// The local table stores up to m_localCount (at +132) named bindings,
// each as a 128-byte name string at +136 + index*128, with corresponding
// 8-byte {value, type} pairs in m_pLocalValues (at +7328).
//
// Most vtable methods are simple forwarding thunks that delegate to the
// inner object's corresponding vtable slot.
// ===========================================================================

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::ScalarDtor  [vtable slot 1 @ 0x823FF4E8]
// Forwards to inner object's scalar destructor (vtable slot 1).
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::ScalarDtor(int flags) {
    // Forward to inner MovieClip's scalar destructor (vtable slot 1).
    // Slot 1 is compiler-synthesised (not a declared virtual), so retain
    // explicit vtable indirection through a typed function pointer.
    swfINSTANCE* innerObj = m_pInnerObject;
    typedef void (*ScalarDtorFn)(swfINSTANCE*, int);
    void** vtable = *(void***)innerObj;
    ((ScalarDtorFn)vtable[1])(innerObj, flags);
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::NextFrame  [vtable slot 2 @ 0x823FF500]
// Forwards to inner object's vtable slot 2.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::NextFrame() {
    // Forward to inner MovieClip's NextFrame (virtual slot 2).
    // Original binary passes no context argument.
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->NextFrame(nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::PrevFrame  [vtable slot 3 @ 0x823FF518]
// Forwards to inner object's vtable slot 3.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::PrevFrame() {
    // Forward to inner MovieClip's PrevFrame (virtual slot 3).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->PrevFrame();
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::MarkDirty  [vtable slot 4 @ 0x823FF530]
// Forwards to inner object's vtable slot 4.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::MarkDirty() {
    // Forward to inner MovieClip's MarkDirty (virtual slot 4).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->MarkDirty();
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::SetVisible  [vtable slot 5 @ 0x823FF548]
// Forwards to inner object's vtable slot 5.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::SetVisible() {
    // Forward to inner MovieClip's SetVisible (virtual slot 5).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->SetVisible();
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::EnumerateMembers  [vtable slot 6 @ 0x823FF560]
// Forwards to inner object's vtable slot 6.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::EnumerateMembers() {
    // Forward to inner MovieClip's EnumerateMembers (virtual slot 6).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->EnumerateMembers();
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::VisitChildren  [vtable slot 7 @ 0x823FF578]
// Forwards to inner object's vtable slot 7.
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::VisitChildren() {
    // Forward to inner MovieClip's child lookup/create helper (virtual slot 7).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->FindOrCreateChildByDepth();
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::GetMemberCount  [vtable slot 8 @ 0x823FF2A8]
// Returns total member count: inner object's count + local variable count.
// ─────────────────────────────────────────────────────────────────────────────
int swfACTIONFUNC::GetMemberCount() {
    // Inner MovieClip's member count + this closure's local bindings.
    swfINSTANCE* innerObj = m_pInnerObject;  // +7332
    int innerCount = innerObj ? innerObj->GetMemberCount() : 0;
    return innerCount + m_localCount;  // +132
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::Invoke  [vtable slot 13 @ 0x823FF4D0]
// Forwards to inner object's Invoke (vtable slot 13).
// ─────────────────────────────────────────────────────────────────────────────
void swfACTIONFUNC::Invoke(const char* methodName, void* args, int argCount, void* outResult) {
    // Forward to inner MovieClip's Invoke (virtual slot 13).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) innerObj->Invoke(methodName, args, argCount, outResult);
}

// ─────────────────────────────────────────────────────────────────────────────
// swfACTIONFUNC::GetMember  [vtable slot 10 @ 0x823FF2F0]
//
// Searches local variable table first (name strings at +136, stride 128),
// then delegates to inner object's GetMember (vtable slot 10).
// Local entries store 8-byte {value, type} pairs in m_pLocalValues (+7328).
// ─────────────────────────────────────────────────────────────────────────────
bool swfACTIONFUNC::GetMember(const char* name, void* result) {
    // Intern the name string
    char internBuffer[SWF_INTERN_BUFFER_SIZE];
    const char* interned = swfInternString(name, internBuffer, SWF_INTERN_BUFFER_SIZE);

    // Search local variable table
    int localCount = m_localCount;  // +132
    if (localCount > 0) {
        const char* localNames = (const char*)this + 136;  // local name table
        for (int i = 0; i < localCount; i++) {
            // Compare interned name against local name entry (byte-by-byte)
            const char* entryName = localNames + i * 128;
            const char* src = interned;
            const char* dst = entryName;
            int diff = 0;
            while (*src != '\0') {
                diff = (int)(uint8_t)*src - (int)(uint8_t)*dst;
                if (diff != 0) break;
                src++;
                dst++;
            }
            if (diff == 0) {
                // Found — copy 8-byte value pair from m_pLocalValues
                uint32_t* localValues = (uint32_t*)m_pLocalValues;  // +7328
                uint32_t* out = (uint32_t*)result;
                out[0] = localValues[i * 2];
                out[1] = localValues[i * 2 + 1];
                return true;
            }
        }
    }

    // Not found locally — delegate to inner MovieClip's GetMember (slot 10).
    swfINSTANCE* innerObj = m_pInnerObject;  // +7332
    if (!innerObj) return false;
    return innerObj->GetMember(name, result);
}

int swfACTIONFUNC::VisitMembers() {
    // Forwards to inner MovieClip's VisitMembers (virtual slot 9).
    swfINSTANCE* innerObj = m_pInnerObject;
    return innerObj ? innerObj->VisitMembers() : 0;
}

/**
 * swfACTIONFUNC::SetMember() @ 0x823FF4A0 | size: 0x14
 *
 * Virtual function slot 11 - forwards to inner object's SetMember.
 * The inner object is stored at offset +7332.
 */
void swfACTIONFUNC::SetMember(const char* name, void* value) {
    // Forward to inner MovieClip's SetMember (virtual slot 11).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) {
        innerObj->SetMember(name, value);
    }
}

/**
 * swfACTIONFUNC::DeleteMember() @ 0x823FF4B8 | size: 0x14
 *
 * Virtual function slot 12 - forwards to inner object's DeleteMember.
 */
void swfACTIONFUNC::DeleteMember(const char* name) {
    // Forward to inner MovieClip's DeleteMember (virtual slot 12).
    swfINSTANCE* innerObj = m_pInnerObject;
    if (innerObj) {
        innerObj->DeleteMember(name);
    }
}

// ===========================================================================
// swfSCRIPTARRAY — ActionScript array object
// ===========================================================================

/**
 * swfSCRIPTARRAY::~swfSCRIPTARRAY @ 0x823FF218 | size: 0x80
 *
 * Destructor — sets vtable to swfSCRIPTARRAY, frees the element array
 * at +16 if capacity (+22) > 0, then calls swfSCRIPTOBJECT base
 * destructor. If the delete flag is set, adds this object back to
 * the SWF object pool's free list.
 */
swfSCRIPTARRAY::~swfSCRIPTARRAY() {
    // Free element array (at +16) if capacity (uint16 at +22) > 0
    uint16_t capacity = *(uint16_t*)((char*)this + 22);
    if (capacity > 0) {
        void* elements = *(void**)((char*)this + 16);
        rage_free(elements);
    }
    // swfSCRIPTOBJECT base destructor runs automatically via C++ chain
}

// swfSCRIPTARRAY overrides GetMember/SetMember for array-style access.
// Both overrides @ 0x823FEB48 / 0x823FEC38 recognise numeric index keys
// ("0", "1", ...) and "length", falling through to the script-object
// base for everything else. Pending dedicated lift; base lookup still
// handles string-named members correctly.
bool swfSCRIPTARRAY::GetMember(const char* name, void* result) { return swfSCRIPTOBJECT::GetMember(name, result); }
void swfSCRIPTARRAY::SetMember(const char* name, void* value) { swfSCRIPTOBJECT::SetMember(name, value); }

}  // namespace rage
