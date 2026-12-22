/**
 * ph_instances.cpp — Existing ph physics implementations grouped by owner.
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

// Dependencies used by this implementation group.

extern void* g_phGlobalState;

extern uint32_t g_mmioStoredValue;

extern void statePreInit_vfn_6(void* obj);

extern "C" {
void RtlEnterCriticalSection(void* cs);

void RtlLeaveCriticalSection(void* cs);

void phInst_SetMatrix_Impl(void* obj, void* a, void* b, void* c);

void ke_DispatchPhysics(void* state);

void phInst_Cleanup(void* obj);

uint32_t phInst_BFB8_2hr(void* obj);

void grc_SetupResource(void* a, void* b);

void msgMsgSink_Broadcast(void* sink, void* msg, void* data);
}

extern void util_C788(void* obj);

extern "C" void _locale_register(void* thisPtr, uint32_t key);

extern void ph_FC68_h(void* subObj);

extern void grc_2CC8(rage::phInst* inst, uint32_t r4_masked, uint32_t r5_masked);

extern void phInst_AC00_2hr(rage::phInst* inst);

extern void phInst_AB00(rage::phInst* inst, void* arg, const char* tag);

extern void phInst_8F10_p42(void* r3, uint32_t r4_zero, void* r5, void* r6, void* r7, void* r8);

void phInst_Compute5938(rage::phInst* inst, uint32_t* outSize);

uint32_t atSingleton_0100_p39(void* list, uint32_t currentOffset, int useNextLink);

namespace rage {

// ── RETURN_CONST / FIELD_GETTER / FIELD_SETTER (trivial, 8-12B) ───────────
int phInst_GetType() {
    return 0;
}

// vfn_18_D8A0_1 @ 0x8212D8A0
int phInst_GetFlags() {
    return 0;
}

// vfn_11_4158_1 @ 0x82124158

/**
 * phInst::GetField34D0 @ 0x821234D0 | size: 0x8
 * Returns the pointer stored at this+4 (the bound/shape pointer).
 */
void* phInst::GetBoundPtr() { // 34D0_g
    return (void*)(uintptr_t)this->m_pBound;
}

/**
 * phInst field accessors (8B each)
 */
void* phInst::GetField14() {
    return (void*)(uintptr_t)this->m_pBoundData;
}

// +0x14
void phInst::SetField9(void* val) {
    this->m_nRefCount = (uint32_t)(uintptr_t)val;
}

// +0x0C
void phInst::SetField11(void* val) {
    this->m_CriticalSection = (uint64_t)(uintptr_t)val;
}

// +0x10

/**
 * phInst::SetRotationQuat @ 0x82488830 | size: 0x8
 * Single-instruction setter: stw r4, 52(r3) / blr.
 * Writes the incoming pointer into m_pRotationQuat (field +0x34).
 * Identified via FLIRT as phInst_11.
 */
void phInst::SetRotationQuat(void* val) { // phInst_11 @ 0x82488830
    this->m_pRotationQuat = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(val));
}

/**
 * phInst::GetStaticSize @ 0x8216B628 | size: 0xC
 * Returns a static size constant (likely sizeof the base instance).
 */
int phInst::GetStaticSize() { // B628
    return 20;                // literal from scaffold: li r3,20
}

/**
 * phInst::StoreAndReturn @ 0x82121488 | size: 0x10
 * Stores value 20 into *outParam, returns 0.
 */
int phInst::StoreSize(int* outParam) { // 1488_sp
    *outParam = 20;
    return 0;
}

// ── VTABLE THUNKS (9 functions, 16-32B each) ─────────────────────────────

/**
 * phInst vtable dispatch thunks — adjust this pointer and/or forward
 * to a specific vtable slot. Used for MI adjustor thunks and forwarding.
 */
void phInst::ForwardSlot23(void* arg) { // 2B48_p45 @ 0x82122B48
    typedef void (*Fn)(void*, void*);
    ((Fn)(*(void***)this)[23])(this, arg);
}

void phInst::ForwardSlot12() { // phInst_45 @ 0x82129070 (20B)
    typedef void (*Fn)(void*);
    ((Fn)(*(void***)this)[12])(this);
}

// MI adjustor thunks (this -= 8, forward to slot)
void phInst::AdjustorSlot1() { // 5D40_2hr @ 0x82125D40
    typedef void (*Fn)(void*);
    void* adjusted = (char*)this - 8;
    ((Fn)(*(void***)adjusted)[1])(adjusted);
}

void phInst::AdjustorSlot2(void* arg) { // 5D60_p39 @ 0x82125D60
    typedef void (*Fn)(void*, void*);
    void* adjusted = (char*)this - 8;
    ((Fn)(*(void***)adjusted)[2])(adjusted, arg);
}

void phInst::AdjustorSlot5() { // BB20_2hr @ 0x8216BB20
    typedef void (*Fn)(void*);
    void* adjusted = (char*)this - 8;
    ((Fn)(*(void***)adjusted)[5])(adjusted);
}

void phInst::AdjustorSlot6(void* arg) { // BB40_2hr @ 0x8216BB40
    typedef void (*Fn)(void*, void*);
    void* adjusted = (char*)this - 8;
    ((Fn)(*(void***)adjusted)[6])(adjusted, arg);
}

// ── MULTI-FIELD SETTERS (zeroing) ────────────────────────────────────────

/**
 * phInstStatic::ClearMotionState @ 0x82129070 | size: 0x14
 * Zeroes the 3 motion floats at +44, +48, +52.
 */
void phInstStatic::ClearMotionState() { // phInstStatic_15
    *(uint32_t*)((char*)this + 44) = 0;
    *(uint32_t*)((char*)this + 48) = 0;
    *(uint32_t*)((char*)this + 52) = 0;
}

/**
 * phInstStatic::ClearAllMotion @ 0x8216B9B8 | size: 0x20
 * Zeroes 6 fields: +44/+48/+52 (velocity) and +112/+116/+120 (angular).
 */
void phInstStatic::ClearAllMotion() { // B9B8_2h @ 0x8216B9B8
    *(uint32_t*)((char*)this + 44) = 0;
    *(uint32_t*)((char*)this + 48) = 0;
    *(uint32_t*)((char*)this + 52) = 0;
    *(uint32_t*)((char*)this + 112) = 0;
    *(uint32_t*)((char*)this + 116) = 0;
    *(uint32_t*)((char*)this + 120) = 0;
}

// ── COMPUTATION (bitfield extract, arithmetic) ──────────────────────────

/**
 * phInst::ExtractBits6to9 @ 0x821292E8 | size: 0x10
 * Extracts bits 6-9 from field+32, adds 1. Returns the physics layer index.
 */
int phInst::GetPhysicsLayer() {                // 92E8_p42
    return ((this->m_nFlags >> 22) & 0xF) + 1; // rlwinm extract bits 6-9 then +1
}

/**
 * phInst::SubtractU16 @ 0x8212A698 | size: 0x10
 * Returns int16 subtraction of two adjacent fields.
 */
int phInst::GetU16Delta() { // A698_p39
    uint16_t a = *(uint16_t*)((char*)this + 0);
    uint16_t b = *(uint16_t*)((char*)this + 2);
    return (int16_t)(a - b);
}

/**
 * phInst::ComputeOffset @ 0x82129070 | size: 0x18
 * Returns m_nDataIndex * 100 + 268 — byte offset into physics data table.
 */
int phInst::ComputeDataOffset() { // 9070_p42
    int index = (int)this->m_nDataIndex;
    return index * 100 + 268;
}

// ── ATOMIC REF-COUNTING + CRITICAL SECTIONS ─────────────────────────────

/**
 * phInst::AddRef @ 0x82120000 | size: 0x28
 * Atomic increment of reference count at +12 using lwarx/stwcx.
 */
int phInst::AddRef() {                        // phInst_1
    return ++(*(int32_t*)&this->m_nRefCount); // original uses lwarx/stwcx atomic loop
}

/**
 * phInst::Release @ 0x821237B0 | size: 0x40
 * Atomic decrement of reference count. If count reaches 0, calls
 * the destructor callback.
 */
int phInst::Release() { // 37B0_p33
    int newCount = --(*(int32_t*)&this->m_nRefCount);
    if (newCount == 0) {
        typedef void (*DtorFn)(void*);
        DtorFn dtor = (DtorFn)(uintptr_t)this->m_pDestructor;
        if (dtor)
            dtor(this);
    }
    return newCount;
}

// reopen
void phInst::Lock() { // phInst_3
    RtlEnterCriticalSection(&this->m_CriticalSection);
}

/**
 * phInst::Unlock @ 0x82120000 | size: 0x28
 * Leaves critical section on the mutex at this+16.
 */
void phInst::Unlock() { // phInst_5
    RtlLeaveCriticalSection(&this->m_CriticalSection);
}

// ── DELEGATION HELPERS ──────────────────────────────────────────────────

/**
 * phInst::ShiftArgsAndCall @ 0x821292F8 | size: 0x18
 * Shifts argument registers and tail-calls phInst_SetMatrix_Impl.
 */
void phInst::ShiftArgsAndCall(void* a, void* b, void* c) { // 92F8_p42
    phInst_SetMatrix_Impl(this, a, b, c);
}

/**
 * phInst::LoadGlobalAndCall @ 0x8212E2C0 | size: 0xC
 * Loads a global pointer and tail-calls ke_DispatchPhysics.
 */
void phInst::LoadGlobalAndCall() { // E2C0_2h
    ke_DispatchPhysics(g_phGlobalState);
}

/**
 * phInst::InitVtableAndCleanup @ 0x821287F8 | size: 0x10
 * Sets vtable pointer and tail-calls the cleanup utility.
 */
void phInst::InitVtableAndCleanup() { // 87F8
    // Set vtable to phInst base
    *(void**)this = (void*)0x82022D2C;
    phInst_Cleanup(this);
}

// ── INDEXED FLAG SET/CLEAR (matched pair) ───────────────────────────────

/**
 * phInst::SetIndexedFlag @ 0x8216BA10 | size: 0x28
 * Sets flag=1 at indexed position in array and sets field+24=1.
 */
void phInst::SetIndexedFlag(int index) { // BA10_wrh
    uint8_t* array = *(uint8_t**)((char*)this + 0);
    array[index] = 1;
    *(uint8_t*)((char*)this + 24) = 1;
}

/**
 * phInst::ClearIndexedFlag @ 0x8216BA38 | size: 0x28
 * Clears flag=0 at indexed position and clears field+24=0.
 */
void phInst::ClearIndexedFlag(int index) { // BA38_2h
    uint8_t* array = *(uint8_t**)((char*)this + 0);
    array[index] = 0;
    *(uint8_t*)((char*)this + 24) = 0;
}

// ── CONDITIONAL SETTERS ─────────────────────────────────────────────────

/**
 * phInst::ConditionalStore @ 0x82129044 | size: 0x1C
 * If arg1 == 1, stores arg2/arg3 to fields +48/+52.
 */
void phInst::ConditionalStore(int flag, uint32_t val1, uint32_t val2) { // phInst_44
    if (flag == 1) {
        *(uint32_t*)&this->m_pPositionVec = val1; // +0x30
        this->m_pRotationQuat = val2;             // +0x34
    }
}

/**
 * phInst::ZeroFieldRange @ vfn_12_B888_1 | size: 0x3C
 * Loop-zeroes 20 dwords at +204 and at +124.
 */
void phInst::ZeroFieldRange() { // vfn_12_B888_1
    memset((char*)this + 204, 0, 80);
    memset((char*)this + 124, 0, 80);
}

/**
 * phInst::ClearSubStatePtr @ 0x8212AB68 | size: 0x14
 * Dereferences chain this->field_4->field_8, stores 0 to result.
 */
void phInst::ClearSubStatePtr() { // AB68_p39
    void* inner = (void*)(uintptr_t)this->m_pBound;
    if (inner) {
        *(uint32_t*)((char*)inner + 8) = 0;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst — Remaining Small Functions (8 functions, 20-60B each)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * phInst::StoreSizeConstant @ 0x824631A0 | size: 0x14
 * Stores the constant 0x4BA24 (309796) to *outParam and returns 0.
 * This is the serialized size of the phInst data block.
 */
int phInst::StoreSizeConstant(uint32_t* outParam) { // 31A0_p39
    *outParam = 0x4BA24;
    return 0;
}

/**
 * phInst::ForwardToVtableSlot13_At124 @ 0x8248D828 | size: 0x18  [vtable slot 14]
 * Dispatches to vtable slot 13 with (this, r4, r5, 40, this+124).
 * Forwards a matrix operation to the embedded transform at offset +124.
 */
void phInst::DispatchTransformA(void* arg1, void* arg2) { // vfn_14_D828_1
    typedef void (*Fn)(void*, void*, void*, int, void*);
    void** vt = *(void***)this;
    ((Fn)vt[13])(this, arg1, arg2, 40, (char*)this + 124);
}

/**
 * phInst::InitVtables_5910 @ 0x82465910 | size: 0x28
 * Constructor helper — sets three vtable pointers on the object.
 * Primary vtable at +0 = 0x82005918, secondary at +4 = 0x82003DB0.
 */
void phInst::InitTripleVtable() {      // 5910_p39
    this->vtable = (void**)0x82005918; // +0x00
    // +4 first written as 0x820058FC, then overwritten with 0x82003DB0
    this->m_pBound = (uint32_t)(uintptr_t)(void*)0x82003DB0; // +0x04
}

/**
 * phInst::InitWithParam @ 0x82461508 | size: 0x38
 * Constructor that takes a parameter object. Sets vtable pointers,
 * stores 1 at +8, copies param->field_4 to this+12, then sets
 * final vtable pair.
 */
void phInst::InitWithParam(void* param) {                    // 1508_2hr
    *(uint32_t*)&this->m_pDestructor = 1;                    // +0x08
    this->m_nRefCount = *(uint32_t*)((char*)param + 4);      // +0x0C
    this->vtable = (void**)0x8200586C;                       // +0x00
    this->m_pBound = (uint32_t)(uintptr_t)(void*)0x82005850; // +0x04
}

// reopen
int phInst::GetDescriptorStorageSize(uint32_t* outSize) { // C1A0_2hr
    *outSize = phInst_BFB8_2hr(this) + 24;
    return 0;
}

/**
 * phInst::SetPhysicsLayer @ 0x82359310 | size: 0x14
 * Masks the page-aligned portion of field+36 and field+20,
 * tail-calls the graphics resource setup function.
 */
void phInst::SetPhysicsLayer(void* arg) {                // 9310_p42
    uint32_t val36 = this->m_pRotationQuat & 0xFFFFF000; // +0x24
    uint32_t val20 = this->m_pBoundData & 0xFFFFF000;    // +0x14
    grc_SetupResource((void*)(uintptr_t)val36, (void*)(uintptr_t)val20);
}

/**
 * phInst::ConditionalForward @ 0x8256B610 | size: 0x14
 * Conditionally zeroes r5 based on a flag, then tail-calls
 * the message sink broadcast function.
 */
void phInst::ConditionalBroadcast(void* msg, bool includeData) { // B610_p42
    msgMsgSink_Broadcast(this, msg, includeData ? msg : nullptr);
}

/**
 * phInst::ReadMMIOAndStore @ 0x8246AC00 | size: 0x18
 * Reads a 32-bit value from MMIO address 0x7FEA1800, byte-swaps it,
 * and stores to a global at 0x825E7890.
 */
void phInst::ReadMMIOAndStore() { // AC00_2hr
    volatile uint32_t* mmioReg = (volatile uint32_t*)(uintptr_t)0x7FEA1800;
    uint32_t rawValue = *mmioReg;
    // Byte-swap (big-endian MMIO → little-endian)
    uint32_t swapped = __builtin_bswap32(rawValue);
    g_mmioStoredValue = swapped;
}

// =============================================================================
// rage::phInst -- Virtual Function Implementations (8-112B)
// =============================================================================

// External declarations for this batch

// ---------------------------------------------------------------------------
// 1. phInst::SetUserData (vfn_16) @ 0x8248B8C8 | size: 0x8
//    Stores a 32-bit user data value at offset +284.
//    stw r4,284(r3); blr
// ---------------------------------------------------------------------------
void phInst::SetUserData(uint32_t val) { // vfn_16
    this->m_nCollisionGroup = val;
}

// ---------------------------------------------------------------------------
// 2. phInst::GetUserData (vfn_19) @ 0x8248B8D0 | size: 0x8
//    Returns the 32-bit user data value from offset +284.
//    lwz r3,284(r3); blr
// ---------------------------------------------------------------------------
uint32_t phInst::GetUserData() { // vfn_19
    return this->m_nCollisionGroup;
}

// ---------------------------------------------------------------------------
// 3. phInst::SetCollisionGroup (vfn_38) @ 0x8248D808 | size: 0x8
//    Stores the collision group identifier at offset +444.
//    stw r4,444(r3); blr
// ---------------------------------------------------------------------------
void phInst::SetCollisionGroup(uint32_t val) { // vfn_38
    this->m_nCollisionMask = val;
}

// ---------------------------------------------------------------------------
// 4. phInst::GetCollisionGroup (vfn_44) @ 0x8248D810 | size: 0x8
//    Returns the collision group identifier from offset +444.
//    lwz r3,444(r3); blr
// ---------------------------------------------------------------------------
uint32_t phInst::GetCollisionGroup() { // vfn_44
    return this->m_nCollisionMask;
}

// ---------------------------------------------------------------------------
// 5. phInst::SetCollisionMask (vfn_39) @ 0x8248D818 | size: 0x8
//    Stores the collision filter mask at offset +448.
//    stw r4,448(r3); blr
// ---------------------------------------------------------------------------
void phInst::SetCollisionMask(uint32_t val) { // vfn_39
    this->m_nUserData = val;
}

// ---------------------------------------------------------------------------
// 6. phInst::GetCollisionMask (vfn_45) @ 0x8248D820 | size: 0x8
//    Returns the collision filter mask from offset +448.
//    lwz r3,448(r3); blr
// ---------------------------------------------------------------------------
uint32_t phInst::GetCollisionMask() { // vfn_45
    return this->m_nUserData;
}

// ---------------------------------------------------------------------------
// 7. phInst::GetErrorCode (vfn_48) @ 0x8247E2D0 | size: 0xC
//    Returns a constant error/status code 0x80004001 (generic failure).
//    lis r3,-32768; ori r3,r3,16385; blr
// ---------------------------------------------------------------------------
uint32_t phInst::GetErrorCode() { // vfn_48
    return 0x80004001;
}

// ---------------------------------------------------------------------------
// 8. phInst::ZeroFieldRanges (vfn_32) @ 0x8248D758 | size: 0x70
//    Zeros four 80-byte motion state regions at offsets +124, +284, +364,
//    and +204, then clears the collision group (+444) and mask (+448).
//    Each region is 20 dwords (80 bytes), zeroed via bdnz loop.
// ---------------------------------------------------------------------------
void phInst::ZeroFieldRanges() {      // vfn_32
    memset((char*)this + 124, 0, 80); // +0x7C region
    memset((char*)this + 284, 0, 80); // +0x11C = m_nCollisionGroup region
    memset((char*)this + 364, 0, 80); // +0x16C region
    memset((char*)this + 204, 0, 80); // +0xCC region
    this->m_nCollisionMask = 0;       // +0x1BC
    this->m_nUserData = 0;            // +0x1C0
}

// ---------------------------------------------------------------------------
// 9. phInst::CallVfn12ThenInit (vfn_9) @ 0x8248D7C8 | size: 0x40
//    Calls this->vfn_12() (vtable slot 12) then calls statePreInit_vfn_6
//    on this object to perform pre-initialization reset.
// ---------------------------------------------------------------------------
void phInst::CallVfn12ThenInit() { // vfn_9
    this->vfn_12();
    statePreInit_vfn_6(this);
}

// ---------------------------------------------------------------------------
// 10. phInst::AtomicDecrementAndCallback (vfn_23) @ 0x82483FD8 | size: 0x3C
//     Atomically decrements the reference count at offset +368 using
//     lwarx/stwcx. If the callback pointer at +272 is non-null, tail-calls
//     through it with the user data from +284 as the argument.
// ---------------------------------------------------------------------------
void phInst::AtomicDecrementAndCallback() {                                    // vfn_23
    volatile uint32_t* refCount = (volatile uint32_t*)&this->m_fAccelerationY; // +0x170

    // Atomic decrement (lwarx/stwcx loop)
    uint32_t old_val, new_val;
    do {
        old_val = *refCount;
        new_val = old_val - 1;
    } while (!__sync_bool_compare_and_swap(refCount, old_val, new_val));

    // If callback function pointer is set, tail-call it
    void* callbackFn = *(void**)((char*)this + 272); // +0x110, padded region
    if (callbackFn == nullptr)
        return;

    uint32_t userData = this->m_nCollisionGroup; // +0x11C
    typedef void (*CallbackFn)(uint32_t);
    ((CallbackFn)callbackFn)(userData);
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::SetCollisionFlags (vfn_16) @ 0x8248B8C8 | size: 0x8
//
// Stores the collision group/layer flags at offset +284.
// Paired getter: GetCollisionFlags (vfn_19).
// ─────────────────────────────────────────────────────────────────────────────
void phInst::SetCollisionFlags(uint32_t flags) { // vfn_16
    this->m_nCollisionGroup = flags;             // +0x11C
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::GetCollisionFlags (vfn_19) @ 0x8248B8D0 | size: 0x8
//
// Returns the collision group/layer flags from offset +284.
// Paired setter: SetCollisionFlags (vfn_16).
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phInst::GetCollisionFlags() { // vfn_19
    return this->m_nCollisionGroup;    // +0x11C
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::SetContactFilter (vfn_38) @ 0x8248D808 | size: 0x8
//
// Sets the contact filtering mask at offset +444.
// Used to control which collision pairs generate contact callbacks.
// Paired getter: GetContactFilter (vfn_44).
// ─────────────────────────────────────────────────────────────────────────────
void phInst::SetContactFilter(uint32_t filter) { // vfn_38
    this->m_nCollisionMask = filter;             // +0x1BC
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::GetContactFilter (vfn_44) @ 0x8248D810 | size: 0x8
//
// Returns the contact filtering mask from offset +444.
// Paired setter: SetContactFilter (vfn_38).
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phInst::GetContactFilter() { // vfn_44
    return this->m_nCollisionMask;    // +0x1BC
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::SetContactCallback (vfn_39) @ 0x8248D818 | size: 0x8
//
// Sets the contact response callback pointer at offset +448.
// This controls which handler is invoked when contacts are resolved.
// Paired getter: GetContactCallback (vfn_45).
// ─────────────────────────────────────────────────────────────────────────────
void phInst::SetContactCallback(uint32_t callback) { // vfn_39
    this->m_nUserData = callback;                    // +0x1C0
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::GetContactCallback (vfn_45) @ 0x8248D820 | size: 0x8
//
// Returns the contact response callback pointer from offset +448.
// Paired setter: SetContactCallback (vfn_39).
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phInst::GetContactCallback() { // vfn_45
    return this->m_nUserData;           // +0x1C0
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::GetArchetypeData (vfn_71) @ 0x82488480 | size: 0x8
//
// Returns the 64-bit archetype/template data pointer from offset +64.
// The archetype contains shared immutable data (collision bounds, mass
// properties, etc.) referenced by all instances of the same physics object.
// ─────────────────────────────────────────────────────────────────────────────
uint64_t phInst::GetArchetypeData() { // vfn_71
    return this->m_pArchetype;        // +0x40
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::GetSupportedFlags (vfn_48) @ 0x8247E2D0 | size: 0xC
//
// Returns a constant bitmask (0x80004001) indicating which physics features
// this instance type supports. Bit 31 = active, bit 14 = collidable,
// bit 0 = transform-capable.
// ─────────────────────────────────────────────────────────────────────────────
uint32_t phInst::GetSupportedFlags() { // vfn_48
    return 0x80004001;
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::CopyCurrentTransform (vfn_15) @ 0x8248D888 | size: 0x18
//
// Copies the current-frame world transform (40 bytes at offset +204) into
// a caller-supplied buffer via the virtual CopyMatrix helper (vfn_13).
//
// Tail-calls: this->vfn_13(this, r4, r5, 40, this+204)
//   where vfn_13 is a bounded memcpy: memset(dst, 0, size); memcpy(dst, src, min(len, size-1))
// ─────────────────────────────────────────────────────────────────────────────
void phInst::CopyCurrentTransform(void* src, uint32_t srcLen) { // vfn_15
    // Dispatch to vfn_13 with: dest = this+204, size = 40
    typedef void (*CopyMatrixFn)(void*, void*, uint32_t, uint32_t, void*);
    void** vtable = *(void***)this;
    CopyMatrixFn copyMatrix = (CopyMatrixFn)vtable[13];
    copyMatrix(this, src, srcLen, 40, (char*)this + 204);
}

// ─────────────────────────────────────────────────────────────────────────────
// phInst::CopyLastTransform (vfn_34) @ 0x8248D868 | size: 0x18
//
// Copies the previous-frame world transform (40 bytes at offset +284) into
// a caller-supplied buffer via the virtual CopyMatrix helper (vfn_13).
//
// Tail-calls: this->vfn_13(this, r4, r5, 40, this+284)
// ─────────────────────────────────────────────────────────────────────────────
void phInst::CopyLastTransform(void* src, uint32_t srcLen) { // vfn_34
    // Dispatch to vfn_13 with: dest = this+284, size = 40
    typedef void (*CopyMatrixFn)(void*, void*, uint32_t, uint32_t, void*);
    void** vtable = *(void***)this;
    CopyMatrixFn copyMatrix = (CopyMatrixFn)vtable[13];
    copyMatrix(this, src, srcLen, 40, (char*)this + 284);
}

} // namespace rage

/* Vtable constants referenced by the constructor fragments. */
static void* const kPhInst_Vtable5910_main = reinterpret_cast<void*>(0x8204D918u);

/* -32256<<16 + 22808 */
static void* const kPhInst_Vtable5910_b = reinterpret_cast<void*>(0x8204D8FCu);

/* -32256<<16 + 22780 */
static void* const kPhInst_Vtable5910_c = reinterpret_cast<void*>(0x8204BDB0u);

/* -32256<<16 + 15792 */
static void* const kPhInst_Vtable6158 = reinterpret_cast<void*>(0x8204DA60u);

/* -32256<<16 + 23136 */
static const char kPhInst_Release_Tag[] = "phInst::Release";

/* address lbl_821858CC region; scaffold r11,r5 ops point into .rdata */

/**
 * rage::phInst::phInst_D020_w @ 0x8256D020 | size: 0x74
 *
 * Two-stage teardown helper used by a util wrapper that owns a phInst
 * sub-object.  The argument points to a small container whose first two
 * words are <util_object, sub_resource>:
 *
 *   +0x00  util object (passed to util_C788 to release)
 *   +0x04  secondary resource released via _locale_register(3)
 *
 * After both releases the container itself is released via
 * _locale_register(32787).  The constant 0x61828013 is the packed
 * (lis 24970, ori 32787) identifier used throughout xam_* module glue to
 * tag the generic "free container" variant of the dispatcher.
 */
void phInst_D020_w(void** container) {
    if (container == nullptr) {
        return;
    }

    /* Stage 1: release the secondary resource held in slot +4, if any. */
    void* sub = container[1];
    if (sub != nullptr) {
        _locale_register(sub, 0x61820003u); /* r4 = (24970<<16) | 3 */
        container[1] = nullptr;
    }

    /* Stage 2: release the util object held in slot +0. */
    util_C788(container[0]);
    container[0] = nullptr;

    /* Stage 3: release the container itself through the generic dispatcher. */
    _locale_register(container, 0x61828013u); /* r4 = (24970<<16) | 32787 */
}

/**
 * rage::phInst::phInst_5910_p39 @ 0x82465910 | size: 0x28
 *
 * Vtable trampoline that writes three vtable/hook pointers into the head
 * of a ph_vt57D8 wrapper object.  The final store deliberately clobbers
 * the second slot after the first write: the original code sets +4 twice
 * so that the intermediate value is observable to any interrupt that
 * samples the object between the stores (this matters for the
 * initialisation handshake inside the physics init path).
 *
 * Aliases phInst_5938_p39 at runtime (same code body).
 */
void phInst_5910_p39(void* thisPtr) {
    void** obj = static_cast<void**>(thisPtr);
    obj[0] = kPhInst_Vtable5910_main; /* +0x00 */
    obj[1] = kPhInst_Vtable5910_b;    /* +0x04 — first write */
    obj[1] = kPhInst_Vtable5910_c;    /* +0x04 — overwritten with final value */
}

/**
 * rage::phInst::phInst_5980_p39 @ 0x82465980 | size: 0xD4 (shared body with 0x82465938)
 *
 * Compute the packed capacity descriptor for an instance resource array.
 *
 *   inst  :  phInst* (r3)  — uses m_nInstFlags at +1 as a running count
 *   out   :  uint32_t* (r4) — receives ((3*used) << 2) + 28
 *
 * Layout decoded from the scaffold:
 *   - field_0x08 (m_pDestructor) may hold a pointer whose *first byte* is
 *     the "maximum committed" count; if non-null, the current count
 *     (m_nInstFlags @ +1) is clamped against it.
 *   - the packed size is    ((used + 2*used) << 2) + 28
 *     = 12*used + 28  (28 = header, 12 = bytes per slot)
 */
void phInst_Compute5938(rage::phInst* inst, uint32_t* outSize) {
    uint8_t used = inst->m_nInstFlags;                                                                     /* +0x01 */
    const uint8_t* maxPtr = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(inst->m_pDestructor)); /* +0x08 */

    if (maxPtr != nullptr) {
        uint8_t maxCommitted = *maxPtr;
        /* Only clamp if the running count has NOT yet exceeded the max. */
        if (used <= maxCommitted) {
            used = maxCommitted;
        }
    }

    /* packed = (used + 2*used)*4 + 28   →   12*used + 28 */
    uint32_t packed = (static_cast<uint32_t>(used) * 3u) * 4u + 28u;
    *outSize = packed;
}

/* Alias entry points that share the 0x82465938/0x82465980 body. */
void phInst_5938_p39(rage::phInst* inst, uint32_t* outSize) {
    phInst_Compute5938(inst, outSize);
}

/**
 * rage::phInst::phInst_6158_p39 @ 0x82466158 | size: 0x18
 *
 * Trivial constructor for a ph_vt57D8_1 wrapper.  Stores the wrapper's
 * vtable pointer at +0 and delegates the embedded sub-object (at +4)
 * to ph_FC68_h for further initialisation.
 */
void phInst_6158_p39(void* thisPtr) {
    void** obj = static_cast<void**>(thisPtr);
    obj[0] = kPhInst_Vtable6158;            /* +0x00 vtable */
    ph_FC68_h(static_cast<void*>(&obj[1])); /* init sub-object at +0x04 */
}

/**
 * rage::phInst::phInst_9070_p42 @ 0x82469070 | size: 0x18
 *
 * Return the byte offset of an instance-indexed 100-byte record inside a
 * phInstBehavior-owned array.  Reads the index byte from m_fFriction+4
 * (offset +0x44 maps to the m_nDataIndex byte at +0x44 — see hpp) and
 * computes  idx*100 + 268.  The constant 268 = 0x10C is the header size
 * of the owning table.
 */
void phInst_9070_p42(const rage::phInst* inst, uint32_t* outOffset) {
    uint8_t idx = *(reinterpret_cast<const uint8_t*>(inst) + 68); /* m_nDataIndex byte */
    *outOffset = static_cast<uint32_t>(idx) * 100u + 268u;
}

/**
 * rage::phInst::phInst_92E8_p42 @ 0x823592E8 | size: 0x10
 *
 * Return (physicsLayer + 1), where physicsLayer is a 4-bit field packed
 * inside phInst::m_nFlags at +0x20.  The rlwinm 26,28,31 extracts bits
 * that map to the low 4 bits of the flags word after a 26-bit rotate.
 */
uint32_t phInst_92E8_p42(const rage::phInst* inst) {
    /*
     * PPC: rlwinm r11, r11, 26, 28, 31
     *      → (m_nFlags >> 6) & 0xF
     * Python check: (0xDEADBEEF >> 6) & 0xF == 0xB → matches bit-range.
     */
    uint32_t layer = (inst->m_nFlags >> 6) & 0xFu;
    return layer + 1u;
}

/**
 * rage::phInst::phInst_92F8_p42 @ 0x823592F8 | size: 0x18
 *
 * Thin shim that forwards to phInst_8F10_p42 with r4 forced to 0 and all
 * other arguments shifted down one register (the zero in r4 selects the
 * "no lookup table" variant inside phInst_8F10_p42).
 */
void phInst_92F8_p42(void* r3, void* r5, void* r6, void* r7, void* r8) {
    phInst_8F10_p42(r3, /*r4=*/0u, r5, r6, r7, r8);
}

/**
 * rage::phInst::phInst_9310_p42 @ 0x82359310 | size: 0x14
 *
 * Mask-and-forward helper: clears the low 12 bits of two phInst pointers
 * (m_pBoundData @ +0x14 and m_pBoundResource @ +0x24) so they become
 * page-aligned (4 KiB pages), then tail-calls the GRC-layer routine.
 */
void phInst_9310_p42(const rage::phInst* inst) {
    uint32_t alignedResource = inst->m_pBoundResource & 0xFFFFF000u; /* +0x24 */
    uint32_t alignedBoundData = inst->m_pBoundData & 0xFFFFF000u;    /* +0x14 */
    grc_2CC8(const_cast<rage::phInst*>(inst), alignedBoundData, alignedResource);
}

/**
 * rage::phInst::phInst_0800_2h @ 0x82460800 | size: 0x4C
 *
 * Release-with-tag wrapper.  The PPC prologue reshuffles three arguments
 * because the call site uses the Rockstar ABI-extension for "released
 * by tag" which threads both the caller's object (r5) and a user tag
 * (r6) through two helper stages:
 *
 *   1. phInst_AC00_2hr(inst)            — safe teardown of inst
 *   2. phInst_AB00(inst, userTag, kPhInst_Release_Tag)
 *                                       — logs and releases with the
 *                                         fixed tag string
 */
void phInst_0800_2h(void* /*r3 unused*/, void* /*r4 unused*/, rage::phInst* inst, void* userTag) {
    phInst_AC00_2hr(inst);
    phInst_AB00(inst, userTag, kPhInst_Release_Tag);
}

/**
 * rage::phInst::phInst_1488_sp @ 0x82461488 | size: 0x10
 *
 * Size-query virtual helper.  Writes the literal object size (20 bytes)
 * into the caller-supplied out-parameter and returns 0 (success).  The
 * "_sp" suffix in the recomp name marks it as a small-pool allocator
 * hook (size-query slot); 20 bytes matches the minimum phInst footprint
 * for an externally-owned instance.
 */
int phInst_1488_sp(void* /*unused*/, uint32_t* outSize) {
    *outSize = 20u;
    return 0;
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// phSimulator::FindWeakestInst @ 0x822C3800 | size: 0x1E8
//
// Breakable-component weighting pass.  For each of `count` instances in
// the phInst list (r5), accumulates a per-component force vector in a
// 128×16-byte scratch array on the stack, then dispatches vtable slot 34
// (byte +136) on the "weakest" one.  The recomp header string is
//   "phSimulator::FindWeakestInst(): Maximum number of breakable
//    components %d exceeded: %d"
// at 0x82059710 (warn when a bound-composite exposes > 128 children).
//
// Signature reconstructed from recomp arg map:
//   r3 = this (unused in body, lr-save slot only)
//   r4 = breakableInstArray base            (iterated at r5)
//   r5 = instPtrArray base                  (array of phInst*)
//   r6 = count of instances
//   r7 = out: best score (float, init to 0.0f constant at -32253,-12024)
//   r8 = unused (padding)
//   r9 = out: paired-inst-ptr-swap slot
//   r10 = out: paired-inst-ptr-swap slot B
//
// Returns: pointer to the weakest phInst (or 0 when count==0 or no inst
// survives the vtable-slot-34 "isWeakable" filter).
// ─────────────────────────────────────────────────────────────────────────────
phInst* phSimulator::FindWeakestInst(uint32_t* breakableArray, phInst** instArray, int32_t instCount, float* outScore,
                                     uint32_t /*unused_r8*/, uint32_t* outSwapA, uint32_t* outSwapB) {
    // Seed the running "best score" with the rdata fallback constant at
    // lbl_822059710 - 12024 (the recomp pulls a negative fp constant used
    // as "-infinity" for score comparisons).
    extern const float g_phSimulatorInitialWeakestScore;
    *outScore = g_phSimulatorInitialWeakestScore;

    phInst* weakest = nullptr;
    if (instCount <= 0) {
        return weakest;
    }

    // Per-component force accumulator: 128 slots × 16 bytes.
    alignas(16) uint8_t forceAccum[128 * 16];

    uint32_t* brkBase = (uint32_t*)((uint8_t*)breakableArray + 16);

    for (int32_t i = 0; i < instCount; ++i) {
        phInst* inst = instArray[i];
        int32_t numComponents = 0;

        // Zero the scratch accumulator (matches vxor + stvx loop).
        memset(forceAccum, 0, sizeof(forceAccum));

        // Peek at the bound at +4 → vtable+12 → type byte +4.  If it is
        // a composite (type 9), call phBoundComposite::GetChildCount
        // and clamp the result to [0,128] with a log-spam at >128.
        uint32_t boundPtr = *(uint32_t*)((uint8_t*)inst + 4);
        if (boundPtr != 0) {
            void** boundVt = *(void***)(uintptr_t)boundPtr;
            uint8_t boundType = *(uint8_t*)((uint8_t*)boundVt + 4);
            if (boundType == 9) {
                extern uint32_t phBoundComposite_E750(void* bound);
                numComponents = (int32_t)phBoundComposite_E750((void*)(uintptr_t)boundPtr);
                if (numComponents > 128) {
                    // rdata @ 0x82059710 format string — logs the overflow.
                    // The original calls a no-op formatter (nop_8240E6D0)
                    // so we just clamp and continue.
                    numComponents = 128;
                }
            }
        }

        // Walk the breakable-record array (176 bytes per record, starting
        // at offset +16 on the array base), matching either field +0 or
        // field +152 against the inst pointer, and accumulate the 16-byte
        // vector at record+84 into the forceAccum[index] slot.
        uint32_t* rec = brkBase;
        int32_t recCount = (int32_t)*(uint32_t*)breakableArray;
        for (int32_t j = 0; j < recCount; ++j) {
            uint32_t matchA = rec[0];
            int32_t compIdx = (int32_t)rec[148 / 4];
            if ((uint32_t)(uintptr_t)inst == matchA && compIdx >= 0 && compIdx < numComponents) {
                float* src = (float*)((uint8_t*)rec + 84);
                float* dst = (float*)(forceAccum + (compIdx * 16));
                dst[0] += src[0];
                dst[1] += src[1];
                dst[2] += src[2];
                dst[3] += src[3];
            } else {
                uint32_t matchB = *(uint32_t*)((uint8_t*)rec + 152);
                int32_t compIdxB = (int32_t)*(int32_t*)((uint8_t*)rec + 4);
                if ((uint32_t)(uintptr_t)inst == matchB && compIdxB >= 0 && compIdxB < numComponents) {
                    float* src = (float*)((uint8_t*)rec + 84);
                    float* dst = (float*)(forceAccum + (compIdxB * 16));
                    dst[0] += src[0];
                    dst[1] += src[1];
                    dst[2] += src[2];
                    dst[3] += src[3];
                }
            }
            rec = (uint32_t*)((uint8_t*)rec + 176);
        }

        // Dispatch vtable slot 34 (byte +136) — "weighted-break-score":
        //   bool IsWeakable(float* outScore, void* accumBase)
        void** instVt = *(void***)inst;
        typedef uint32_t (*IsWeakableFn)(phInst*, float*, void*);
        IsWeakableFn isWeakable = (IsWeakableFn)instVt[34];

        float localScore = 0.0f;
        uint32_t accepted = isWeakable(inst, &localScore, forceAccum);
        if ((accepted & 0xFF) != 0 && localScore > *outScore) {
            *outScore = localScore;

            // Swap the two pair-output slots: the recomp does
            //   tmp      = *outSwapB
            //   *outSwapB = *outSwapA (via r27 load)
            //   *outSwapA = tmp
            uint32_t a = *outSwapA;
            uint32_t b = *outSwapB;
            *outSwapB = a;
            *outSwapA = b;

            weakest = inst;
        }
    }

    return weakest;
}

} // namespace rage

// ─────────────────────────────────────────────────────────────────────────────
// phInst_A3A0_p33 @ 0x8246A3A0 | size: 0x84
//   Drains the intrusive list by unlinking every returned node and resetting
//   each removed link to a self-loop.
// ─────────────────────────────────────────────────────────────────────────────
void phInst_A3A0_p33(void* inst) {
    auto* instBytes = static_cast<uint8_t*>(inst);
    const uint32_t storageBase = *reinterpret_cast<const uint32_t*>(instBytes + 8);

    uint32_t nodeOffset = atSingleton_0100_p39(inst, 0, 1);
    while (nodeOffset != 0) {
        const uint32_t nodeAddress = storageBase + nodeOffset;
        auto* node = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(nodeAddress));

        const uint32_t nextAddress = node[0];
        if (nextAddress != nodeAddress) {
            const uint32_t previousAddress = node[1];
            auto* next = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(nextAddress));
            auto* previous = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(previousAddress));
            next[1] = previousAddress;
            previous[0] = nextAddress;
            node[1] = nodeAddress;
            node[0] = nodeAddress;
        }

        nodeOffset = atSingleton_0100_p39(inst, 0, 1);
    }
}

extern "C" {
uint32_t phInst_BFB8_2hr(void* obj) {
    if (!obj)
        return 0;

    // Load descriptor pointer at offset +0
    uint32_t* objPtr = static_cast<uint32_t*>(obj);
    void* descriptor = reinterpret_cast<void*>(static_cast<uintptr_t>(*objPtr));
    if (!descriptor)
        return 0;

    uint8_t* desc = static_cast<uint8_t*>(descriptor);
    uint8_t numEntries = desc[0];
    if (numEntries == 0)
        return 0;

    // Entry array starts at desc + 4 (pointer dereference)
    uint8_t* entryArray = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(desc + 4)));

    // Find maximum (depth + 1) across all entries
    // Each entry is 12 bytes; depth is at offset +0 (uint8_t)
    uint32_t maxDepthPlusOne = 0;
    for (uint8_t i = 0; i < numEntries; i++) {
        uint8_t depth = entryArray[i * 12];
        uint32_t depthPlusOne = static_cast<uint32_t>(depth) + 1;
        if (depthPlusOne > maxDepthPlusOne)
            maxDepthPlusOne = depthPlusOne;
    }

    // Return maxDepthPlusOne * 8 (rlwinm r3,r9,3,0,28)
    return maxDepthPlusOne * 8;
}

void phInst_SetMatrix_Impl(void* inst, void* matrix, void* param3, void* param4) {
    (void)inst;
    (void)matrix;
    (void)param3;
    (void)param4;
}

void phInst_Cleanup(void* inst) {
    (void)inst;
}
}
