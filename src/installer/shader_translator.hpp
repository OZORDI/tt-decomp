/**
 * shader_translator.hpp — turns the shaders of the console into the language of Metal
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The same text as tools/assets/shader_library.py and soft_shadows.py make; the translation
 * itself is XenosRecomp (tools/XenosRecomp), which is linked into the program. See docs/apple/SHADERS.md.
 */
#pragma once

#include <string>
#include <vector>

#include "installer/byte_source.hpp"

namespace installer {

struct ConsoleShader {
    std::string m_name;         // "vs_" or "ps_" and the start of the digest; also the name of the function
    Buffer      m_data;
};

/** The shaders in an effect (.fxc). */
std::vector<ConsoleShader> FindShaders(const Buffer& effect);
/** The text for the compiler. Throws if the shader has something that the translator does not know. */
std::string TranslateShader(const ConsoleShader& shader);

}  // namespace installer
