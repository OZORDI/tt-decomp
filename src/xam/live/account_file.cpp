/**
 * account_file.cpp - what this console remembers of the online service
 * Rockstar Presents Table Tennis
 */
#include "xam/live/account_file.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <random>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "platform/host_files.h"
#include "xam/content_drives.h"
#include "xam/live/service.hpp"

namespace xlive {
namespace {

std::string GetPath(const char* pName) { return std::string(hostFiles_GetSavedDataFolder()) + '/' + pName; }

using Lines = std::vector<std::pair<std::string, std::string>>;

/** Name and value of each line. The player may have written the file with any editor. */
Lines ReadLines(const std::string& path) {
    Lines lines;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        if (lines.empty() && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (const size_t space = line.find(' '); space != std::string::npos) {
            lines.emplace_back(line.substr(0, space), line.substr(space + 1));
        }
    }
    return lines;
}

/** Writes a new file first, so that a crash cannot destroy the old one. */
bool ReplaceFile(const std::string& path, const std::string& text) {
    const std::string newPath = path + ".new";
    unlink(newPath.c_str());
    const int file = open(newPath.c_str(), O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    const bool isWritten = file >= 0 && write(file, text.data(), text.size()) == static_cast<ssize_t>(text.size());
    if (file >= 0) {
        close(file);
    }
    return isWritten && std::rename(newPath.c_str(), path.c_str()) == 0;
}

std::string GetMachineText(const network::Machine& machine) {
    char text[2 * sizeof(network::Machine) + 1];
    for (size_t i = 0; i < machine.size(); ++i) {
        std::snprintf(text + 2 * i, 3, "%02x", machine[i]);
    }
    return text;
}

/** A line of the file. What the server has sent cannot start another one. */
std::string MakeLine(const char* pName, const std::string& value) {
    const auto end = std::find_if(value.begin(), value.end(), [](char c) { return static_cast<uint8_t>(c) < ' '; });
    return std::string(pName) + ' ' + std::string(value.begin(), end) + '\n';
}

}  // namespace

AccountFile ReadAccountFile() {
    AccountFile account;
    bool hasMachine = false;
    for (const auto& [name, value] : ReadLines(GetPath("live.txt"))) {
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

bool WriteAccountFile(const AccountFile& account) {
    std::string text = MakeLine("machine", GetMachineText(account.m_machine));
    if (!account.m_server.empty()) {
        text += MakeLine("server", account.m_server);
    }
    if (account.m_xuid != 0) {
        text += MakeLine("gamertag", account.m_gamertag) + MakeLine("xuid", ToHex(account.m_xuid));
    }
    if (!account.m_refreshToken.empty()) {
        text += MakeLine("token", account.m_refreshToken);
    }
    Content_MakeFolders(hostFiles_GetSavedDataFolder());
    if (!ReplaceFile(GetPath("live.txt"), text)) {
        std::fprintf(stderr, "[live] the account cannot be written to the folder \"%s\"\n", hostFiles_GetSavedDataFolder());
        return false;
    }
    return true;
}

std::optional<SignInFile> ReadSignInFile() {
    SignInFile file;
    for (const auto& [name, value] : ReadLines(GetPath("sign_in.txt"))) {
        if (name == "server") {
            file.m_server = value;
        } else if (name == "gamertag") {
            file.m_gamertag = value;
        } else if (name == "password") {
            file.m_password = value;
        } else if (name == "account") {
            file.m_isNew = value == "new";
        }
    }
    return file.m_password.empty() ? std::nullopt : std::make_optional(file);
}

void TakePasswordOutOfSignInFile() {
    const std::string path = GetPath("sign_in.txt");
    std::string text;
    for (const auto& [name, value] : ReadLines(path)) {
        if (name != "password" && name != "account") {
            text += MakeLine(name.c_str(), value);
        }
    }
    if (!ReplaceFile(path, text) && unlink(path.c_str()) != 0) {
        std::fprintf(stderr, "[live] the password cannot be taken out of \"%s\": delete the file\n", path.c_str());
    }
}

}  // namespace xlive
