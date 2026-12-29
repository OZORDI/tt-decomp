/**
 * client_console.cpp - a console without a game, for client_test.py
 * Rockstar Presents Table Tennis
 *
 * Links src/xam as the game does. Each line of the input calls one function of the console with the arguments behind it,
 * and gets one line of JSON.
 */
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "nlohmann/json.hpp"
#include "xam/content.h"
#include "xam/input.h"
#include "xam/kernel.h"
#include "xam/live/voice_codec.hpp"
#include "xam/network.h"
#include "xam/session.h"
#include "xam/winsock.h"
#include "xam/xapi.h"

using nlohmann::json;
using Words = std::istringstream;

namespace {

std::string ToText(const void* data, size_t size) {
    std::string text;
    for (size_t i = 0; i < size; ++i) {
        char digits[3];
        std::snprintf(digits, sizeof(digits), "%02x", static_cast<const uint8_t*>(data)[i]);
        text += digits;
    }
    return text;
}

template <class Type>
Type FromText(const std::string& text) {
    Type value{};
    for (size_t i = 0; i < sizeof(Type) && 2 * i + 1 < text.size(); ++i) {
        reinterpret_cast<uint8_t*>(&value)[i] = static_cast<uint8_t>(std::stoul(text.substr(2 * i, 2), nullptr, 16));
    }
    return value;
}

std::string ToHex(uint64_t number) {
    char text[17];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(number));
    return text;
}

uint64_t ReadHex(Words& words) {
    std::string text;
    words >> text;
    return std::stoull(text, nullptr, 16);
}

template <class Type>
Type Read(Words& words) {
    Type value{};
    words >> value;
    return value;
}

/** Starts something as the game does, and waits for its end. */
uint32_t Wait(const std::function<uint32_t(XOVERLAPPED*)>& start) {
    XOVERLAPPED overlapped = {};
    const uint32_t error = start(&overlapped);
    if (error != kErrorIoPending) {
        return error != 0 ? error : 1;          // it has to go on in the background
    }
    while (__atomic_load_n(&overlapped.InternalLow, __ATOMIC_ACQUIRE) == kErrorIoPending) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return overlapped.InternalLow;
}

uint32_t s_session;
int s_socket = -1;

json DescribeStats(const XUSER_STATS_READ_RESULTS* results) {
    json views = json::array();
    for (uint32_t i = 0; i < results->dwNumViews; ++i) {
        const XUSER_STATS_VIEW& view = results->pViews[i];
        json rows = json::array();
        for (int32_t k = 0; k < view.dwNumRows; ++k) {
            const XUSER_STATS_ROW& row = view.pRows[k];
            json columns = json::object();
            for (int32_t c = 0; c < row.dwNumColumns; ++c) {
                columns[std::to_string(row.pColumns[c].wColumnId)] = row.pColumns[c].value.data.i64Data;
            }
            rows.push_back({{"xuid", ToHex(row.xuid)}, {"name", row.szGamertag}, {"rank", row.dwRank},
                            {"rating", row.i64Rating}, {"columns", columns}});
        }
        views.push_back({{"id", view.dwViewId}, {"total", view.dwTotalViewRows}, {"rows", rows}});
    }
    return views;
}

/** Reads the items of an enumerator, all at once as the game does. */
json Enumerate(uint32_t error, void* enumerator, uint32_t size, const std::function<json(const uint8_t*, uint32_t)>& describe) {
    if (error != 0) {
        return {{"error", error}};
    }
    std::vector<uint64_t> buffer(size / 8 + 1);
    error = Wait([&](XOVERLAPPED* o) { return XEnumerate(enumerator, buffer.data(), size, nullptr, o); });
    sysIpcHandle_Close(enumerator);
    return error != 0 ? json{{"error", error}}
                      : json{{"error", 0}, {"items", describe(reinterpret_cast<uint8_t*>(buffer.data()), size)}};
}

XUSER_STATS_SPEC ReadSpec(Words& words) {
    XUSER_STATS_SPEC spec = {};
    spec.dwViewId = static_cast<uint32_t>(ReadHex(words));
    spec.dwNumColumnIds = Read<uint32_t>(words);
    for (uint32_t i = 0; i < spec.dwNumColumnIds; ++i) {
        spec.rgwColumnIds[i] = static_cast<uint16_t>(Read<uint32_t>(words));
    }
    return spec;
}

json DescribeInfo(const XSESSION_INFO& info) {
    return {{"info", ToText(&info, sizeof(info))}, {"id", ToText(info.sessionID.ab, 8)}};
}

const std::map<std::string, std::function<json(Words&)>> kCommands = {
    {"state", [](Words&) -> json {
        uint64_t xuid = 0;
        char name[16] = {};
        int32_t canPlay = 0;
        XamUserGetXUID(0, 0, &xuid);
        XamUserGetName(0, name, sizeof(name));
        XamUserCheckPrivilege(0, 254, &canPlay);
        return {{"state", XamUserGetSigninState(0)}, {"xuid", ToHex(xuid)}, {"name", name}, {"can_play", canPlay != 0}};
    }},
    {"create", [](Words& words) -> json {
        const auto flags = static_cast<uint32_t>(ReadHex(words));
        const auto publicSlots = Read<uint32_t>(words), privateSlots = Read<uint32_t>(words);
        std::string text;
        words >> text;                          // of the host, if this console only joins
        auto info = FromText<XSESSION_INFO>(text);
        uint64_t nonce = 0;
        const uint32_t error = Wait([&](XOVERLAPPED* overlapped) {
            return XSessionCreate(flags, 0, publicSlots, privateSlots, &nonce, &info, overlapped, &s_session);
        });
        json result = DescribeInfo(info);
        result["error"] = error;
        result["nonce"] = ToHex(nonce);
        return result;
    }},
    {"modify", [](Words& words) -> json {
        const auto flags = static_cast<uint32_t>(ReadHex(words));
        const auto publicSlots = Read<uint32_t>(words), privateSlots = Read<uint32_t>(words);
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionModify(s_session, flags, publicSlots, privateSlots, o); })}};
    }},
    {"modify_and_go_on", [](Words& words) -> json {     // as the game, which does not look at the result
        const auto flags = static_cast<uint32_t>(ReadHex(words));
        const auto publicSlots = Read<uint32_t>(words), privateSlots = Read<uint32_t>(words);
        return {{"error", XSessionModify(s_session, flags, publicSlots, privateSlots, nullptr)}};
    }},
    {"join", [](Words&) -> json {
        const uint32_t user = 0, isPrivate = 0;
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionJoinLocal(s_session, 1, &user, &isPrivate, o); })}};
    }},
    {"join_remote", [](Words& words) -> json {
        const uint64_t xuid = ReadHex(words);
        const uint32_t isPrivate = 0;
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionJoinRemote(s_session, 1, &xuid, &isPrivate, o); })}};
    }},
    {"leave", [](Words&) -> json {
        const uint32_t user = 0;
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionLeaveLocal(s_session, 1, &user, o); })}};
    }},
    {"leave_remote", [](Words& words) -> json {
        const uint64_t xuid = ReadHex(words);
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionLeaveRemote(s_session, 1, &xuid, o); })}};
    }},
    {"start", [](Words&) -> json {
        return {{"error", Wait([](XOVERLAPPED* o) { return XSessionStart(s_session, 0, o); })}};
    }},
    {"end", [](Words&) -> json {
        return {{"error", Wait([](XOVERLAPPED* o) { return XSessionEnd(s_session, o); })}};
    }},
    {"delete", [](Words&) -> json {
        const uint32_t error = Wait([](XOVERLAPPED* o) { return XSessionDelete(s_session, o); });
        sysIpcHandle_Close(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(s_session)));
        return {{"error", error}};
    }},
    {"close", [](Words&) -> json {              // without XSessionDelete
        sysIpcHandle_Close(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(s_session)));
        return {{"error", 0}};
    }},
    {"arbitrate", [](Words& words) -> json {
        const uint64_t nonce = ReadHex(words);
        uint32_t size = 0;
        XSessionArbitrationRegister(s_session, 0, nonce, &size, nullptr, nullptr);
        std::vector<uint64_t> buffer(size / 8 + 1);
        auto* const results = reinterpret_cast<XSESSION_REGISTRATION_RESULTS*>(buffer.data());
        const uint32_t error =
            Wait([&](XOVERLAPPED* o) { return XSessionArbitrationRegister(s_session, 0, nonce, &size, results, o); });
        json machines = json::array();
        for (uint32_t i = 0; error == 0 && i < results->wNumRegistrants; ++i) {
            json users = json::array();
            for (uint32_t k = 0; k < results->rgRegistrants[i].bNumUsers; ++k) {
                users.push_back(ToHex(results->rgRegistrants[i].rgUsers[k]));
            }
            machines.push_back(users);
        }
        // The game makes one list of all players, in the same memory.
        uint32_t count = 0;
        const XSESSION_REGISTRANT* const registrants = results->rgRegistrants;
        const uint32_t registrantCount = error == 0 ? results->wNumRegistrants : 0;
        for (uint32_t i = 0; i < registrantCount; ++i) {
            const uint64_t* users = registrants[i].rgUsers;
            for (uint32_t left = registrants[i].bNumUsers; left > 0; --left) {
                buffer[++count] = *users++;
            }
        }
        json players = json::array();
        for (uint32_t i = 0; i < count; ++i) {
            players.push_back(ToHex(buffer[i + 1]));
        }
        return {{"error", error}, {"machines", machines}, {"players", players}};
    }},
    {"context", [](Words& words) -> json {
        const auto id = static_cast<uint32_t>(ReadHex(words));
        XUserSetContext(0, id, Read<uint32_t>(words));
        return {{"error", 0}};
    }},
    {"property", [](Words& words) -> json {
        const auto id = static_cast<uint32_t>(ReadHex(words));
        const auto value = Read<int32_t>(words);
        XUserSetProperty(0, id, sizeof(value), &value);
        return {{"error", 0}};
    }},
    {"search", [](Words& words) -> json {
        const XUSER_CONTEXT contexts[] = {{0x800A, Read<uint32_t>(words)}, {0x800B, Read<uint32_t>(words)}};
        uint32_t size = 0x10000;                // as the game
        std::vector<uint64_t> buffer(size / 8);
        auto* const header = reinterpret_cast<XSESSION_SEARCHRESULT_HEADER*>(buffer.data());
        const uint32_t error = Wait([&](XOVERLAPPED* o) {
            return XSessionSearchEx(0, 0, 10, 1, 0, 2, nullptr, contexts, &size, header, o);
        });
        json found = json::array();
        for (uint32_t i = 0; error == 0 && i < header->dwSearchResults; ++i) {
            const XSESSION_SEARCHRESULT& result = header->pResults[i];
            json entry = DescribeInfo(result.info);
            entry["open"] = result.dwOpenPublicSlots;
            for (uint32_t k = 0; k < result.cContexts; ++k) {
                entry["contexts"][ToHex(result.pContexts[k].dwContextId).substr(8)] = result.pContexts[k].dwValue;
            }
            for (uint32_t k = 0; k < result.cProperties; ++k) {
                const XUSER_PROPERTY& property = result.pProperties[k];
                if (property.dwPropertyId == 0x40008109) {
                    const uint16_t* const pText = property.value.data.string.pwszData;
                    entry["host"] = std::string(pText, pText + property.value.data.string.cbData / 2 - 1);
                } else {
                    entry["properties"][ToHex(property.dwPropertyId).substr(8)] = property.value.data.nData;
                }
            }
            found.push_back(entry);
        }
        return {{"error", error}, {"sessions", found}};
    }},
    {"write_stats", [](Words& words) -> json {  // xuid, view, then pairs of property and value
        const uint64_t xuid = ReadHex(words);
        struct { uint32_t id, count; const XUSER_PROPERTY* properties; } view = {};
        view.id = static_cast<uint32_t>(ReadHex(words));
        std::vector<XUSER_PROPERTY> properties;
        for (std::string id; words >> id;) {
            XUSER_PROPERTY property = {};
            property.dwPropertyId = static_cast<uint32_t>(std::stoul(id, nullptr, 16));
            property.value.type = static_cast<uint8_t>(property.dwPropertyId >> 28);
            property.value.data.i64Data = Read<int64_t>(words);
            properties.push_back(property);
        }
        view.count = static_cast<uint32_t>(properties.size());
        view.properties = properties.data();
        return {{"error", Wait([&](XOVERLAPPED* o) { return XSessionWriteStats(s_session, xuid, 1, &view, o); })}};
    }},
    {"read_stats", [](Words& words) -> json {   // view, count of columns, columns, xuids
        const XUSER_STATS_SPEC spec = ReadSpec(words);
        std::vector<uint64_t> xuids;
        for (std::string xuid; words >> xuid;) {
            xuids.push_back(std::stoull(xuid, nullptr, 16));
        }
        uint32_t size = 0;
        const auto count = static_cast<uint32_t>(xuids.size());
        XUserReadStats(0, count, xuids.data(), 1, &spec, &size, nullptr, nullptr);
        std::vector<uint64_t> buffer(size / 8 + 1);
        const uint32_t error = Wait([&](XOVERLAPPED* o) {
            return XUserReadStats(0, count, xuids.data(), 1, &spec, &size, buffer.data(), o);
        });
        return {{"error", error},
                {"views", error == 0 ? DescribeStats(reinterpret_cast<XUSER_STATS_READ_RESULTS*>(buffer.data())) : json()}};
    }},
    {"rank_stats", [](Words& words) -> json {   // first rank, count of rows, view, count of columns, columns
        const auto first = Read<uint32_t>(words), rows = Read<uint32_t>(words);
        const XUSER_STATS_SPEC spec = ReadSpec(words);
        uint32_t size = 0;
        void* enumerator = nullptr;
        const uint32_t error = XUserCreateStatsEnumeratorByRank(0, first, rows, 1, &spec, &size, &enumerator);
        return Enumerate(error, enumerator, size, [](const uint8_t* data, uint32_t) {
            return DescribeStats(reinterpret_cast<const XUSER_STATS_READ_RESULTS*>(data));
        });
    }},
    {"near_stats", [](Words& words) -> json {   // xuid, count of rows, view, count of columns, columns
        const uint64_t xuid = ReadHex(words);
        const auto rows = Read<uint32_t>(words);
        const XUSER_STATS_SPEC spec = ReadSpec(words);
        uint32_t size = 0;
        void* enumerator = nullptr;
        const uint32_t error = XUserCreateStatsEnumeratorByXuid(0, xuid, rows, 1, &spec, &size, &enumerator);
        return Enumerate(error, enumerator, size, [](const uint8_t* data, uint32_t) {
            return DescribeStats(reinterpret_cast<const XUSER_STATS_READ_RESULTS*>(data));
        });
    }},
    {"friends", [](Words&) -> json {
        uint32_t size = 0;
        void* enumerator = nullptr;
        const uint32_t error = XFriendsCreateEnumerator(0, 0, 100, &size, &enumerator);
        return Enumerate(error, enumerator, size, [](const uint8_t* data, uint32_t bytes) {
            json list = json::array();
            for (uint32_t i = 0; i < bytes / sizeof(XONLINE_FRIEND); ++i) {
                XONLINE_FRIEND entry;
                std::memcpy(&entry, data + i * sizeof(entry), sizeof(entry));
                if (entry.xuid != 0) {
                    list.push_back({{"xuid", ToHex(entry.xuid)}, {"name", entry.szGamertag}, {"state", entry.dwFriendState}});
                }
            }
            return list;
        });
    }},
    {"achieve", [](Words& words) -> json {
        const XUSER_ACHIEVEMENT achievement = {0, Read<uint32_t>(words)};
        return {{"error", Wait([&](XOVERLAPPED* o) { return XUserWriteAchievements(1, &achievement, o); })}};
    }},
    {"achievements", [](Words&) -> json {
        uint32_t size = 0;
        void* enumerator = nullptr;
        const uint32_t error = XUserCreateAchievementEnumerator(0, 0, 0, 0xFFFFFFFF, 0, 29, &size, &enumerator);
        return Enumerate(error, enumerator, size, [](const uint8_t* data, uint32_t bytes) {
            json ids = json::array();
            const auto* const list = reinterpret_cast<const XACHIEVEMENT_DETAILS*>(data);
            for (uint32_t i = 0; i < bytes / sizeof(XACHIEVEMENT_DETAILS); ++i) {
                if ((list[i].dwFlags & 0x20000) != 0) {
                    ids.push_back(list[i].dwId);
                }
            }
            return ids;
        });
    }},
    {"read_setting", [](Words& words) -> json { // xuid, setting
        const uint64_t xuid = ReadHex(words);
        const auto id = static_cast<uint32_t>(ReadHex(words));
        uint32_t size = 0;
        XUserReadProfileSettingsByXuid(0, 0, 1, &xuid, 1, &id, &size, nullptr, nullptr);
        std::vector<uint64_t> buffer(size / 8 + 1);
        const uint32_t error = Wait([&](XOVERLAPPED* o) {
            return XUserReadProfileSettingsByXuid(0, 0, 1, &xuid, 1, &id, &size, buffer.data(), o);
        });
        const auto* const results = reinterpret_cast<const XUSER_READ_PROFILE_SETTING_RESULT*>(buffer.data());
        return {{"error", error}, {"value", error == 0 ? json(results->pSettings[0].nData) : json()},
                {"source", error == 0 ? json(results->pSettings[0].source) : json()}};
    }},
    {"invite", [](Words&) -> json {
        XINVITE_INFO invite = {};
        const uint32_t error = XInviteGetAcceptedInfo(0, &invite);
        json result = DescribeInfo(invite.hostInfo);
        result["error"] = error;
        result["inviter"] = ToHex(invite.xuidInviter);
        result["is_invited"] = invite.fFromGameInvite != 0;
        return result;
    }},
    {"is_muted", [](Words& words) -> json {
        int32_t isMuted = 0;
        const uint32_t error = XUserMuteListQuery(0, ReadHex(words), &isMuted);
        return {{"error", error}, {"is_muted", isMuted != 0}};
    }},
    {"news", [](Words&) -> json {
        static void* const s_listener = XNotifyCreateListener(0xFF);
        json list = json::array();
        for (uint32_t id, parameter; XNotifyGetNext(s_listener, 0, &id, &parameter) != 0;) {
            list.push_back({id, parameter});
        }
        return {{"error", 0}, {"news", list}};
    }},
    {"bind", [](Words& words) -> json {
        s_socket = xsocket(2, 2, 17);
        SOCKADDR_IN address = {};
        address.sin_family = 2;
        address.sin_port = __builtin_bswap16(Read<uint16_t>(words));
        uint32_t isNonBlocking = 1;
        xioctlsocket(s_socket, static_cast<int32_t>(0x8004667E), &isNonBlocking);
        return {{"error", xbind(s_socket, &address, sizeof(address))}};
    }},
    {"address", [](Words& words) -> json {      // info of a session
        std::string text;
        words >> text;
        const auto info = FromText<XSESSION_INFO>(text);
        uint32_t ip = 0;
        const uint32_t error = XNetXnAddrToInAddr(&info.hostAddress, &info.sessionID, &ip);
        return {{"error", error}, {"ip", __builtin_bswap32(ip)}};
    }},
    {"send", [](Words& words) -> json {
        SOCKADDR_IN address = {};
        address.sin_family = 2;
        address.sin_addr = __builtin_bswap32(Read<uint32_t>(words));
        address.sin_port = __builtin_bswap16(Read<uint16_t>(words));
        std::string text;
        words >> text;
        return {{"sent", xsendto(s_socket, text.data(), static_cast<int32_t>(text.size()), 0, &address, sizeof(address))}};
    }},
    {"receive", [](Words&) -> json {
        for (int i = 0; i < 1000; ++i) {
            char data[2048];
            SOCKADDR_IN from = {};
            int32_t size = sizeof(from);
            const int received = xrecvfrom(s_socket, data, sizeof(data), 0, &from, &size);
            if (received > 0) {
                XNADDR console = {};
                const uint32_t error = XNetInAddrToXnAddr(from.sin_addr, &console, nullptr);
                return {{"text", std::string(data, static_cast<size_t>(received))}, {"ip", __builtin_bswap32(from.sin_addr)},
                        {"port", __builtin_bswap16(from.sin_port)}, {"is_known", error == 0}};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return {{"text", nullptr}};
    }},
    {"listen", [](Words& words) -> json {       // info of the session, 1 or 0
        std::string text;
        words >> text;
        const auto info = FromText<XSESSION_INFO>(text);
        return {{"error", XNetQosListen(&info.sessionID, nullptr, 0, 0, Read<uint32_t>(words) != 0 ? 1 : 2)}};
    }},
    {"measure", [](Words& words) -> json {
        std::string text;
        words >> text;
        const auto info = FromText<XSESSION_INFO>(text);
        const XNADDR* const pAddress = &info.hostAddress;
        const XNKID* const pSession = &info.sessionID;
        const XNKEY* const pKey = &info.keyExchangeKey;
        XNQOS* results = nullptr;
        const uint32_t error = XNetQosLookup(1, &pAddress, &pSession, &pKey, 0, nullptr, nullptr, 8, 0, 0, nullptr, &results);
        if (error != 0) {
            return {{"error", error}};
        }
        while (__atomic_load_n(&results->cxnqosPending, __ATOMIC_ACQUIRE) != 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        const json answer = {{"error", 0}, {"answers", results->axnqosinfo[0].cProbesRecv},
                             {"time", results->axnqosinfo[0].wRttMedInMsecs}};
        XNetQosRelease(results);
        return answer;
    }},
    {"codec", [](Words&) -> json {              // signal to noise of a tone, in dB
        using namespace xlive::voice;
        Encoder encoder;
        double signal = 0, noise = 0;
        for (int packet = 0; packet < 100; ++packet) {
            Samples samples, decoded;
            for (size_t i = 0; i < samples.size(); ++i) {
                const double time = (packet * static_cast<double>(kPacketSamples) + static_cast<double>(i)) / 16000;
                samples[i] = static_cast<int16_t>(8000 * std::sin(time * 440 * 6.28318530718) +
                                                  3000 * std::sin(time * 1300 * 6.28318530718));
            }
            if (!Decode(encoder.Encode(samples).data(), &decoded)) {
                return {{"error", 1}};
            }
            for (size_t i = 0; packet > 0 && i < samples.size(); ++i) {
                signal += static_cast<double>(samples[i]) * samples[i];
                noise += static_cast<double>(samples[i] - decoded[i]) * (samples[i] - decoded[i]);
            }
        }
        return {{"error", 0}, {"ratio", 10 * std::log10(signal / noise)}};
    }},
};

}  // namespace

/** Takes the place of main(), which the game has in the same library. */
extern "C" int RunConsole() {
    XOnlineStartup();
    for (std::string line; std::getline(std::cin, line);) {
        Words words(line);
        std::string name;
        words >> name;
        const auto command = kCommands.find(name);
        const json answer = command != kCommands.end() ? command->second(words) : json{{"error", "no such command"}};
        std::cout << answer.dump() << std::endl;
    }
    return 0;
}
