/**
 * account_file.hpp - what this console remembers of the online service
 * Rockstar Presents Table Tennis
 *
 * live.txt in the folder for saved data, which only the owner may read. The password is never stored.
 */
#pragma once

#include <cstdint>
#include <string>

#include "xam/live/console_network.h"

namespace xlive {

struct AccountFile {
    network::Machine m_machine{};       // of this console, a random number
    std::string m_server;               // like http://localhost:3074
    std::string m_gamertag;
    uint64_t m_xuid = 0;                // 0: nobody has signed in
    std::string m_refreshToken;         // empty: he has to sign in again
};

/** Makes the number of the machine if there is none. */
AccountFile ReadAccountFile();
bool WriteAccountFile(const AccountFile& account);

}  // namespace xlive
