/**
 * grm_shader_preset.cpp — Values that several shaders share (*.sps)
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "rage/fiDevice.hpp"
#include "rage/grmodel/grm_internal.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/fiAssetManager.hpp"

grmShaderPreset* g_shaderPresetArray = nullptr;
uint32_t         g_shaderPresetCapacity = 0;
int32_t          g_shaderPresetCount = 0;
const char*      g_shaderPresetFolder = nullptr;
int32_t          g_shaderPresetReserved = 0;
int32_t          g_shaderPresetReservedLast = 0;

/** grmShaderPreset::~grmShaderPreset @ 0x820F5710 | size: 0x88. The deleting destructor is at 0x820F5CE8. */
grmShaderPreset::~grmShaderPreset() {
    rage_free(m_pName);
    rage_free(m_pComment);
    delete m_pVars;
    delete m_pShader;
}

/** grmShaderPreset::Allocate @ 0x820F5BB0 | size: 0x138 */
void grmShaderPreset::Allocate(uint32_t count) {
    g_shaderPresetArray = new grmShaderPreset[count];
    g_shaderPresetCapacity = count;
    for (uint32_t i = 0; i < count; ++i) {
        g_shaderPresetArray[i].m_index = static_cast<int32_t>(i);
    }
    g_shaderPresetReserved = 0;
    g_shaderPresetReservedLast = 0;
}

void grmShaderPreset::Release() {
    delete[] g_shaderPresetArray;
    g_shaderPresetArray = nullptr;
    g_shaderPresetCount = 0;
    g_shaderPresetCapacity = 0;
    rage_free(const_cast<char*>(g_shaderPresetFolder));
    g_shaderPresetFolder = nullptr;
}

/** grmShaderPreset::Find @ 0x820F5FC0 | size: 0x80 */
int32_t grmShaderPreset::Find(const char* pName) {
    char name[0x400];
    phNormalizePath(name, pName, sizeof(name));
    for (int32_t i = 0; i < g_shaderPresetCount; ++i) {
        if (_stricmp(name, g_shaderPresetArray[i].m_pName) == 0) {
            return i;
        }
    }
    return -1;
}

/** Link to the parameter, or the last one if there is none. */
grmShaderVar** grmShaderPreset::FindVar(const char* pName) {
    grmShaderVar** ppVar = &m_pVars;
    while (*ppVar != nullptr && strcmp((*ppVar)->m_pName, pName) != 0) {
        ppVar = &(*ppVar)->m_pNext;
    }
    return ppVar;
}

/** grmShaderPreset::Load @ 0x820F5798 | size: 0x418 */
bool grmShaderPreset::Load(const char* pName) {
    if (pName != nullptr) {
        m_pName = rage_strDuplicate(pName);
        phNormalizePath(m_pName, m_pName, static_cast<int>(strlen(m_pName) + 1));
    }
    char path[0x100];
    if (g_shaderPresetFolder != nullptr) {
        rage_snprintf(path, sizeof(path), "%s/%s", g_shaderPresetFolder, m_pName);
    } else {
        rage_snprintf(path, sizeof(path), "%s", m_pName);
    }
    fiStream* const pStream = fiStream_OpenAll(&g_assetManager, path, "sps", 0, true);
    if (pStream == nullptr) {
        if (pName != nullptr) {
            rage_DebugLog("Couldn't open preset %s", pName);
        }
        return false;
    }

    rage::fiAsciiTokenizer tokenizer;
    grmStartTokenizer(tokenizer, path, pStream);
    char word[0x80];
    while (tokenizer.GetToken(word, sizeof(word)) != 0) {
        if (strcmp(word, "shader") == 0) {
            tokenizer.GetToken(word, sizeof(word));
            if (m_pShader == nullptr) {
                m_pShader = g_pGrmShaderFactory->Create(word, 0, nullptr);
                if (!m_pShader->Load(word, 0, nullptr, nullptr)) {
                    delete m_pShader;
                    m_pShader = nullptr;
                    fiStream_Close(pStream);
                    rage_free(m_pComment);
                    return false;
                }
            }
        } else if (strcmp(word, "comment") == 0) {
            rage_free(m_pComment);
            while (tokenizer.ReadLine(word, sizeof(word), '\n', true) == 0) {
            }
            m_pComment = rage_strDuplicate(word);
        } else {
            grmShaderVar** const ppVar = FindVar(word);
            if (*ppVar == nullptr) {
                *ppVar = new grmShaderVar;
                (*ppVar)->SetName(word);
            }
            char brace[0x40];
            brace[0] = '\0';
            tokenizer.GetToken(brace, sizeof(brace));
            (*ppVar)->Load(tokenizer, true);
            if ((*ppVar)->m_type == grcEffect::kTexture) {
                // Presets have no textures.
                grmShaderVar* const pNext = (*ppVar)->m_pNext;
                (*ppVar)->m_pNext = nullptr;
                delete *ppVar;
                *ppVar = pNext;
            }
            brace[0] = '\0';
            tokenizer.GetToken(brace, sizeof(brace));
        }
    }
    fiStream_Close(pStream);
    AddMissingVars();
    return true;
}

/** grmShaderPreset::AddMissingVars @ 0x820F6040 | size: 0x1D0 */
void grmShaderPreset::AddMissingVars() {
    if (m_pShader == nullptr || m_pShader->GetType() == grmShader::kBasic) {
        return;
    }
    const int count = m_pShader->GetVarCount();
    grmShaderVar** ppEnd = &m_pVars;
    while (*ppEnd != nullptr) {
        ppEnd = &(*ppEnd)->m_pNext;
    }
    for (int i = 0; i < count; ++i) {
        grmShaderVarDesc desc;
        m_pShader->GetVarDesc(i, desc);
        if (*FindVar(desc.m_pName) == nullptr) {
            *ppEnd = new grmShaderVar;
            (*ppEnd)->SetName(desc.m_pName);
            (*ppEnd)->ReadFrom(m_pShader->m_effect);
            ppEnd = &(*ppEnd)->m_pNext;
        }
    }
}

static char       s_path[0x200];    // @ 0x8271B2B8  in a nested call of LoadFolder also its argument
static fiFindData s_findData;       // @ 0x8271B4B8

/** grmShaderPreset::LoadFolder @ 0x820F5D88 | size: 0x238 */
void grmShaderPreset::LoadFolder(const char* pPath, int prefixLength) {
    fiDevice* const pDevice = fiDevice::GetDevice(pPath, true);
    const size_t pathLength = strlen(pPath);
    if (pDevice == nullptr) {
        rage_DebugLog("No device returned for %s", s_path);
        return;
    }
    int32_t search = pDevice->FindFileBegin(pPath, &s_findData);
    if (search == fiDevice::kInvalidHandle) {
        return;
    }
    // A nested call overwrites the search, which then starts again and skips what is done.
    int lastDone = -1;
    int position = 0;
    do {
        if (position++ <= lastDone) {
            continue;
        }
        ++lastDone;
        if ((s_findData.m_attributes & fiFindData::kDirectory) != 0) {
            if (s_findData.m_name[0] == '.') {
                continue;
            }
            rage_snprintf(s_path, sizeof(s_path), "%s/%s", pPath, s_findData.m_name);
            pDevice->FindFileEnd(search);
            LoadFolder(s_path, prefixLength);
            s_path[pathLength] = '\0';
            search = pDevice->FindFileBegin(s_path, &s_findData);
            position = 1;
        } else {
            const char* const pExtension = strrchr(s_findData.m_name, '.');
            if (pExtension != nullptr && strcmp(pExtension, ".sps") == 0) {
                rage_snprintf(s_path, sizeof(s_path), "%s/%s", pPath, s_findData.m_name);
                g_shaderPresetArray[g_shaderPresetCount++].Load(s_path + prefixLength);
                s_path[pathLength] = '\0';
            }
        }
    } while (pDevice->FindFileNext(search, &s_findData));
    pDevice->FindFileEnd(search);
}
