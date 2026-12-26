/**
 * rl_session_finder.cpp — finds sessions on Xbox Live
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_session_finder.hpp"

#include <cstring>

#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_session_internal.hpp"
#include "xam/xapi.h"

namespace rage {

namespace {

/** Copies a text of ASCII characters. The size is always 16 in the original. @ 0x82425BA8 | size: 0xD0 */
void CopyWideText(char* text, const uint16_t* wideText, int size) {
    int length = 0;
    for (; length < size - 1 && wideText[length] != 0; ++length) {
        text[length] = static_cast<char>(wideText[length]);
    }
    text[length] = '\0';
}

/** The type of a value is part of its number. */
uint8_t GetValueType(uint32_t id) { return static_cast<uint8_t>(id >> 28); }

} // namespace

// ── rlSessionDetail ─────────────────────────────────────────────────────────

/** rlSessionDetail::Set @ 0x82424F38 | size: 0xE8 */
void rlSessionDetail::Set(int32_t publicSlots, int32_t filledPublicSlots, int32_t privateSlots,
                          int32_t filledPrivateSlots, const char* name, const rlSessionInfo& info,
                          const rlSchema& attributes) {
    m_publicSlots = publicSlots;
    m_filledPublicSlots = filledPublicSlots;
    m_privateSlots = privateSlots;
    m_filledPrivateSlots = filledPrivateSlots;
    int length = 0;
    for (; length < kNameSize - 1 && name[length] != '\0'; ++length) {
        m_name[length] = name[length];
    }
    m_name[length] = '\0';
    m_info = info;
    m_attributes = attributes;
}

// ── rlSessionFinder ─────────────────────────────────────────────────────────

rlSessionFinder::~rlSessionFinder() {
    Reset();
    if (m_pEvent != nullptr) {
        sysIpcHandle_Close(m_pEvent);
    }
}

/** rlSessionFinder::SetState @ 0x824257C0 | size: 0x90 */
void rlSessionFinder::SetState(State state) {
    if (state == m_state) {
        return;
    }
    m_state = state;
    if (state == kDone) {
        rage_DebugLog("Found:%d matching sessions", GetResultCount());
    }
    m_notifier.Notify(this, kStatusChanged, nullptr);   // @ 0x82373368
}

/** rlSessionFinder::Reset @ 0x82425020 | size: 0xC0 */
void rlSessionFinder::Reset() {
    if (IsPending()) {
        rage_DebugLog("Reset() called while find is pending");
        Cancel();
    }
    std::memset(m_properties, 0, sizeof(m_properties));
    std::memset(m_contexts, 0, sizeof(m_contexts));
    std::memset(m_resultBuffer, 0, sizeof(m_resultBuffer));
    m_pResults = reinterpret_cast<XSESSION_SEARCHRESULT_HEADER*>(m_resultBuffer);
    m_maxResults = 0;
    SetState(kIdle);
}

/** rlSessionFinder::Find @ 0x824250E0 | size: 0x300 */
bool rlSessionFinder::Find(const rlGamer& gamer, int32_t userCount, const rlSchema& schema, uint32_t procedure,
                           int32_t maxResults) {
    rage_DebugLog("Finding sessions...");
    if (IsPending()) {
        rage_DebugLog("Attempt to find sessions while another find is pending");
        SetState(kFailed);
        return false;
    }
    Reset();

    // Asks for the size of the results, but uses its own.
    const auto user = static_cast<uint32_t>(gamer.GetLocalIndex());
    uint32_t size = 0;
    XSessionSearchEx(procedure, user, static_cast<uint32_t>(maxResults), 0, 0, 0, nullptr, nullptr, &size,
                     nullptr, nullptr);

    PrepareOverlapped(m_overlapped, m_pEvent);

    int propertyCount = 0;
    int contextCount = 0;
    for (int i = 0; i < rlSchema::CountFields(&schema); ++i) {
        if (schema.IsNil(i)) {
            continue;
        }
        const rlSchema::Field* const field = schema.GetField(i);
        if (field != nullptr && field->m_type != rlSchema::kContext) {
            schema.GetProperty(i, &m_properties[propertyCount]);
            ++propertyCount;
        } else {
            if (field != nullptr) {
                XUSER_CONTEXT& context = m_contexts[contextCount];
                context.dwContextId = field->m_id;
                std::memcpy(&context.dwValue, field->m_value, sizeof(context.dwValue));
            }
            ++contextCount;
        }
    }

    size = kResultBufferSize;
    const uint32_t result = XSessionSearchEx(procedure, user, static_cast<uint32_t>(maxResults),
                                             static_cast<uint32_t>(userCount), static_cast<uint16_t>(propertyCount),
                                             static_cast<uint16_t>(contextCount), m_properties, m_contexts, &size,
                                             m_pResults, &m_overlapped);
    if (result != 0 && result != kErrorIoPending && result != kErrorIoIncomplete) {
        rage_DebugLog("Error:%d calling XSessionSearch()", result);
        SetState(kFailed);
        return false;
    }
    m_maxResults = maxResults;
    SetState(result == 0 ? kDone : kPending);
    return true;
}

/** rlSessionFinder::Cancel @ 0x82425648 | size: 0x78 */
void rlSessionFinder::Cancel() {
    if (IsPending()) {
        XCancelOverlapped(&m_overlapped);
        SetState(kIdle);
    }
}

/** rlSessionFinder::Update @ 0x824256C0 | size: 0x100 */
void rlSessionFinder::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t transferred;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &transferred, 0);
    if (result == 0) {
        SetState(kDone);
    } else if (!CheckSessionStarted("XGetOverlappedResult()", result, &m_overlapped)) {
        SetState(kFailed);
    }
}

/** rlSessionFinder::GetResult @ 0x82425418 | size: 0x230 */
bool rlSessionFinder::GetResult(int index, rlSessionDetail& detail) const {
    constexpr uint32_t kHostName = 0x40008109;   // X_PROPERTY_GAMER_HOSTNAME
    if (!HasResult(index)) {
        return false;
    }
    detail.Clear();

    const XSESSION_SEARCHRESULT& result = m_pResults->pResults[index];
    rlSessionInfo info;
    info.m_session = result.info;
    info.m_hostAddress.m_address = result.info.hostAddress;

    char name[rlSessionDetail::kNameSize] = "";
    XUSER_PROPERTY property;
    if (!FindProperty(index, kHostName, &property)) {
        return false;
    }
    CopyWideText(name, property.value.data.string.pwszData, rlSessionDetail::kNameSize);

    rlSchema attributes;
    attributes.Clear();
    if (!GetAttributes(index, &attributes)) {
        return false;
    }
    detail.Set(static_cast<int32_t>(result.dwOpenPublicSlots + result.dwFilledPublicSlots),
               static_cast<int32_t>(result.dwFilledPublicSlots),
               static_cast<int32_t>(result.dwOpenPrivateSlots + result.dwFilledPrivateSlots),
               static_cast<int32_t>(result.dwFilledPrivateSlots), name, info, attributes);
    return true;
}

/** rlSessionFinder::GetAttributes @ 0x82425850 | size: 0x168 */
bool rlSessionFinder::GetAttributes(int index, rlSchema* attributes) const {
    if (attributes != nullptr) {
        attributes->SetAllNil();
    }
    if (!HasResult(index)) {
        return false;
    }
    const XSESSION_SEARCHRESULT& result = m_pResults->pResults[index];
    for (int i = 0; i < static_cast<int>(result.cProperties); ++i) {
        const XUSER_PROPERTY property = result.pProperties[i];
        const uint8_t type = GetValueType(property.dwPropertyId);
        const int field = attributes->AddField(property.dwPropertyId, type);
        if (field >= 0) {
            attributes->SetValue(field, &property.value.data, rlSchema::GetTypeSize(type));
        }
    }
    for (int i = 0; i < static_cast<int>(result.cContexts); ++i) {
        const XUSER_CONTEXT& context = result.pContexts[i];
        const int field = attributes->AddField(context.dwContextId, GetValueType(context.dwContextId));
        if (field >= 0) {
            attributes->SetValue(field, &context.dwValue, sizeof(context.dwValue));
        }
    }
    return true;
}

/**
 * rlSessionFinder::FindProperty @ 0x824259B8 | size: 0xE0
 * The original compares with the id of the host name in any case, the only one that is asked for.
 */
bool rlSessionFinder::FindProperty(int index, uint32_t id, XUSER_PROPERTY* property) const {
    if (!HasResult(index)) {
        return false;
    }
    const XSESSION_SEARCHRESULT& result = m_pResults->pResults[index];
    for (int i = 0; i < static_cast<int>(result.cProperties); ++i) {
        if (result.pProperties[i].dwPropertyId == id) {
            *property = result.pProperties[i];
            return true;
        }
    }
    return false;
}

} // namespace rage
