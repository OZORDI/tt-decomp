/**
 * rl_gamer_profile.cpp — reads and writes what a gamer has set in his console
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_gamer_profile.hpp"

#include <cstring>

#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_session_internal.hpp"

namespace rage {

// ── rlGamerProfileReader ────────────────────────────────────────────────────

rlGamerProfileReader::~rlGamerProfileReader() {
    Reset();
    if (m_hEvent != nullptr) {
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlGamerProfileReader::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

/** rlGamerProfileReader::Reset @ 0x82425C78 | size: 0x9C */
void rlGamerProfileReader::Reset() {
    if (IsPending()) {
        rage_DebugLog("Reset() called while read is pending");
        WaitForPendingCall(m_hEvent);
    }
    m_pGamer = nullptr;
    m_pRequestor = nullptr;
    SetStatus(kIdle);
}

/**
 * rlGamerProfileReader::Read @ 0x82425D18 | size: 0x2E0
 * The system is asked for the size of the results first, which has to be what we expect.
 */
bool rlGamerProfileReader::Read(const rlGamer* requestor, const rlGamer* gamer, GamerSettings* settings) {
    constexpr uint32_t kResultSize = sizeof(GamerSettings::Result);   // 0xD0

    // Expanded twice in the original.
    const auto read = [&](uint32_t* size, void* results, XOVERLAPPED* overlapped) {
        if (gamer->IsLocal()) {
            return XUserReadProfileSettings(0, static_cast<uint32_t>(gamer->GetLocalIndex()), GamerSettings::kCount,
                                            g_gamerSettingIds, size, results, overlapped);
        }
        const uint64_t xuid = gamer->GetId().m_id;
        return XUserReadProfileSettingsByXuid(0, static_cast<uint32_t>(requestor->GetLocalIndex()), 1, &xuid,
                                              GamerSettings::kCount, g_gamerSettingIds, size, results, overlapped);
    };

    if (IsPending()) {
        rage_DebugLog("Attempt to read profile while another read is pending");
    } else {
        Reset();
        std::memset(&settings->m_result, 0, sizeof(settings->m_result));
        settings->m_changed = 0;

        const int index = gamer->GetLocalIndex();
        if (static_cast<uint32_t>(requestor->GetLocalIndex()) >= rlGamer::kMaxLocalGamers) {
            rage_DebugLog("Invalid user index:%d for requestor", requestor->GetLocalIndex());
        } else if (gamer->IsLocal() && (index < 0 || index >= rlGamer::kMaxLocalGamers)) {
            rage_DebugLog("Invalid user index:%d for gamer", index);
        } else {
            PrepareOverlapped(m_overlapped, m_hEvent);
            uint32_t size = 0;
            uint32_t result = read(&size, nullptr, nullptr);
            if (size != kResultSize) {
                rage_DebugLog("Error:%d computing profile buffer size - expected:%d, got:%d\n", result, kResultSize,
                              size);
            } else {
                result = read(&size, &settings->m_result, &m_overlapped);
                if (result == 0 || IsPendingResult(result)) {
                    m_pRequestor = requestor;
                    m_pGamer = gamer;
                    SetStatus(result == 0 ? kSucceeded : kPending);
                    return true;
                }
                LogSessionError("XUserReadProfileSettings()", result, &m_overlapped);
            }
        }
    }
    Reset();
    SetStatus(kFailed);
    return false;
}

/** rlGamerProfileReader::Update @ 0x82426018 | size: 0xF0 */
void rlGamerProfileReader::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t unused;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &unused, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result != 0) {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
    }
    SetStatus(result == 0 ? kSucceeded : kFailed);
    m_pRequestor = nullptr;
    m_pGamer = nullptr;
}

// ── rlGamerProfileWriter ────────────────────────────────────────────────────

rlGamerProfileWriter::~rlGamerProfileWriter() {
    Reset();
    if (m_hEvent != nullptr) {
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlGamerProfileWriter::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

/** rlGamerProfileWriter::Reset @ 0x82424600 | size: 0x98 */
void rlGamerProfileWriter::Reset() {
    if (IsPending()) {
        rage_DebugLog("Reset() called while write is pending");
        WaitForPendingCall(m_hEvent);
    }
    m_pGamer = nullptr;
    SetStatus(kIdle);
}

/** rlGamerProfileWriter::Write @ 0x82424698 | size: 0x274 */
bool rlGamerProfileWriter::Write(const rlGamer* gamer, const GamerSettings* settings) {
    constexpr auto kSourceTitle = static_cast<GamerSettings::Value::Source>(2);   // XSOURCE_TITLE

    if (IsPending()) {
        rage_DebugLog("Attempt to write profile while another write is pending");
    } else {
        Reset();
        const uint32_t user = static_cast<uint32_t>(gamer->GetLocalIndex());
        if (user >= rlGamer::kMaxLocalGamers) {
            rage_DebugLog("Invalid user index:%d for gamer", user);
        } else {
            PrepareOverlapped(m_overlapped, m_hEvent);
            int count = 0;
            for (int i = 0; i < GamerSettings::kCount; ++i) {
                const uint32_t id = g_gamerSettingIds[i];
                const GamerSettings::Value* value;
                if (!settings->IsChanged(i) || !settings->Find(id, &value)) {
                    continue;
                }
                GamerSettings::Value& target = m_values[count++];
                target.m_source = kSourceTitle;
                target.m_user[0] = user;
                target.m_id = id;
                if (value != nullptr) {   // the original reads address 0x18 if the console did not give the value
                    target.SetData(*value);
                }
                rage_DebugLog("Writing profile setting:0x%08x for gamer:\"%s\"...", id, gamer->GetName());
            }

            if (count <= 0) {
                rage_DebugLog("Profile contains no changed settings");
            } else {
                const uint32_t result =
                    XUserWriteProfileSettings(user, static_cast<uint32_t>(count), m_values, &m_overlapped);
                if (result == 0 || IsPendingResult(result)) {
                    m_pGamer = gamer;
                    SetStatus(result == 0 ? kSucceeded : kPending);
                    return true;
                }
                LogSessionError("XUserWriteProfileSettings()", result, &m_overlapped);
            }
        }
    }
    Reset();
    SetStatus(kFailed);
    return false;
}

/** rlGamerProfileWriter::Update @ 0x82424930 | size: 0xEC */
void rlGamerProfileWriter::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t unused;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &unused, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result != 0) {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
    }
    SetStatus(result == 0 ? kSucceeded : kFailed);
    m_pGamer = nullptr;
}

} // namespace rage
