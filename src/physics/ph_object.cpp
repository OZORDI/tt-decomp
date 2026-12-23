/**
 * ph_object.cpp — phObject and the phObject_* helpers.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names come from the symbol map; the code is a stream reader and the
 * decoder context behind it, not physics (see ph_object.hpp). The helpers below
 * the class work on that decoder context, whose layout is only partly known, so
 * they address it by offset.
 */

#include "ph_field_access.hpp"
#include "ph_physics.hpp"
#include "game/misc/cal_object.hpp"

#include <string.h>

extern "C" {
extern "C" void* XMemAlloc(uint32_t size, uint32_t allocationTag);      // rage allocate @ 0x820C01B8 (was rage_01B8)
extern "C" void XMemFree(void* memory, uint32_t allocationTag); // rage free @ 0x820C02D0 (was _locale_register)
}

extern void rage_4CD0(void* object);                                                  // @ 0x82484CD0
extern void phObject_8BC0_w(void* streamContext);                                     // @ 0x82488BC0
extern int32_t phObject_2588_w(void* entry);                                          // @ 0x82492588
extern void phObject_3E10_w(void* object);                                            // @ 0x82493E10
extern int32_t rage_A518(void** outContext, void* readerObject, void* workBuffer);    // @ 0x8248A518

namespace {

const uint32_t kReaderAllocationTag = 0x208C801D;
const uint32_t kDecoderAllocationTag = 0x208C8000;
const uint32_t kReadWindowSize = 0x10000;
const uint32_t kWorkBufferSize = 2040;
const int kMaxResourceEntries = 127;

const int32_t kErrorPending = static_cast<int32_t>(0x8000000A);
const int32_t kErrorUnexpected = static_cast<int32_t>(0x8000FFFF);
const int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);
const int32_t kErrorInvalidArgument = static_cast<int32_t>(0x80070057);
const int32_t kErrorEmptySlot = static_cast<int32_t>(0x80500016);
const int32_t kErrorNoStream = static_cast<int32_t>(0x805000A8);
const int32_t kErrorUnknownFormat = static_cast<int32_t>(0x805000B8);
const int32_t kInvalidParameter = 4;

typedef void (*ObjectMethod)(void*);
typedef int32_t (*StatusMethod)(void*);

void AddReference(void* object) {
    VirtualSlot<ObjectMethod>(object, 1)(object);
}

void ReleaseReference(void* object) {
    VirtualSlot<ObjectMethod>(object, 2)(object);
}

/** The part at +0x38 and the base of the part at +0x7C. */
void DestroyPart38(void* part) {
    static_cast<CCalPart38*>(part)->CCalPart38::~CCalPart38();
}

/** @ 0x824832E8 (was ph_ctor_32E8) | size: 0x10. Destructor of the part at +0x7C. */
void DestroyPart7C(void* part) {
    FieldAt<uint32_t>(part, 0) = 0x82008308;
    DestroyPart38(part);
}

/** @ 0x82483348 (was set_3348) | size: 0x8 */
void SetPart7CValue(void* part, float value) {
    FieldAt<float>(part, 0x48) = value;
}

void LockObject(void* object) {
    VirtualSlot<ObjectMethod>(object, 3)(object);
}

void UnlockObject(void* object) {
    VirtualSlot<ObjectMethod>(object, 5)(object);
}

} // namespace

int32_t phObject_ClearDirtyState(void* streamContext);
int32_t phObject_1F70(void* memory);
int32_t phObject_ClearStridedEntry(void* table, int32_t index);
int32_t phObject_UnregisterResource(void* unused, uint32_t kind, uint32_t* slot);
void* phObject_CreateStreamContext(void* readerObject);
int32_t phObject_DestroyStreamContext(uint32_t* contextSlot);
void phObject_DestructorThunk(void* object);

// =============================================================================
// phObject
// =============================================================================

/**
 * phObject::ScalarDestructor @ 0x82485250 | size: 0x84  [vtable slot 0]
 *
 * Shuts the reader down, destroys the embedded objects and frees the memory
 * when bit 0 of `flags` is set.
 */
phObject* phObject::ScalarDestructor(uint32_t flags) {
    vtable = reinterpret_cast<void**>(static_cast<uintptr_t>(0x82008918));
    Shutdown();
    phObject_DestructorThunk(SubObject(this, 0xC8));
    DestroyPart7C(SubObject(this, 0x7C));
    DestroyPart38(SubObject(this, 0x38));
    FieldAt<uint32_t>(this, 0x0C) = 0;    // ~CCalObject @ 0x824885C8
    if (flags & 1) {
        XMemFree(this, kReaderAllocationTag);
    }
    return this;
}

/**
 * phObject::Initialize @ 0x824847A8 | size: 0xE8  [vtable slot 11]
 *
 * Shuts down, allocates the read window, stores the options and attaches the
 * input and output that were supplied. Any failure shuts the object down again.
 */
int32_t phObject::Initialize(const InitParams* params) {
    typedef int32_t (*AttachMethod)(void*, void*);

    int32_t result = VirtualSlot<StatusMethod>(this, 15)(this);
    if (result >= 0) {
        m_pReadBuffer = static_cast<uint8_t*>(XMemAlloc(kReadWindowSize, kReaderAllocationTag));
        if (m_pReadBuffer == nullptr) {
            result = kErrorOutOfMemory;
        } else {
            m_bLockInput = params->m_bLockInput;
            m_unk74 = params->m_unk0C;
            m_unk78 = params->m_unk10;

            if (params->m_pInput != nullptr) {
                result = VirtualSlot<AttachMethod>(this, 17)(this, params->m_pInput);
            }
            if (result >= 0 && params->m_pOutput != nullptr) {
                result = VirtualSlot<AttachMethod>(this, 18)(this, params->m_pOutput);
            }
        }
    }

    if (result < 0) {
        VirtualSlot<StatusMethod>(this, 15)(this);
    }
    return result;
}

static int32_t CallInitialize(phObject* object, void* input, void* output) {
    typedef int32_t (*InitializeMethod)(void*, const phObject::InitParams*);
    phObject::InitParams params = {input, output, 0, 0, 0};
    return VirtualSlot<InitializeMethod>(object, 11)(object, &params);
}

/** phObject::InitializeWith @ 0x824857B8 | size: 0x50  [vtable slot 12] */
int32_t phObject::InitializeWith(void* input, void* output) {
    return CallInitialize(this, input, output);
}

/** phObject::InitializeWithInput @ 0x82485768 | size: 0x4C  [vtable slot 13] */
int32_t phObject::InitializeWithInput(void* input) {
    return CallInitialize(this, input, nullptr);
}

/** phObject::InitializeEmpty @ 0x82485720 | size: 0x44  [vtable slot 14] */
int32_t phObject::InitializeEmpty() {
    return CallInitialize(this, nullptr, nullptr);
}

/**
 * phObject::Shutdown @ 0x82484890 | size: 0x88  [vtable slot 15]
 *
 * Frees the read window, releases the input and output, and resets the state.
 */
int32_t phObject::Shutdown() {
    if (m_pReadBuffer != nullptr) {
        XMemFree(m_pReadBuffer, kReaderAllocationTag);
        m_pReadBuffer = nullptr;
    }
    VirtualSlot<ObjectMethod>(this, 19)(this);
    VirtualSlot<ObjectMethod>(this, 20)(this);
    VirtualSlot<ObjectMethod>(this, 32)(this);
    return 0;
}

/**
 * phObject::ReopenInput @ 0x82485978 | size: 0x70  [vtable slot 16]
 *
 * Calls slot 14 of the input with 1 and, if that succeeds, attaches the same
 * input again.
 */
int32_t phObject::ReopenInput() {
    if (m_pInput == nullptr) {
        return 0;
    }

    typedef int32_t (*PrepareMethod)(void*, int32_t);
    const int32_t result = VirtualSlot<PrepareMethod>(m_pInput, 14)(m_pInput, 1);
    if (result < 0) {
        return result;
    }

    typedef int32_t (*AttachMethod)(void*, void*);
    return VirtualSlot<AttachMethod>(this, 17)(this, m_pInput);
}

/**
 * phObject::SetInput @ 0x82485118 | size: 0xAC  [vtable slot 17]
 *
 * Replaces the input and creates a decoder context for it. The original also
 * has an exception handler that turns a fault in the context creation into
 * 0x80004005; it is not reproduced here.
 */
int32_t phObject::SetInput(void* input) {
    AddReference(input);
    VirtualSlot<ObjectMethod>(this, 19)(this);
    m_pInput = input;

    m_pStreamContext = phObject_CreateStreamContext(this);
    if (m_pStreamContext == nullptr) {
        return kErrorUnexpected;
    }

    typedef int32_t (*StartFunction)(void*);
    return reinterpret_cast<StartFunction>(rage_4CD0)(this);
}

/**
 * phObject::SetOutput @ 0x82484918 | size: 0x64  [vtable slot 18]
 */
int32_t phObject::SetOutput(void* output) {
    AddReference(output);
    VirtualSlot<ObjectMethod>(this, 20)(this);
    m_pOutput = output;
    return 0;
}

/**
 * phObject::ReleaseInput @ 0x82484988 | size: 0x94  [vtable slot 19]
 *
 * Destroys the decoder context and releases the input. The original guards the
 * context destruction with an exception handler, which is not reproduced here.
 */
int32_t phObject::ReleaseInput() {
    if (m_pStreamContext != nullptr) {
        phObject_DestroyStreamContext(&FieldAt<uint32_t>(this, 0x1F4));
        m_pStreamContext = nullptr;
    }
    if (m_pInput != nullptr) {
        ReleaseReference(m_pInput);
        m_pInput = nullptr;
    }
    return 0;
}

/**
 * phObject::ReleaseOutput @ 0x82485D98 | size: 0x50  [vtable slot 20]
 */
int32_t phObject::ReleaseOutput() {
    if (m_pOutput != nullptr) {
        ReleaseReference(m_pOutput);
        m_pOutput = nullptr;
    }
    return 0;
}

/**
 * phInstStatic_88F8_fw @ 0x824888F8 | size: 0x54
 *
 * Base class part of ResetState: clears the shared fields and calls slot 15 of
 * the object embedded at +0x7C.
 */
void phInstStatic_88F8_fw(void* object) {
    static_cast<rage::phInstStatic*>(object)->ClearAllMotion();

    void* embedded = SubObject(object, 0x7C);
    VirtualSlot<ObjectMethod>(embedded, 15)(embedded);

    FieldAt<uint32_t>(object, 0x1EC) = 0;
    FieldAt<uint32_t>(object, 0x1E8) = 1;
    FieldAt<uint32_t>(object, 0x1F0) = 0;
}

/**
 * phObject::ResetState @ 0x82484758 | size: 0x50  [vtable slot 32]
 */
void phObject::ResetState() {
    phInstStatic_88F8_fw(this);
    m_pStreamContext = nullptr;
    m_pReadBuffer = nullptr;
    m_unk1F8 = 1;
    m_windowOffset = 0;
    m_windowSize = 0;
    m_unk20C = 0;
    m_unk210 = 1;
}

/**
 * phObject_4F28_p46 @ 0x82484F28 | size: 0x1D4
 *
 * Makes `size` bytes at input position `offset` available. The window is
 * refilled from the input when the range is not already inside it. Returns the
 * number of bytes available, at most `size`, and their address in `outData`;
 * returns 0 for requests larger than the window or when the input fails.
 */
uint32_t phObject_4F28_p46(phObject* reader, uint64_t offset, uint32_t size, uint32_t* outData) {
    *outData = 0;
    if (size > kReadWindowSize) {
        return 0;
    }

    const bool insideWindow = offset >= reader->m_windowOffset &&
                              offset + size <= reader->m_windowOffset + reader->m_windowSize;
    if (!insideWindow) {
        typedef int32_t (*PrepareMethod)(void*, int32_t);
        typedef int32_t (*SeekMethod)(void*, uint32_t);
        typedef int32_t (*ReadMethod)(void*, void*, uint32_t, uint32_t*);

        if (reader->m_bLockInput) {
            LockObject(reader->m_pInput);
        }

        // Slot 13 takes the position; only its low 32 bits are passed here. The
        // original leaves the full 64-bit value in the register.
        uint32_t bytesRead = 0;
        const bool succeeded =
            VirtualSlot<PrepareMethod>(reader->m_pInput, 14)(reader->m_pInput, 1) >= 0 &&
            VirtualSlot<SeekMethod>(reader->m_pInput, 13)(reader->m_pInput, static_cast<uint32_t>(offset)) >= 0 &&
            VirtualSlot<ReadMethod>(reader->m_pInput, 15)(reader->m_pInput, reader->m_pReadBuffer, kReadWindowSize,
                                                          &bytesRead) >= 0;

        if (reader->m_bLockInput) {
            UnlockObject(reader->m_pInput);
        }
        if (!succeeded) {
            return 0;
        }

        reader->m_windowOffset = offset;
        reader->m_windowSize = bytesRead;
    }

    const uint64_t remaining = reader->m_windowSize - offset + reader->m_windowOffset;
    const uint32_t available = size < remaining ? size : static_cast<uint32_t>(remaining);
    *outData = AddressOf(reader->m_pReadBuffer) + static_cast<uint32_t>(offset - reader->m_windowOffset);
    return available;
}

/**
 * phObject_5100_p46 @ 0x82485100 | size: 0x8
 *
 * Read callback given to the decoder; the reader arrives as the last argument.
 */
uint32_t phObject_5100_p46(void* /*unused*/, uint64_t offset, uint32_t size, uint32_t* outData, phObject* reader) {
    return phObject_4F28_p46(reader, offset, size, outData);
}

/** phObject_GetField120 @ 0x82485108 | size: 0x8  [vtable slot 29] — reads +0x78 */
uint32_t phObject_GetField120(const phObject* object) {
    return object->m_unk78;
}

/** phObject_33 @ 0x82488A08 | size: 0x14 — stores +0x1E8 and +0x1EC */
int32_t phObject_33(phObject* object, uint32_t valueA, uint32_t valueB) {
    object->m_unk1E8 = valueA;
    object->m_unk1EC = valueB;
    return 0;
}

/**
 * phObject_34 @ 0x82488A20 | size: 0x28
 *
 * Passes the value to the object embedded at +0x7C.
 */
int32_t phObject_34(void* object, float value) {
    SetPart7CValue(SubObject(object, 0x7C), value);
    return 0;
}

/**
 * phObject_DestructorThunk @ 0x8248B878 | size: 0x10
 *
 * Destructor body of the class with vtable 0x82009168.
 */
void phObject_DestructorThunk(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82009168;
    FieldAt<uint32_t>(object, 0x0C) = 0;    // ~CCalObject @ 0x824885C8
}

// Stores the address of the object embedded at `embeddedOffset` and asks another
// embedded object (slot 13) whether data is available.
static int32_t ReportEmbedded(void* object, uint32_t* outObject, int32_t embeddedOffset, int32_t statusOffset) {
    void* statusObject = SubObject(object, statusOffset);
    *outObject = AddressOf(SubObject(object, embeddedOffset));
    return VirtualSlot<StatusMethod>(statusObject, 13)(statusObject) != 0 ? 0 : kErrorPending;
}

/** phObject_23 @ 0x82488950 | size: 0x58  [vtable slot 23] */
int32_t phObject_23(void* object, uint32_t* outObject) {
    return ReportEmbedded(object, outObject, 0x7C, 0x7C);
}

/** phObject_25 @ 0x8248B9D8 | size: 0x58  [vtable slot 25] */
int32_t phObject_25(void* object, uint32_t* outObject) {
    return ReportEmbedded(object, outObject, 0x38, 0x38);
}

/** phObject_SetupOutputStream @ 0x824889A8 | size: 0x60  [vtable slot 27] */
int32_t phObject_SetupOutputStream(void* object, uint32_t* outObject) {
    return ReportEmbedded(object, outObject, 0xC8, 0x7C);
}

// =============================================================================
// Decoder context
// =============================================================================

/**
 * phObject_AllocateWorkBuffer @ 0x82491980 | size: 0x70
 *
 * Allocates the zero-filled decoder context.
 */
int32_t phObject_AllocateWorkBuffer(void** outBuffer) {
    void* buffer = XMemAlloc(kWorkBufferSize, kDecoderAllocationTag);
    if (buffer == nullptr) {
        return kErrorOutOfMemory;
    }
    memset(buffer, 0, kWorkBufferSize);
    *outBuffer = buffer;
    return 0;
}

/** phObject_1F70 @ 0x82491F70 | size: 0x34 — frees decoder memory; null is allowed */
int32_t phObject_1F70(void* memory) {
    if (memory != nullptr) {
        XMemFree(memory, kDecoderAllocationTag);
    }
    return 0;
}

/**
 * phObject_CreateStreamContext @ 0x8248AD78 | size: 0x80
 *
 * Allocates a work buffer and opens a stream context in it. Returns null, with
 * the buffer freed, when either step fails.
 */
void* phObject_CreateStreamContext(void* readerObject) {
    void* workBuffer = nullptr;
    void* streamContext = nullptr;
    if (phObject_AllocateWorkBuffer(&workBuffer) < 0 ||
        rage_A518(&streamContext, readerObject, workBuffer) < 0) {
        phObject_1F70(workBuffer);
        return nullptr;
    }
    return streamContext;
}

/**
 * phObject_DestroyStreamContext @ 0x82489A48 | size: 0x9C
 *
 * Tears down the stream context in `contextSlot`, frees its work buffer and
 * clears the slot. Returns 4 when there is no context.
 */
int32_t phObject_DestroyStreamContext(uint32_t* contextSlot) {
    if (contextSlot == nullptr || *contextSlot == 0) {
        return kInvalidParameter;
    }

    void* streamContext = PointerAt(contextSlot, 0);
    uint32_t attachedObject = FieldAt<uint32_t>(streamContext, 0x224);
    phObject_ClearDirtyState(PointerAt(streamContext, 0x260));

    void* workBuffer = PointerAt(streamContext, 0x260);
    phObject_8BC0_w(streamContext);
    if (attachedObject != 0) {
        phObject_3E10_w(reinterpret_cast<void*>(static_cast<uintptr_t>(attachedObject)));
        phObject_UnregisterResource(workBuffer, 8, &attachedObject);
    }

    *contextSlot = 0;
    phObject_1F70(workBuffer);
    return 0;
}

/** phObject_ClearDirtyState @ 0x82491E18 | size: 0x18 — clears +0x5F4 and +0x5F8 */
int32_t phObject_ClearDirtyState(void* workBuffer) {
    FieldAt<uint8_t>(workBuffer, 0x5F4) = 0;
    FieldAt<uint32_t>(workBuffer, 0x5F8) = 0;
    return 0;
}

/**
 * phObject_UnregisterResource @ 0x82491F28 | size: 0x44
 *
 * Frees the memory in `slot` and clears it. The first two arguments are unused.
 */
int32_t phObject_UnregisterResource(void* /*unused*/, uint32_t /*kind*/, uint32_t* slot) {
    XMemFree(PointerAt(slot, 0), kDecoderAllocationTag);
    *slot = 0;
    return 0;
}

/**
 * phObject_ReleaseStreamSlot @ 0x824922C0 | size: 0x80
 *
 * Notifies the callback at +0x208, if any, and frees the pointer in one of the
 * leading slots. Slot numbers are 8 bits wide.
 */
void phObject_ReleaseStreamSlot(void* object, uint32_t slotIndex) {
    uint32_t* slot = &FieldAt<uint32_t>(object, (slotIndex & 0xFF) * 4);

    typedef void (*SlotCallback)(void*, uint32_t, uint32_t, uint32_t);
    if (SlotCallback callback = reinterpret_cast<SlotCallback>(PointerAt(object, 0x208))) {
        callback(object, *slot, slotIndex, FieldAt<uint32_t>(object, 0x20C));
    }

    if (phObject_UnregisterResource(PointerAt(object, 0x1FC), 2, slot) >= 0) {
        *slot = 0;
    }
}

/**
 * phObject_GetArrayElement @ 0x82492340 | size: 0x28
 *
 * Reads one of the slots above; an empty one is reported as an error.
 */
int32_t phObject_GetArrayElement(const uint32_t* slots, uint32_t slotIndex, uint32_t* outValue) {
    const uint32_t value = slots[slotIndex & 0xFF];
    *outValue = value;
    return value != 0 ? 0 : kErrorEmptySlot;
}

/**
 * phObject_ClearStridedEntry @ 0x82491AD0 | size: 0x48
 *
 * Clears a 12-byte entry of a table with 127 entries.
 */
int32_t phObject_ClearStridedEntry(void* table, int32_t index) {
    if (table == nullptr) {
        return 0;
    }
    if (index >= kMaxResourceEntries) {
        return kErrorInvalidArgument;
    }
    memset(SubObject(table, index * 12), 0, 12);
    return 0;
}

/**
 * phObject_ValidateAndClearEntry @ 0x8248A4D0 | size: 0x44
 *
 * Clears the table entry that belongs to `item` when it has one.
 */
int32_t phObject_ValidateAndClearEntry(void* object, const void* item, uint32_t /*unused*/, const void* context) {
    if (object == nullptr || item == nullptr || context == nullptr) {
        return kErrorInvalidArgument;
    }
    if (FieldAt<uint32_t>(item, 0x38) == 0) {
        return 0;
    }
    return phObject_ClearStridedEntry(PointerAt(context, 0x260), FieldAt<int32_t>(item, 0x3C));
}

/**
 * phObject_ValidateAndForward @ 0x8248A4A0 | size: 0x2C
 *
 * Destroys the entry `item` points to.
 */
int32_t phObject_ValidateAndForward(void* object, const void* item, uint32_t /*unused*/, const void* context) {
    if (object == nullptr || item == nullptr || context == nullptr) {
        return kErrorInvalidArgument;
    }
    return phObject_2588_w(PointerAt(item, 0));
}

/**
 * phObject_28C8_wrh @ 0x824928C8 | size: 0x20
 *
 * Clears the three results and calls the function at +0xC of the stream's
 * interface.
 */
int32_t phObject_28C8_wrh(const void* stream, uint32_t a, uint32_t b, uint32_t* outA, uint32_t* outB,
                          uint64_t* outC) {
    *outA = 0;
    *outB = 0;
    *outC = 0;

    typedef int32_t (*ReadFunction)(void*, uint32_t, uint32_t, uint32_t*, uint32_t*, uint64_t*);
    void* streamInterface = PointerAt(stream, 4);
    return reinterpret_cast<ReadFunction>(PointerAt(streamInterface, 0xC))(streamInterface, a, b, outA, outB, outC);
}

/**
 * phObject_FlushOutputStream @ 0x82489450 | size: 0x70
 *
 * Reads from the stream at +0x218 and forgets the stream once the first result
 * is zero.
 */
int32_t phObject_FlushOutputStream(void* object, uint32_t a, uint32_t b, uint32_t* outA, uint32_t* outB,
                                   uint64_t* outC) {
    const void* stream = PointerAt(object, 0x218);
    if (stream == nullptr) {
        return kErrorNoStream;
    }

    const int32_t result = phObject_28C8_wrh(stream, a, b, outA, outB, outC);
    if (result >= 0 && *outA == 0) {
        FieldAt<uint32_t>(object, 0x218) = 0;
    }
    return result;
}

/**
 * phObject_GetResourceInfo @ 0x824899B0 | size: 0x94
 *
 * Copies part of the descriptor at +4 to a 24-byte structure. Returns 4 when an
 * argument is null or the word at +0x210 is zero.
 */
int32_t phObject_GetResourceInfo(const void* object, void* outInfo) {
    if (object == nullptr || outInfo == nullptr || FieldAt<uint32_t>(object, 0x210) == 0) {
        return kInvalidParameter;
    }

    memset(outInfo, 0, 24);
    const void* descriptor = PointerAt(object, 4);
    FieldAt<uint32_t>(outInfo, 0x0C) = FieldAt<uint32_t>(descriptor, 0x1C);
    FieldAt<uint32_t>(outInfo, 0x00) = FieldAt<uint32_t>(descriptor, 0x10);
    FieldAt<uint32_t>(outInfo, 0x04) = FieldAt<uint32_t>(descriptor, 0x14);
    FieldAt<uint32_t>(outInfo, 0x08) = FieldAt<uint32_t>(descriptor, 0x18);
    FieldAt<uint8_t>(outInfo, 0x10) = static_cast<uint8_t>(FieldAt<uint32_t>(descriptor, 0x44));
    FieldAt<uint32_t>(outInfo, 0x14) = FieldAt<uint32_t>(descriptor, 0x08);
    return 0;
}

/**
 * phObject_GetFormatDescription @ 0x8248A090 | size: 0xA8
 *
 * Fills a 36-byte description from the format block at +8. The word at +4
 * selects between two block layouts.
 */
int32_t phObject_GetFormatDescription(const void* object, uint32_t param, void* outDescription) {
    memset(outDescription, 0, 36);

    const uint32_t formatType = FieldAt<uint32_t>(object, 4);
    FieldAt<uint32_t>(outDescription, 0x18) = AddressOf(object);
    FieldAt<uint32_t>(outDescription, 0x1C) = param;
    FieldAt<uint32_t>(outDescription, 0x20) = 1;
    FieldAt<uint32_t>(outDescription, 0x00) = formatType;

    const void* format = PointerAt(object, 8);
    switch (formatType) {
    case 1:
        FieldAt<uint32_t>(outDescription, 0x08) = FieldAt<uint32_t>(format, 4);
        FieldAt<uint8_t>(outDescription, 0x0C) = static_cast<uint8_t>(FieldAt<uint16_t>(format, 0xE));
        FieldAt<uint32_t>(outDescription, 0x04) = 3;
        return 0;
    case 2:
        FieldAt<uint32_t>(outDescription, 0x08) = 0;
        FieldAt<uint32_t>(outDescription, 0x0C) = FieldAt<uint32_t>(format, 8);
        FieldAt<uint32_t>(outDescription, 0x10) = FieldAt<uint32_t>(format, 0xC);
        FieldAt<uint32_t>(outDescription, 0x04) = 7;
        return 0;
    default:
        return kErrorUnknownFormat;
    }
}
