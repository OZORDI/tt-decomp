/**
 * device_shaders.hpp — the game's shaders that were compiled on this device
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The installer makes a file for each shader (installer_shaders.mm); the renderer reads them
 * (metal_pipelines.mm). A developer's shaders-PLATFORM.metallib from tools/assets/shader_library.py goes first.
 */
#pragma once

#include <string>

/** To be raised when the text of the shaders changes: VERSION in tools/assets/shader_library.py. */
constexpr int kShaderVersion = 3;

/** The folder with one file for each shader, beside the converted archives. */
std::string deviceShaders_GetFolder();
/** Compiles the text and writes NAME.metallib into a folder. Any thread. Returns the reason if it does not work, else "". */
std::string deviceShaders_Compile(const std::string& name, const std::string& text, const std::string& folder);
/** True if the shader is there. */
bool deviceShaders_Has(const std::string& name, const std::string& folder);
/** Says that all shaders of the game are there, or asks it. */
void deviceShaders_SetComplete(const std::string& folder);
bool deviceShaders_IsComplete(const std::string& folder);

#if defined(__OBJC__)
#import <Metal/Metal.h>
/** Null if it is not there. */
id<MTLLibrary> deviceShaders_Load(const std::string& name, const std::string& folder);
#endif
