/**
 * rl_session_finder.hpp — finds sessions on Xbox Live
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/rl_notifier.hpp"
#include "rage/network/rl_schema.hpp"
#include "xam/session.h"

namespace rage {

class rlGamer;

/** A session that a search has found, size 0x180. The name is ours. */
struct rlSessionDetail {
    static constexpr int kNameSize = 16;

    rlSessionDetail() { Clear(); }   // @ 0x82424E88
    /** The name and the attributes stay. Inlined in the original. */
    void Clear() {
        m_publicSlots = m_filledPublicSlots = 0;
        m_privateSlots = m_filledPrivateSlots = 0;
        m_info = {};
    }
    /** @ 0x82424F38 */
    void Set(int32_t publicSlots, int32_t filledPublicSlots, int32_t privateSlots, int32_t filledPrivateSlots,
             const char* name, const rlSessionInfo& info, const rlSchema& attributes);

    int32_t m_publicSlots;          // +0x00
    int32_t m_filledPublicSlots;    // +0x04
    int32_t m_privateSlots;         // +0x08
    int32_t m_filledPrivateSlots;   // +0x0C
    char m_name[kNameSize];         // +0x10  of the host; not initialised
    rlSessionInfo m_info;           // +0x20
    rlSchema m_attributes;          // +0x80
};

/**
 * rage::rlSessionFinder, size 0x10370. Has no vtable of its own. The destructor of its list of handlers is 0x82425AF8
 * with the body 0x82425A98, that of the base class of the list 0x82425B58.
 */
class rlSessionFinder {
public:
    enum NotifyCode : int32_t { kStatusChanged = 0 };   // the value is named as in the readers; there is no argument
    using Notifier = rlNotifier<rlSessionFinder, void>;

    enum State : int32_t { kIdle = 0, kPending = 1, kDone = 2, kFailed = 3 };

    rlSessionFinder() { Reset(); }
    ~rlSessionFinder();   // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    State GetState() const { return m_state; }
    bool IsPending() const { return m_state == kPending; }   // @ 0x8239A8B8

    /** Forgets the results of the last search. @ 0x82425020 */
    void Reset();
    /**
     * Starts a search with the fields of `schema` that have a value. False if that is not possible.
     * `procedure` is the number of a query of the game's title settings. @ 0x824250E0
     */
    bool Find(const rlGamer& gamer, int32_t userCount, const rlSchema& schema, uint32_t procedure,
              int32_t maxResults);
    void Cancel();                                           // @ 0x82425648
    void Update();                                           // @ 0x824256C0

    int GetResultCount() const {                             // @ 0x824253E0
        return IsPending() ? 0 : static_cast<int>(m_pResults->dwSearchResults);
    }
    /** False if there is no such session, or if it lacks the name of its host. @ 0x82425418 */
    bool GetResult(int index, rlSessionDetail& detail) const;

private:
    static constexpr int kMaxValues = 25;
    static constexpr uint32_t kResultBufferSize = 0x10000;

    /** Tells the handlers about a change. @ 0x824257C0 */
    void SetState(State state);
    bool HasResult(int index) const { return index >= 0 && index < GetResultCount(); }   // inlined
    /** Copies all values of a session into a schema. @ 0x82425850 */
    bool GetAttributes(int index, rlSchema* attributes) const;
    bool FindProperty(int index, uint32_t id, XUSER_PROPERTY* property) const;           // @ 0x824259B8

    Notifier m_notifier;                              // +0x00000
    State m_state = kIdle;                            // +0x0001C
    int32_t m_maxResults = 0;                         // +0x00020
    XUSER_PROPERTY m_properties[kMaxValues];          // +0x00028
    XUSER_CONTEXT m_contexts[kMaxValues];             // +0x00280
    void* m_pEvent = nullptr;                         // +0x00348
    XOVERLAPPED m_overlapped;                         // +0x0034C  not initialised
    XSESSION_SEARCHRESULT_HEADER* m_pResults;         // +0x00368  in m_resultBuffer
    alignas(4) uint8_t m_resultBuffer[kResultBufferSize];   // +0x0036C
};

} // namespace rage
