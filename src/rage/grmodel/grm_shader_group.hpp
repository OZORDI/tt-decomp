/**
 * grm_shader_group.hpp — The shaders of a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/grmodel/grm_shader.hpp"

/** Index of a parameter that shaders of a group have; 0 = none. */
typedef int32_t grmShaderGroupVar;

namespace rage {

/** [vtable @ 0x8202F528] */
class grmShaderGroup : public rage::datBase {
public:
    grmShaderGroup();                                           // @ 0x820F2160
    explicit grmShaderGroup(const grcResourceMap& map);         // @ 0x820F3010
    ~grmShaderGroup() override;                                 // [0] @ 0x820F21D8, body @ 0x820F2228

    /** Reads the number of shaders and for each one the preset or template and its files with values. @ 0x820F25D8 */
    void Load(rage::fiBaseTokenizer& tokenizer);

    int GetCount() const { return m_shaders.GetCount(); }
    grmShader* GetShader(int index) const { return m_shaders[index]; }
    void BindNamedTextures();                                   // @ 0x820F3410

    grmShaderGroupVar LookupVar(const char* pName);             // @ 0x820F2340
    void SetVar(grmShaderGroupVar var, float value);            // @ 0x820F2490
    void SetVar(grmShaderGroupVar var, const float (&value)[2]);  // @ 0x820F24F8
    void SetVar(grmShaderGroupVar var, const FXLConstant& value);  // @ 0x820F2568

    static bool s_createsTextureDictionary;    // @ 0x82606355  of all textures in the folder
    static bool s_keepsSources;                // @ 0x82606356  see m_sources

    grcTextureDictionary* m_pTextures;         // +0x04  null = the models share one
    atArray<grmShader*>   m_shaders;           // +0x08
    // For a resource file: instead of shaders the names and values that they are made from when it is loaded.
    atArray<ConstString>  m_sources;           // +0x10
    atArray<ConstString>  m_varTexts;          // +0x18
    atArray<atArray<FXLHANDLE>> m_vars;        // +0x20  for each grmShaderGroupVar and shader; 0 = not there
};

}  // namespace rage

using rage::grmShaderGroup;
