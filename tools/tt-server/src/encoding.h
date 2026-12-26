// Text forms of numbers, random values and digests.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ttserver {

std::string ToHex(const void* data, std::size_t size);
// Always 16 digits: the form of an xuid and of a session id in the API.
std::string ToHex64(std::uint64_t value);
std::optional<std::vector<std::uint8_t>> FromHex(std::string_view text);
// 1 to 16 digits, with or without "0x".
std::optional<std::uint64_t> ParseHex64(std::string_view text);
std::optional<std::int64_t> ParseDecimal(std::string_view text);

// Throws std::runtime_error if the system has no random numbers.
void FillRandom(void* data, std::size_t size);
std::string RandomHex(std::size_t byte_count);
std::uint64_t Random64();

std::string Sha256Hex(std::string_view text);
bool IsEqualInConstantTime(std::string_view left, std::string_view right);

// A slow hash (scrypt) for passwords, as hex digits. Uses 32 MB for a moment.
std::string HashPassword(std::string_view password, std::string_view salt);

std::string ToLower(std::string_view text);

}  // namespace ttserver
