/**
 * service.hpp - the connection to the online service
 * Rockstar Presents Table Tennis
 *
 * The service is a server that runs tools/tt-server; the requests are described in its README. player.h has the part for
 * the rest of the system.
 */
#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>

#include <nlohmann/json.hpp>

#include "xam/session.h"

namespace xlive {

using json = nlohmann::json;

/** `value`, or `fallback` if it is of another kind or does not fit. A server is not trusted, and json::get() may throw. */
template <class Type>
Type ReadAs(const json& value, const Type& fallback) {
    if constexpr (std::is_same_v<Type, json>) {
        return value.type() == fallback.type() ? value : fallback;
    } else if constexpr (std::is_same_v<Type, bool>) {
        return value.is_boolean() ? value.get<bool>() : fallback;
    } else if constexpr (std::is_same_v<Type, std::string>) {
        return value.is_string() ? value.get<std::string>() : fallback;
    } else {
        using Limits = std::numeric_limits<Type>;
        static_assert(Limits::is_integer);
        if (value.is_number_unsigned()) {
            const auto number = value.get<uint64_t>();
            return number <= static_cast<uint64_t>(Limits::max()) ? static_cast<Type>(number) : fallback;
        }
        if (!value.is_number_integer() || !Limits::is_signed) {
            return fallback;
        }
        const auto number = value.get<int64_t>();
        const bool isInside = number >= static_cast<int64_t>(Limits::min()) && number <= static_cast<int64_t>(Limits::max());
        return isInside ? static_cast<Type>(number) : fallback;
    }
}

/** A member of an object that the server has sent, as above; json::value() may throw. */
template <class Type>
Type Get(const json& source, const std::string& name, const Type& fallback) {
    const auto member = source.find(name);          // the end if `source` is no object
    return member != source.end() ? ReadAs(*member, fallback) : fallback;
}
inline std::string Get(const json& source, const std::string& name, const char* fallback) {
    return Get(source, name, std::string(fallback));
}

struct Reply {
    int m_status = 0;                   // of HTTP; 0 without an answer
    json m_body = json::object();

    bool IsOk() const { return m_status >= 200 && m_status < 300; }
    std::string GetError() const;       // its code, like "no_session"
    std::string GetMessage() const;     // for the player
};

bool IsOnline();
/** 0 without an account. */
uint64_t GetXuid();
/** Sends a request of the player and waits for the answer. Fails at once if he is not online. */
Reply Call(const char* method, const std::string& path, const json& body = nullptr);

bool IsMuted(uint64_t xuid);

/** 16 hexadecimal digits, as the service writes such numbers. */
std::string ToHex(uint64_t number);
uint64_t FromHex(const std::string& text);
/** Bytes; false if the text has another length. */
bool ReadBytes(const std::string& text, uint8_t* bytes, size_t size);

/** What the service says about a session: id, key, and address and machine of its host. */
bool ReadSessionInfo(const json& source, XSESSION_INFO* info);

/** The last invitation that the player has accepted. */
struct Invite {
    XSESSION_INFO m_info{};
    uint64_t m_inviter = 0;
    bool m_isInvited = false;           // false: he has joined a friend
};
std::optional<Invite> GetInvite();

}  // namespace xlive
