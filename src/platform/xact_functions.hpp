/**
 * xact_functions.hpp — how a function gets into a function table of XACT on a host
 * Rockstar Presents Table Tennis
 */
#pragma once

#include "xdk/xact/xact_voice.hpp"

namespace xact {

/** An address that CallSlot can call: a plain function, or a function that calls the member function. */
template <auto Function>
struct EntryOf {
    static void* Address() { return reinterpret_cast<void*>(Function); }
};

template <typename Class, typename Result, typename... Args, Result (Class::*Function)(Args...)>
struct EntryOf<Function> {
    static Result Call(Class* object, Args... args) { return (object->*Function)(args...); }
    static void* Address() { return reinterpret_cast<void*>(Call); }
};

template <typename Class, typename Result, typename... Args, Result (Class::*Function)(Args...) const>
struct EntryOf<Function> {
    static Result Call(const Class* object, Args... args) { return (object->*Function)(args...); }
    static void* Address() { return reinterpret_cast<void*>(Call); }
};

template <auto Function>
void* Entry() {
    return EntryOf<Function>::Address();
}

constexpr uint32_t kRendererFunctionCount = 6;
constexpr uint32_t kVoiceFunctionCount = 14;
constexpr uint32_t kSubmixVoiceFunctionCount = 3;

extern void* const kRendererFunctions[kRendererFunctionCount];
extern void* const kVoiceFunctions[kVoiceFunctionCount];
extern void* const kSubmixVoiceFunctions[kSubmixVoiceFunctionCount];

}  // namespace xact
