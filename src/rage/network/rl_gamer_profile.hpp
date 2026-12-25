/**
 * rl_gamer_profile.hpp — reads and writes what a gamer has set in his console
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_gamer_settings.hpp"
#include "rage/network/rl_notifier.hpp"
#include "xam/content.h"

namespace rage {

class rlGamer;

/**
 * rage::rlGamerProfileReader, 0x48 bytes. The vtable 0x8207953C is that of its list of handlers, whose destructor
 * is 0x82426168 with the body 0x82426108,
 * that of the base class of the list 0x824261C8.
 */
class rlGamerProfileReader {
public:
    enum Status : int32_t { kIdle = 0, kPending = 1, kSucceeded = 2, kFailed = 3 };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlGamerProfileReader, NotifyCode, void>;

    rlGamerProfileReader() = default;                   // inlined in the original
    ~rlGamerProfileReader();                            // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }   // @ 0x82425FF8

    /** Waits for a read that goes on, and forgets it. @ 0x82425C78 */
    void Reset();
    /** Starts to read the settings of `gamer` for `requestor`, a gamer of this console. @ 0x82425D18 */
    bool Read(const rlGamer* requestor, const rlGamer* gamer, GamerSettings* settings);
    /** Notices the end of a read. @ 0x82426018 */
    void Update();

private:
    void SetStatus(Status status);

    Notifier m_notifier;                                // +0x00
    const rlGamer* m_pRequestor = nullptr;              // +0x1C
    const rlGamer* m_pGamer = nullptr;                  // +0x20
    Status m_status = kIdle;                            // +0x24
    void* m_hEvent = nullptr;                           // +0x28
    XOVERLAPPED m_overlapped;                           // +0x2C  only set when a read starts
};

/**
 * rage::rlGamerProfileWriter, 0x114 bytes. The vtable 0x82079330 is that of its list of handlers, whose destructor
 * is 0x82424A80 with the body 0x82424A20,
 * that of the base class of the list 0x82424AE0.
 */
class rlGamerProfileWriter {
public:
    enum Status : int32_t { kIdle = 0, kPending = 1, kSucceeded = 2, kFailed = 3 };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlGamerProfileWriter, NotifyCode, void>;

    rlGamerProfileWriter() = default;                   // inlined in the original
    ~rlGamerProfileWriter();                            // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }   // @ 0x82424910

    /** Waits for a write that goes on, and forgets it. @ 0x82424600 */
    void Reset();
    /** Starts to write the settings that are marked as changed. @ 0x82424698 */
    bool Write(const rlGamer* gamer, const GamerSettings* settings);
    /** Notices the end of a write. @ 0x82424930 */
    void Update();

private:
    void SetStatus(Status status);

    Notifier m_notifier;                                // +0x00
    const rlGamer* m_pGamer = nullptr;                  // +0x1C
    Status m_status = kIdle;                            // +0x20
    void* m_hEvent = nullptr;                           // +0x24
    // The other members are only set when a write starts.
    XOVERLAPPED m_overlapped;                           // +0x28
    GamerSettings::Value m_values[GamerSettings::kCount];   // +0x44
    uint32_t m_reservedAfterValues[2];                  // +0x10C  never used, purpose unknown
};

} // namespace rage
