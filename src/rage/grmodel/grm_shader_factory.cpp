/**
 * grm_shader_factory.cpp — Creates shaders and groups of shaders
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdlib>
#include <cstring>
#include <new>

#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/memory/alternate_allocator.hpp"

grmShaderFactory* g_pGrmShaderFactory = nullptr;
const char* g_grmBucketNames[kGrmBucketNameCount] = {};

/** grmFindOrLoadTemplate @ 0x820F0468 | size: 0x110 */
int32_t grmFindOrLoadTemplate(const char* pName) {
    for (int32_t slot = 0; slot < kGrmTemplateCount; ++slot) {
        if (g_grmTemplates[slot] != nullptr && _stricmp(g_grmTemplates[slot]->m_name.m_pText, pName) == 0) {
            return slot;
        }
    }
    if (IsBuildingResource()) {
        return -1;
    }
    for (int32_t slot = 0; slot < kGrmTemplateCount; ++slot) {
        if (g_grmTemplates[slot] == nullptr) {
            grmLoadTemplate(slot, pName);
            nop_8240E6D0(g_grmTemplates[slot] != nullptr ? "Demand-loaded template '%s' into slot %d"
                                                         : "Unable to demand-load template '%s'",
                         pName, slot);
            return slot;
        }
    }
    return -1;
}

/** grmShaderFactory::~grmShaderFactory @ 0x820F6E60 | size: 0x68 */
grmShaderFactory::~grmShaderFactory() {
    if (g_pGrmShaderFactory == this) {
        g_pGrmShaderFactory = nullptr;
    }
}

/** Number of a bucket or its name; -1 = the default bucket. */
static int32_t GetBucket(const char* pText) {
    const signed char first = static_cast<signed char>(pText[0]);
    if (first >= '0' && first <= '9') {
        return atoi(pText);
    }
    for (int32_t i = 0; i < kGrmBucketNameCount; ++i) {
        if (g_grmBucketNames[i] != nullptr && _stricmp(g_grmBucketNames[i], pText) == 0) {
            return i;
        }
    }
    return -1;
}

/** grmShaderFactoryStandard::Create @ 0x820F6EC8 | size: 0x250 */
grmShader* grmShaderFactoryStandard::Create(const char* pTemplateName, int argumentCount, char** ppArguments) {
    if (_stricmp(pTemplateName, "rage_default.shadert") == 0 || _stricmp(pTemplateName, "rage_alpha.shadert") == 0) {
        const int32_t bucket = argumentCount > 1 ? GetBucket(ppArguments[1]) : -1;
        return new grmShaderBasic(bucket);
    }
    if (_stricmp(pTemplateName, "rage_clamped.shadert") == 0) {
        return new grmShaderBasicClamped;
    }
    if (strchr(pTemplateName, '.') == nullptr) {
        return new grmShaderFx;
    }
    return new grmShaderBasic(-1);
}

/** grmShaderFactoryStandard::CreateGroup @ 0x820F7490 | size: 0x68 */
grmShaderGroup* grmShaderFactoryStandard::CreateGroup() {
    return new grmShaderGroup;
}

/** grmShaderFactoryStandard::LoadGroup @ 0x820F7640 | size: 0xB8 */
grmShaderGroup* grmShaderFactoryStandard::LoadGroup(const char* pFileName) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pFileName, "shadergroup", 0, true);
    if (pStream == nullptr) {
        return nullptr;
    }
    rage::fiAsciiTokenizer tokenizer;
    grmStartTokenizer(tokenizer, pFileName, pStream);
    grmShaderGroup* const pGroup = LoadGroup(tokenizer);
    fiStreamBuf_Close(pStream);
    return pGroup;
}

/** grmShaderFactoryStandard::LoadGroup @ 0x820F74F8 | size: 0x148 */
grmShaderGroup* grmShaderFactoryStandard::LoadGroup(rage::fiAsciiTokenizer& tokenizer) {
    const bool hasBraces = (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "shadinggroup", 1) & 0xFF) != 0;
    if (hasBraces) {
        tokenizer.SkipToken("{");
    }
    if (fiAsciiTokenizer_CheckToken(&tokenizer, "Count", true)) {
        char count[8];
        tokenizer.GetToken(count, 1);
    }
    grmShaderGroup* const pGroup = CreateGroup();
    pGroup->Load(tokenizer);
    if (hasBraces) {
        tokenizer.SkipToken("}");
    }
    return pGroup;
}

/** grmShaderFactoryStandard::PlaceShaders @ 0x820F7190 | size: 0x100 */
void grmShaderFactoryStandard::PlaceShaders(const grcResourceMap& map, grmShader** ppShaders, int count) {
    for (int i = 0; i < count; ++i) {
        map.Fixup(ppShaders[i]);
        const uint32_t type = ppShaders[i]->GetType();
        if (type == grmShader::kBasic) {
            new (ppShaders[i]) grmShaderBasic(map);
        } else if (type == grmShader::kEffect) {
            new (ppShaders[i]) grmShaderFx(map);
        } else {
            nop_8240E6D0("Invalid type %d in grmShaderFactoryStandard::PlaceShaders", type);
        }
    }
}

/** grmShaderFactoryStandard::PlaceShaderGroup @ 0x820F7290 | size: 0x48 */
void grmShaderFactoryStandard::PlaceShaderGroup(const grcResourceMap& map, grmShaderGroup*& pGroup) {
    map.Fixup(pGroup);
    if (pGroup != nullptr) {
        new (pGroup) grmShaderGroup(map);
    }
}

static int32_t s_nextSlot = 0;    // @ 0x8271B5D0  for the next template of a preload list

/** grmShaderFactoryStandard::PreloadShaders @ 0x820F72D8 | size: 0x1B8 */
void grmShaderFactoryStandard::PreloadShaders(const char* pFolder, bool startsAtSecondSlot) {
    fiAssetManager_PushFolder(&g_assetManager, pFolder);
    if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, "preload", "list", 0, true)) {
        nop_8240E6D0("Preloading shaders from '%s'...", pFolder);
        if (startsAtSecondSlot) {
            s_nextSlot = 1;
        }
        rage::fiAsciiTokenizer tokenizer;
        grmStartTokenizer(tokenizer, pFolder, pStream);
        char name[0x80];
        while (tokenizer.GetToken(name, sizeof(name)) != 0) {
            char* const pExtension = strrchr(name, '.');
            if (pExtension == nullptr) {
                continue;
            }
            if (_stricmp(pExtension, ".shadert") == 0) {
                nop_8240E6D0(".shadert isn't supported any longer");
            }
            if (_stricmp(pExtension, ".fx") == 0 || _stricmp(pExtension, ".fx2") == 0) {
                *pExtension = '\0';
                grmLoadTemplate(s_nextSlot++, name);
            }
        }
        fiStreamBuf_Close(pStream);
    } else {
        nop_8240E6D0("preload.list file missing in '%s'", pFolder);
    }
    --g_assetManager.m_folderDepth;
}
