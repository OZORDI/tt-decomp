/**
 * rage_par.cpp — pongSaveFileObject: runtime parser slots and their registration
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

extern "C" std::uint32_t* g_sda_base;  // defined in src/globals.c

using namespace rage_par_internal;

namespace {

template <typename T>
T& GlobalRef(std::uintptr_t address) {
    return *reinterpret_cast<T*>(address);
}

struct SlotHeader {
    std::uint32_t m_state;
    std::uint8_t m_hasPendingRead;
    std::uint8_t m_hasPendingWrite;
    std::uint8_t m_pad06[2];
    std::byte m_runtimeStruct[16];
    std::uint32_t m_bufferPtr;
    std::uint8_t m_pad1C[2];
    std::uint16_t m_recordLimit;
};
static_assert(offsetof(SlotHeader, m_runtimeStruct) == 0x8, "slot runtime offset mismatch");
static_assert(offsetof(SlotHeader, m_bufferPtr) == 0x18, "slot buffer offset mismatch");
static_assert(offsetof(SlotHeader, m_recordLimit) == 0x1E, "slot record limit offset mismatch");

constexpr std::uint32_t kPongSaveFilePrimaryVtable = 0x8203CB18;
constexpr std::uint32_t kPongSaveFileSecondaryVtable = 0x8203CB30;
constexpr std::uint32_t kParRTStructureVtable = 0x82065AE0;

constexpr std::size_t kSlotRuntimeOffset = 0x8;
constexpr std::uint32_t kSlotBufferSize = 0x200;
constexpr std::uint16_t kSlotRecordLimit = 128;

constexpr std::uint32_t kRegistryTypeId = 16;
constexpr std::uintptr_t kRegistryCounterAddr = 0x825F3864;
constexpr std::uintptr_t kRegistryTargetArrayAddr = 0x825F3868;
constexpr std::uintptr_t kRegistryTypeArrayAddr = 0x825F3968;
constexpr std::uintptr_t kRegistryLimitArrayAddr = 0x825F3A68;

constexpr std::uintptr_t kPrimaryLabelAddr = 0x8203CA94;
constexpr std::uintptr_t kSecondaryLabelAddr = 0x8203CAAC;
constexpr std::uint32_t kUtf8CodePage = 65001;
constexpr int kUtf8LabelSize = 129;

/** A callback with its bound object: the invoker calls `function` on it. */
struct Delegate {
    std::uint32_t m_function;  // +0x00
    std::uint32_t m_unk04;     // +0x04 — left uninitialised by the original
    std::uint32_t m_object;    // +0x08
    std::uint32_t m_invoker;   // +0x0C
};

/** Object built by atSingleton_CAD0_g; field meanings are not known. */
struct ParRuntimeStruct {
    std::uint32_t m_vtable;     // +0x00
    std::uint32_t m_unk04;      // +0x04
    std::uint32_t m_unk08;      // +0x08
    std::uint32_t m_unk0C;      // +0x0C — not set
    std::uint32_t m_unk10;      // +0x10
    std::uint16_t m_unk14;      // +0x14
    std::uint16_t m_unk16;      // +0x16
    std::uint32_t m_unk18;      // +0x18
    Delegate m_delegates[10];   // +0x1C
};
static_assert(sizeof(ParRuntimeStruct) == 0xBC, "ParRuntimeStruct size mismatch");

} // namespace

/**
 * atSingleton_CAD0_g @ 0x8234CAD0 | size: 0x1C8
 *
 * Base constructor of the parser object in each slot: clears it and installs
 * default callbacks. The caller then replaces the vtable. Returns `self`.
 */
extern "C" void* atSingleton_CAD0_g(void* self) {
    constexpr std::uint32_t FIRST_TWO_CALLBACK = 0x8210CAF8;
    constexpr std::uint32_t EMPTY_CALLBACK = 0x8240E6D0;  // nop_8240E6D0
    constexpr std::uint32_t INVOKERS[10] = {
        0x821E7BC0, 0x8217F120, 0x8217F120, 0x821E7BC0, 0x821E7BC0,
        0x8217F120, 0x8217F120, 0x8217F120, 0x822C4CF0, 0x822C4CF0,
    };

    auto* object = static_cast<ParRuntimeStruct*>(self);
    object->m_vtable = 0x82065A9C;
    object->m_unk04 = 0;
    object->m_unk08 = 0;
    object->m_unk10 = 0;
    object->m_unk14 = 0;
    object->m_unk16 = 0;
    object->m_unk18 = 0;
    for (int i = 0; i < 10; ++i) {
        Delegate& delegate = object->m_delegates[i];
        delegate.m_function = i < 2 ? FIRST_TWO_CALLBACK : EMPTY_CALLBACK;
        delegate.m_object = 0;
        delegate.m_invoker = INVOKERS[i];
    }
    return self;
}

namespace rage {

/**
 * pongSaveFileObject::pongSaveFileObject() @ 0x821C5090 | size: 0x180
 *
 * Initializes five runtime par slots, registers this object with the global
 * save/profile registry tables, and materializes two UTF-16 labels.
 */
pongSaveFileObject::pongSaveFileObject() {
    m_primaryVtable = kPongSaveFilePrimaryVtable;
    m_secondaryVtable = kPongSaveFileSecondaryVtable;
    m_payloadPtr = 0;
    m_payloadCount = 0;
    m_payloadFlags = 0;
    m_slotRegistrationToken = 0;
    m_runtimeHandle = 0;
    m_runtimeEnabled = 0;

    std::byte* slotBase = m_slotStorage.data();

    for (std::size_t slotIndex = 0; slotIndex < kSlotCount; ++slotIndex) {
        auto* slotHeader = reinterpret_cast<SlotHeader*>(slotBase);
        void* runtimeStruct = atSingleton_CAD0_g(slotBase + kSlotRuntimeOffset);
        *static_cast<std::uint32_t*>(runtimeStruct) = kParRTStructureVtable;

        slotHeader->m_bufferPtr = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(rage_Alloc(kSlotBufferSize)));
        slotHeader->m_recordLimit = kSlotRecordLimit;
        slotHeader->m_state = 0;
        slotHeader->m_hasPendingRead = 0;
        slotHeader->m_hasPendingWrite = 0;

        slotBase += kSlotStride;
    }

    auto& registryCounter = GlobalRef<std::uint32_t>(kRegistryCounterAddr);
    const std::uint32_t registryIndex = registryCounter++;

    auto* registryTargets = reinterpret_cast<std::uint32_t*>(kRegistryTargetArrayAddr);
    auto* registryTypes = reinterpret_cast<std::uint32_t*>(kRegistryTypeArrayAddr);
    auto* registryLimits = reinterpret_cast<std::uint8_t*>(kRegistryLimitArrayAddr);

    registryLimits[registryIndex] = static_cast<std::uint8_t>(kSlotRecordLimit);
    registryTargets[registryIndex] = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&m_secondaryVtable)
    );
    registryTypes[registryIndex] = kRegistryTypeId;

    std::array<char, kUtf8LabelSize> utf8Label{};
    rage_atStringCopy(
        reinterpret_cast<const char*>(kPrimaryLabelAddr),
        utf8Label.data(),
        static_cast<int>(utf8Label.size())
    );
    MultiByteToWideChar(
        kUtf8CodePage,
        0,
        utf8Label.data(),
        -1,
        m_primaryPathUtf16.data(),
        static_cast<int>(m_primaryPathUtf16.size())
    );

    rage_atStringCopy(
        reinterpret_cast<const char*>(kSecondaryLabelAddr),
        utf8Label.data(),
        static_cast<int>(utf8Label.size())
    );
    MultiByteToWideChar(
        kUtf8CodePage,
        0,
        utf8Label.data(),
        -1,
        m_secondaryPathUtf16.data(),
        static_cast<int>(m_secondaryPathUtf16.size())
    );
}

} // namespace rage
