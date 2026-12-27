#pragma once

#ifdef XENOS_RECOMP_LIBRARY

// In the game (src/installer/shader_translator.cpp) only shader_recompiler.cpp is used, and no other library.
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <format>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

// What is used of the library fmt. The texts are not checked while compiling: some are put together at run time.
namespace fmt
{
    struct runtime_string
    {
        std::string_view text;

        template<class T>
        runtime_string(const T& value) : text(value) {}
        std::string_view get() const { return text; }
    };

    template<class... Args>
    using format_string = runtime_string;

    using std::make_format_args;
    using std::vformat_to;

    template<class... Args>
    std::string format(std::string_view text, Args&&... args)
    {
        return std::vformat(text, std::make_format_args(args...));
    }

    template<class... Args>
    void println(std::string_view text, Args&&... args)
    {
        std::fprintf(stderr, "%s\n", format(text, args...).c_str());
    }
}

#else

#ifdef _WIN32
#define NOMINMAX
#include <Windows.h>
#endif

#include <dxcapi.h>

#include <bit>
#include <cassert>
#include <cstdint>
#include <execution>
#include <filesystem>
#include <map>
#include <smolv.h>
#include <fmt/core.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <xxhash.h>
#include <zstd.h>

#endif

template<typename T>
static T byteSwap(T value)
{
    if constexpr (sizeof(T) == 1)
        return value;
    else if constexpr (sizeof(T) == 2)
        return static_cast<T>(__builtin_bswap16(static_cast<uint16_t>(value)));
    else if constexpr (sizeof(T) == 4)
        return static_cast<T>(__builtin_bswap32(static_cast<uint32_t>(value)));
    else if constexpr (sizeof(T) == 8) 
        return static_cast<T>(__builtin_bswap64(static_cast<uint64_t>(value)));

    assert(false && "Unexpected byte size.");
    return value;
}

template<typename T>
struct be
{
    T value;

    T get() const
    {
        if constexpr (std::is_enum_v<T>)
            return T(byteSwap(std::underlying_type_t<T>(value)));
        else
            return byteSwap(value);
    }

    operator T() const
    {
        return get();
    }
};  
