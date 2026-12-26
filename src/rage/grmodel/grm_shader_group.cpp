/**
 * grm_shader_group.cpp — The shaders of a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/grmodel/grm_shader_group.hpp"

#include <cstring>
#include <new>

#include "rage/fiDevice.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/fiAssetManager.hpp"

bool grmShaderGroup::s_createsTextureDictionary = false;
bool grmShaderGroup::s_keepsSources = false;

/** Constructor of a pointer that stays only if it is part of a resource being loaded. @ 0x820F3768 | size: 0x130 */
static void PlaceTextures(grcTextureDictionary*& pTextures) {
    if (grcResourceMap::IsLoading(pTextures)) {
        grcResourceMap::GetCurrent()->Fixup(pTextures);
        const grcResourceMap* const pMap = grcResourceMap::GetCurrent();
        if (pTextures != nullptr) {
            new (pTextures) grcTextureDictionary(*pMap);
        }
    } else {
        pTextures = nullptr;
    }
}

/** The same for a shader. @ 0x820F3898 | size: 0x148 */
static void PlaceShader(grmShader*& pShader) {
    if (grcResourceMap::IsLoading(pShader)) {
        grcResourceMap::GetCurrent()->Fixup(pShader);
        const grcResourceMap* const pMap = grcResourceMap::GetCurrent();
        // The original moves the pointer again, in a copy.
        grmShader* pCopy = pShader;
        g_pGrmShaderFactory->PlaceShaders(*pMap, &pCopy, 1);
    } else {
        pShader = nullptr;
    }
}

/** grmShaderGroup::grmShaderGroup @ 0x820F2160 | size: 0x78 */
grmShaderGroup::grmShaderGroup() {
    PlaceTextures(m_pTextures);
}

/**
 * grmShaderGroup::~grmShaderGroup @ 0x820F2228 | size: 0x118
 * The destructor of an array of names (atArray<ConstString>) is 0x820F3468 | size: 0xA0.
 */
grmShaderGroup::~grmShaderGroup() {
    for (int i = 0; i < m_shaders.GetCount(); ++i) {
        delete m_shaders[i];
    }
    delete m_pTextures;
}

/** grmShaderGroup::BindNamedTextures @ 0x820F3410 | size: 0x58 */
void grmShaderGroup::BindNamedTextures() {
    for (int i = 0; i < m_shaders.GetCount(); ++i) {
        m_shaders[i]->BindNamedTextures();
    }
}

/** grmShaderGroup::LookupVar @ 0x820F2340 | size: 0x150 (growing the array of arrays: 0x820F35C8) */
grmShaderGroupVar grmShaderGroup::LookupVar(const char* pName) {
    const int count = m_shaders.GetCount();
    FXLHANDLE* const pHandles = static_cast<FXLHANDLE*>(__builtin_alloca(count * sizeof(FXLHANDLE)));
    int foundCount = 0;
    for (int i = 0; i < count; ++i) {
        pHandles[i] = FXLEffect_GetParameterHandle(m_shaders[i]->m_effect.m_pEffect, pName);
        if (pHandles[i] != 0) {
            ++foundCount;
        }
    }
    if (foundCount == 0) {
        rage_DebugLog("Required grmShaderGroupVar '%s' not found.", pName);
        return 0;
    }

    atArray<FXLHANDLE>& var = m_vars.Append(16);
    var.Create(static_cast<uint16_t>(count));
    for (int i = 0; i < count; ++i) {
        var.Append() = pHandles[i];
    }
    return m_vars.GetCount();
}

/** grmShaderGroup::SetVar @ 0x820F2490 | size: 0x68 */
void grmShaderGroup::SetVar(grmShaderGroupVar var, float value) {
    const int count = m_shaders.GetCount();
    for (int i = 0; i < count; ++i) {
        if (const FXLHANDLE handle = m_vars[var - 1][i]) {
            m_shaders[i]->m_effect.SetVar(handle, value);
        }
    }
}

/** grmShaderGroup::SetVar @ 0x820F24F8 | size: 0x70 */
void grmShaderGroup::SetVar(grmShaderGroupVar var, const float (&value)[2]) {
    const int count = m_shaders.GetCount();
    for (int i = 0; i < count; ++i) {
        if (const FXLHANDLE handle = m_vars[var - 1][i]) {
            m_shaders[i]->m_effect.SetVar(handle, value);
        }
    }
}

/** grmShaderGroup::SetVar @ 0x820F2568 | size: 0x70 */
void grmShaderGroup::SetVar(grmShaderGroupVar var, const FXLConstant& value) {
    const int count = m_shaders.GetCount();
    for (int i = 0; i < count; ++i) {
        if (const FXLHANDLE handle = m_vars[var - 1][i]) {
            m_shaders[i]->m_effect.SetVar(handle, value);
        }
    }
}

static bool IsTextureFile(const char* pName) {
    const char* const pExtension = strrchr(pName, '.');
    return pExtension != nullptr && _stricmp(pExtension, ".dds") == 0;
}

/** Loads all textures of the current folder. Null if there are none. */
static grcTextureDictionary* LoadTexturesOfFolder() {
    char folder[0x100];
    fiFindData file;
    fiAssetManager_BuildPath(&g_assetManager, folder, sizeof(folder), "", "", 0);
    fiDevice* const pDevice = fiDevice::GetDevice(folder, true);
    int32_t search = pDevice->FindFileBegin(folder, &file);
    if (search == fiDevice::kInvalidHandle) {
        return nullptr;
    }
    int count = 0;
    do {
        if (IsTextureFile(file.m_name)) {
            ++count;
        }
    } while (pDevice->FindFileNext(search, &file));
    pDevice->FindFileEnd(search);
    if (count == 0) {
        return nullptr;
    }

    rage_DebugLog("Auto-creating tex dict with %d files...", count);
    grcTextureDictionary* const pTextures = new grcTextureDictionary(count);
    search = pDevice->FindFileBegin(folder, &file);
    if (search != fiDevice::kInvalidHandle) {
        do {
            if (IsTextureFile(file.m_name)) {
                pTextures->Add(file.m_name, g_pGrcTextureFactory->Create(file.m_name));
            }
        } while (pDevice->FindFileNext(search, &file));
        pDevice->FindFileEnd(search);
    }
    return pTextures;
}

/** Reads the rest of a block in braces, with a space after each word. */
static void ReadBlock(rage::fiBaseTokenizer& tokenizer, char (&text)[0x400]) {
    char word[0x100];
    int depth = 1;
    text[0] = '\0';
    while (tokenizer.GetToken(word, sizeof(word)) != 0) {
        if (strcmp(word, "{") == 0) {
            ++depth;
        } else if (strcmp(word, "}") == 0) {
            --depth;
        }
        if (depth == 0) {
            break;
        }
        grmAppendText(text, word);
        grmAppendText(text, " ");
    }
}

/** Replaces a file name by the text in the file. If it cannot be read, the name stays. */
static void ReadVarFile(char (&text)[0x400]) {
    fiStream* const pStream = fiStream_OpenAll(&g_assetManager, text, "sva", 0, true);
    if (pStream == nullptr) {
        return;
    }
    const int32_t size = pStream->m_pDevice->Size(pStream->m_handle);
    if (size > static_cast<int32_t>(sizeof(text)) - 1) {
        rage_DebugLog("Tuning data '%s' too long!", text);
        fiStream_Close(pStream);
        return;
    }
    fiStream_Read(pStream, text, size);
    text[size] = '\0';
    fiStream_Close(pStream);
}

/** grmShaderGroup::Load @ 0x820F25D8 | size: 0xA38 */
void grmShaderGroup::Load(rage::fiBaseTokenizer& tokenizer) {
    grcTextureDictionary* pOwnTextures = nullptr;
    if (g_pTextureDictionary == nullptr && s_createsTextureDictionary) {
        pOwnTextures = LoadTexturesOfFolder();
        if (pOwnTextures != nullptr) {
            m_pTextures = pOwnTextures;
            grcTextureDictionary::SetCurrent(pOwnTextures);
        }
    }

    const int count = tokenizer.MatchIntField("Shaders");
    m_shaders.Create(count);
    for (int i = 0; i < count; ++i) {
        PlaceShader(m_shaders[i]);
    }
    if (s_keepsSources) {
        m_sources.Create(count);
        m_varTexts.Create(count);
    }
    tokenizer.SkipToken("{");
    const int version = fiAsciiTokenizer_CheckToken(&tokenizer, "Vers:", true) ? tokenizer.GetInt() : 0;

    for (int i = 0; i < count; ++i) {
        char name[0x100];
        tokenizer.GetToken(name, sizeof(name));
        const char* pTemplateName = name;
        const char* pPresetName = nullptr;
        const size_t length = strlen(name);
        if (version > 0 && length > 4 && strcmp(name + length - 4, ".sps") == 0) {
            pTemplateName = nullptr;
            pPresetName = name;
        }

        char text[0x400];
        char* arguments[16];
        char* pText = text;
        int argumentCount = tokenizer.GetInt();
        for (int argument = 0; argument < argumentCount; ++argument) {
            arguments[argument] = pText;
            tokenizer.GetToken(pText, static_cast<int>(text + sizeof(text) - pText));
            if (argument == 0 && strcmp(pText, "{") == 0) {
                // The values follow here instead of in a file.
                argumentCount = -1;
                arguments[0] = reinterpret_cast<char*>(&tokenizer);
                break;
            }
            pText += strlen(pText) + 1;
        }

        if (s_keepsSources) {
            m_sources.Append() = pTemplateName != nullptr ? pTemplateName : pPresetName;
            if (argumentCount == -1) {
                ReadBlock(tokenizer, text);
            } else if (argumentCount != 0) {
                ReadVarFile(text);
            } else {
                text[0] = '\0';
            }
            m_varTexts.Append() = text;
            m_shaders.Append() = nullptr;
            continue;
        }

        const grmShaderPreset* pPreset = nullptr;
        if (pPresetName != nullptr) {
            pPreset = grmShaderPreset::Get(grmShaderPreset::Find(pPresetName));
            if (pPreset != nullptr) {
                pTemplateName = pPreset->m_pShader->GetTemplateName();
            }
        }
        grmShader* const pShader = g_pGrmShaderFactory->Create(pTemplateName, argumentCount, arguments);
        pShader->Load(pTemplateName, argumentCount, arguments, pPreset);
        int existing = 0;
        while (existing < m_shaders.GetCount() && m_shaders[existing] != pShader) {
            ++existing;
        }
        if (existing == m_shaders.GetCount()) {
            m_shaders.Append() = pShader;
        }
    }
    tokenizer.SkipToken("}");

    if (pOwnTextures != nullptr) {
        grcTextureDictionary::SetCurrent(nullptr);
    }
}

/** grmShaderGroup::grmShaderGroup @ 0x820F3010 | size: 0x400 */
grmShaderGroup::grmShaderGroup(const grcResourceMap& map)
    : m_shaders(map), m_sources(map), m_varTexts(map), m_vars(map) {
    PlaceTextures(m_pTextures);
    for (int i = 0; i < m_vars.GetCount(); ++i) {
        new (&m_vars[i]) atArray<FXLHANDLE>(map);
    }
    if (m_pTextures != nullptr) {
        grcTextureDictionary::SetCurrent(m_pTextures);
    }
    for (int i = 0; i < m_sources.GetCount(); ++i) {
        map.Fixup(m_sources[i].m_pText);
    }
    for (int i = 0; i < m_varTexts.GetCount(); ++i) {
        map.Fixup(m_varTexts[i].m_pText);
    }

    for (int i = 0; i < m_shaders.GetCount(); ++i) {
        if (m_shaders[i] != nullptr) {
            g_pGrmShaderFactory->PlaceShaders(map, &m_shaders[i], 1);
            continue;
        }
        // The text with the values is read as a file.
        char fileName[0x40];
        char* arguments[1] = {fileName};
        const char* const pText = m_varTexts[i].m_pText;
        rage_snprintf(fileName, sizeof(fileName), "memory:$%p,%d,%d:%s", pText, static_cast<int>(strlen(pText)), 0,
                  "tuningData");
        const char* pTemplateName = m_sources[i].m_pText;
        const grmShaderPreset* pPreset = nullptr;
        if (strstr(pTemplateName, ".sps") != nullptr) {
            pPreset = grmShaderPreset::Get(grmShaderPreset::Find(pTemplateName));
            if (pPreset != nullptr) {
                pTemplateName = pPreset->m_pShader->GetTemplateName();
            }
        }
        m_shaders[i] = g_pGrmShaderFactory->Create(pTemplateName, 1, arguments);
        m_shaders[i]->Load(pTemplateName, 1, arguments, pPreset);
    }
    if (m_pTextures != nullptr) {
        grcTextureDictionary::SetCurrent(nullptr);
    }
}
