/**
 * xact_notifications.cpp — XACT: what the game wants to be told
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. PostNotification looks through the
 * requests that are kept here.
 */

#include <cstring>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode            = 0x82003DC8;
constexpr uint32_t kVtableNotificationRequest = 0x8200460C;

constexpr uint32_t kMemTagNotificationRequest = 0x2084801F;

constexpr Result kNoNotificationCallback = static_cast<Result>(0x8AC70004);

/** Whether a cue has this number, or the description means all cues of the bank. */
bool IsCueOfBank(const NotificationDescription& description) {
    return description.m_cueIndex == kInvalidIndex ||
           description.m_cueIndex <
               GuestPtr<SoundBank>{description.m_pSoundBank}->GetCueCount();
}

}  // namespace

static_assert(sizeof(NotificationDescription) == 0x14 && sizeof(NotificationRequest) == 0x24,
              "NotificationRequest is overlaid on guest memory");

/** NotificationRequest::Construct @ 0x82451B58 | size: 0x3C */
NotificationRequest* NotificationRequest::Construct(const NotificationDescription* description) {
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    m_link.m_vtable = kVtableNotificationRequest;
    std::memcpy(&m_description, description, sizeof(m_description));
    return this;
}

/** DeleteNotificationRequest @ 0x82451B08 | size: 0x50 */
NotificationRequest* DeleteNotificationRequest(NotificationRequest* request, uint32_t flags) {
    request->m_link.m_vtable = kVtableListNode;
    if ((flags & 1) != 0) {
        XMemFree(request, kMemTagNotificationRequest);
    }
    return request;
}

/**
 * Engine::IsValidDescription @ 0x82451988 | size: 0x180
 * Every type of notification can name only certain objects: a sound bank with or without one of its cues, a single cue,
 * or a wave bank.
 */
bool Engine::IsValidDescription(const NotificationDescription* description) {
    switch (description->m_type) {
        case kNotifyCuePrepared:
        case kNotifyCuePlay:
        case kNotifyCueStop:
        case kNotifyCueDestroyed:
        case kNotifyMarker:
        case kNotifyLocalVariableChanged:
            if (description->m_pWaveBank != 0) {
                return false;
            }
            if (description->m_pSoundBank != 0) {
                return description->m_pCue == 0 && IsCueOfBank(*description);
            }
            // It is too late to ask for the preparation of a cue that is prepared.
            return description->m_pCue == 0 || description->m_type != kNotifyCuePrepared ||
                   (GuestPtr<Cue>{description->m_pCue}->StateBits() & (kCueCreated | kCuePreparing)) != 0;
        case kNotifyWavePlay:
        case kNotifyWaveStop:
            if (description->m_pWaveBank != 0) {
                return description->m_pSoundBank == 0 && description->m_pCue == 0;
            }
            return description->m_pSoundBank == 0 || (description->m_pCue == 0 && IsCueOfBank(*description));
        case kNotifySoundBankDestroyed:
        case kNotifyWaveBankDestroyed:
        case kNotifyGlobalVariableChanged:
        case 10:
        case 11:
        case kNotifyWaveBankPrepared:
            return true;
        default:
            return false;
    }
}

/** Engine::RegisterNotification @ 0x824494A0 | size: 0x108 */
Result Engine::RegisterNotification(const NotificationDescription* description) {
    EngineLock lock(this);
    const Result callbackCheck = CheckNotCallback();
    if (callbackCheck < 0) {
        return callbackCheck;
    }
    if (m_pNotificationCallback == 0) {
        return kNoNotificationCallback;
    }
    if (!IsValidDescription(description)) {
        return kInvalidArg;
    }
    void* memory = XMemAlloc(sizeof(NotificationRequest), kMemTagNotificationRequest);
    NotificationRequest* request =
        memory != nullptr ? static_cast<NotificationRequest*>(memory)->Construct(description) : nullptr;
    if (request == nullptr) {
        return kOutOfMemory;
    }
    request->m_link.InsertBefore(&m_notifications);
    return kOk;
}

/**
 * Engine::UnregisterNotification @ 0x824495A8 | size: 0x100
 * Ends all requests with this description, or all there are without one.
 */
Result Engine::UnregisterNotification(const NotificationDescription* description) {
    EngineLock lock(this);
    const Result callbackCheck = CheckNotCallback();
    if (callbackCheck < 0) {
        return callbackCheck;
    }
    if (m_pNotificationCallback == 0) {
        return kNoNotificationCallback;
    }
    ListNode* next = nullptr;
    for (ListNode* link = m_notifications.m_pNext; link != &m_notifications; link = next) {
        next = link->m_pNext;
        const auto* request = reinterpret_cast<const NotificationRequest*>(link);
        if (description == nullptr ||
            std::memcmp(&request->m_description, description, sizeof(NotificationDescription)) == 0) {
            link->Unlink();
            CallSlot(link, 0, 1u);
        }
    }
    return callbackCheck;
}

}  // namespace xact
