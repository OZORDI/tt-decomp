/**
 * service.hpp - the connection to the online service
 * Rockstar Presents Table Tennis
 *
 * The service is a server that runs tools/tt-server; the requests are described in its README. player.h has the part for
 * the rest of the system.
 */
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "xam/session.h"

namespace xlive {

using json = nlohmann::json;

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
