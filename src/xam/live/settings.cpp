/**
 * settings.cpp - settings of players on other consoles
 * Rockstar Presents Table Tennis
 */
#include "xam/live/settings.h"

#include <vector>

#include "xam/live/buffer.hpp"
#include "xam/live/requests.hpp"
#include "xam/live/service.hpp"

using namespace xlive;

uint32_t LiveSettings_Read(uint64_t xuid, uint32_t idCount, const uint32_t* ids, void* results, uint32_t size,
                           XOVERLAPPED* overlapped) {
    constexpr uint32_t kErrorFunctionFailed = 1627;

    const std::vector<uint32_t> wanted(ids, ids + idCount);
    return requests::Start(requests::Queue::kReads, overlapped, [=]() -> requests::Outcome {
        const Reply reply = Call("GET", "players/" + ToHex(xuid) + "/settings");
        if (!reply.IsOk()) {
            return {kErrorFunctionFailed, 0, nullptr};
        }
        return {0, 0, [=] {
            const json settings = reply.m_body.value("settings", json::object());
            Buffer buffer(results, size);
            auto* const list = buffer.Add<XUSER_READ_PROFILE_SETTING_RESULT>(1);
            list->dwSettingsLen = static_cast<uint32_t>(wanted.size());
            list->pSettings = buffer.Add<XUSER_PROFILE_SETTING>(wanted.size());
            for (size_t i = 0; i < wanted.size(); ++i) {
                XUSER_PROFILE_SETTING& setting = list->pSettings[i];
                setting.dwUserIndex = static_cast<uint32_t>(xuid >> 32);
                setting.xuidLow = static_cast<uint32_t>(xuid);
                setting.dwSettingId = wanted[i];
                if (const auto value = settings.find(ToHex(wanted[i])); value != settings.end()) {
                    setting.source = XSOURCE_TITLE;
                    setting.type = XUSER_DATA_TYPE_INT32;
                    setting.nData = value->get<int32_t>();
                }
            }
        }};
    });
}
