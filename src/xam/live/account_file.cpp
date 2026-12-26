/**
 * account_file.cpp - what this console remembers of the online service
 * Rockstar Presents Table Tennis
 */
#include "xam/live/account_file.hpp"

#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <random>
#include <sys/stat.h>
#include <unistd.h>

#include "platform/host_files.h"
#include "xam/content_drives.h"
#include "xam/live/service.hpp"

namespace xlive {
namespace {

std::string GetPath() { return std::string(hostFiles_GetSavedDataFolder()) + "/live.txt"; }

std::string GetMachineText(const network::Machine& machine) {
    char text[2 * sizeof(network::Machine) + 1];
    for (size_t i = 0; i < machine.size(); ++i) {
        std::snprintf(text + 2 * i, 3, "%02x", machine[i]);
    }
    return text;
}

}  // namespace

AccountFile ReadAccountFile() {
    AccountFile account;
    bool hasMachine = false;
    std::ifstream file(GetPath());
    for (std::string line; std::getline(file, line);) {
        const size_t space = line.find(' ');
        if (space == std::string::npos) {
            continue;
        }
        const std::string name = line.substr(0, space), value = line.substr(space + 1);
        if (name == "machine") {
            hasMachine = ReadBytes(value, account.m_machine.data(), account.m_machine.size());
        } else if (name == "server") {
            account.m_server = value;
        } else if (name == "gamertag") {
            account.m_gamertag = value;
        } else if (name == "xuid") {
            account.m_xuid = FromHex(value);
        } else if (name == "token") {
            account.m_refreshToken = value;
        }
    }
    if (!hasMachine) {
        std::random_device random;
        for (uint8_t& byte : account.m_machine) {
            byte = static_cast<uint8_t>(random());
        }
        account.m_machine[0] = static_cast<uint8_t>((account.m_machine[0] & 0xFC) | 0x02);  // not that of a real card
        WriteAccountFile(account);
    }
    return account;
}

/** Writes a new file first, so that a crash cannot destroy the old one. */
bool WriteAccountFile(const AccountFile& account) {
    std::string text = "machine " + GetMachineText(account.m_machine) + "\n";
    if (!account.m_server.empty()) {
        text += "server " + account.m_server + "\n";
    }
    if (account.m_xuid != 0) {
        text += "gamertag " + account.m_gamertag + "\nxuid " + ToHex(account.m_xuid) + "\n";
    }
    if (!account.m_refreshToken.empty()) {
        text += "token " + account.m_refreshToken + "\n";
    }
    Content_MakeFolders(hostFiles_GetSavedDataFolder());
    const std::string newPath = GetPath() + ".new";
    unlink(newPath.c_str());
    const int file = open(newPath.c_str(), O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    const bool isWritten = file >= 0 && write(file, text.data(), text.size()) == static_cast<ssize_t>(text.size());
    if (file >= 0) {
        close(file);
    }
    if (!isWritten || std::rename(newPath.c_str(), GetPath().c_str()) != 0) {
        std::fprintf(stderr, "[live] the account cannot be written to the folder \"%s\"\n", hostFiles_GetSavedDataFolder());
        return false;
    }
    return true;
}

}  // namespace xlive
