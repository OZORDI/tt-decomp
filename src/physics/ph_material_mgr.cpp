/**
 * ph_material_mgr.cpp — surface materials: the list, its files and their text format
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_material_mgr.hpp"

#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiDevice.hpp"

extern "C" void rage_DebugLog(const char* format, ...);              // @ 0x8240E6D0
extern "C" int _stricmp(const char* left, const char* right);       // @ 0x82433A40
void phNormalizePath(char* out, const char* path, int size);        // @ 0x820F0908
void fiAsciiTokenizer_SkipBlock(void* tokenizer);                   // @ 0x822E5CC8
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);          // @ 0x822E5908
bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);     // @ 0x822E59C8

namespace {

constexpr int kNameSize = 32;
constexpr char kExtension[] = "mtl";

bool HasExtension(const char* fileName) {
    const char* const dot = strrchr(fileName, '.');
    return dot != nullptr && _stricmp(dot + 1, kExtension) == 0;
}

void SaveFloat(rage::fiAsciiTokenizer& tokenizer, const char* label, float value) {
    tokenizer.WriteString(label);
    tokenizer.WriteFloat(value);
    tokenizer.WriteString("\n");
}

void SaveInt(rage::fiAsciiTokenizer& tokenizer, const char* label, int value) {
    tokenizer.WriteString(label);
    tokenizer.WriteInt(value);
    tokenizer.WriteString("\n");
}

/** The value may be missing. */
void LoadFloat(rage::fiAsciiTokenizer& tokenizer, const char* label, float& value) {
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, label, 1)) {
        value = tokenizer.GetFloat();
    }
}

/** The number of an effect, or "none". It may be missing. */
void LoadEffect(rage::fiAsciiTokenizer& tokenizer, const char* label, int16_t& effect) {
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, label, 1) &&
        !fiAsciiTokenizer_CheckToken(&tokenizer, "none", true)) {
        effect = static_cast<int16_t>(tokenizer.GetInt());
    }
}

}  // namespace

// ── pongSurface ──────────────────────────────────────────────────────────────────────────────────

/** pongSurface::Load @ 0x82243EA8 | size: 0xD0 */
void pongSurface::Load(rage::fiAsciiTokenizer& tokenizer) {
    rage::phSurface::Load(tokenizer);
    LoadEffect(tokenizer, "effect:", m_effect);
    LoadEffect(tokenizer, "SndFx:", m_soundEffect);
}

/** pongSurface::Save @ 0x82243F78 | size: 0xC8 */
void pongSurface::Save(rage::fiAsciiTokenizer& tokenizer) const {
    rage::phSurface::Save(tokenizer);
    SaveInt(tokenizer, "\teffect: ", m_effect);
    SaveInt(tokenizer, "\tSndFx: ", m_soundEffect);
}

namespace rage {

// ── phMaterial ───────────────────────────────────────────────────────────────────────────────────

/** phMaterial::Load @ 0x82410B68 | size: 0x90 (was atSingleton_0B68_p46). The two labels are not checked. */
void phMaterial::Load(fiAsciiTokenizer& tokenizer) {
    char label[0x40];
    label[0] = '\0';
    tokenizer.GetToken(label, sizeof(label));
    m_elasticity = tokenizer.GetFloat();
    label[0] = '\0';
    tokenizer.GetToken(label, sizeof(label));
    m_friction = tokenizer.GetFloat();
}

/** phMaterial::Save @ 0x82410BF8 | size: 0xC0 (was pongSurface_0BF8_2hr) */
void phMaterial::Save(fiAsciiTokenizer& tokenizer) const {
    SaveFloat(tokenizer, "\telasticity: ", m_elasticity);
    SaveFloat(tokenizer, "\tfriction: ", m_friction);
}

// ── phSurface ────────────────────────────────────────────────────────────────────────────────────

/** phSurface::Load @ 0x82410CB8 | size: 0x1F8 (was ph_0CB8). The values have a fixed order. */
void phSurface::Load(fiAsciiTokenizer& tokenizer) {
    phMaterial::Load(tokenizer);
    LoadFloat(tokenizer, "grip:", m_grip);
    LoadFloat(tokenizer, "drag:", m_drag);
    LoadFloat(tokenizer, "width:", m_width);
    LoadFloat(tokenizer, "height:", m_height);
    LoadFloat(tokenizer, "depth:", m_depth);
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "ptxindex:", 1)) {
        m_ptxIndex[0] = static_cast<int16_t>(tokenizer.GetInt());
        m_ptxIndex[1] = static_cast<int16_t>(tokenizer.GetInt());
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "ptxthreshold:", 1)) {
        m_ptxThreshold[0] = tokenizer.GetFloat();
        m_ptxThreshold[1] = tokenizer.GetFloat();
    }
}

/** phSurface::Save @ 0x82410EB0 | size: 0x2B8 (was pongSurface_0EB0_fw) */
void phSurface::Save(fiAsciiTokenizer& tokenizer) const {
    phMaterial::Save(tokenizer);
    SaveFloat(tokenizer, "\tgrip: ", m_grip);
    SaveFloat(tokenizer, "\tdrag: ", m_drag);
    SaveFloat(tokenizer, "\twidth: ", m_width);
    SaveFloat(tokenizer, "\theight: ", m_height);
    SaveFloat(tokenizer, "\tdepth: ", m_depth);

    tokenizer.WriteString("\tptxindex: ");
    tokenizer.WriteInt(m_ptxIndex[0]);
    tokenizer.WriteStringPadded(" ", 0);
    tokenizer.WriteInt(m_ptxIndex[1]);
    tokenizer.WriteString("\n");

    tokenizer.WriteString("\tptxthreshold: ");
    tokenizer.WriteFloat(m_ptxThreshold[0]);
    tokenizer.WriteStringPadded(" ", 0);
    tokenizer.WriteFloat(m_ptxThreshold[1]);
    tokenizer.WriteString("\n");
}

// ── phMaterialMgr ────────────────────────────────────────────────────────────────────────────────

/** phMaterialMgr::~phMaterialMgr @ 0x82228BE8 | size: 0x70 */
phMaterialMgr::~phMaterialMgr() {
    rage_free(m_pFolder);
}

/** phMaterialMgr::GetMaterialName @ 0x82410900 | size: 0xA0. The text has at most `size` bytes with its end. */
void phMaterialMgr::GetMaterialName(int32_t id, char* out, int size) const {
    const char* name = GetMaterial(id).m_pName;
    for (int remaining = size - 1; remaining > 0 && *name != '\0'; --remaining) {
        *out++ = *name++;
    }
    *out = '\0';
}

/**
 * phMaterialMgr::LoadMaterial @ 0x824109A0 | size: 0x150
 *
 * Reads "[type: T] [mtl NAME] { [version: V] ... }". The name and the version
 * are not used; the rest of the block is skipped.
 */
void phMaterialMgr::LoadMaterial(phMaterial& material, fiAsciiTokenizer& tokenizer) const {
    char type[16];
    char token[kNameSize];
    char name[0x40];
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "type:", 1)) {
        // One byte is too few for a type name; the value is not used.
        tokenizer.GetToken(type, 1);
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, kExtension, 0)) {     // the token stays
        name[0] = '\0';
        tokenizer.GetToken(name, sizeof(name));
        tokenizer.GetToken(token, sizeof(token));
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "{", 1)) {
        if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "version:", 1)) {
            tokenizer.GetToken(token, sizeof(token));
        }
        material.Load(tokenizer);
        fiAsciiTokenizer_SkipBlock(&tokenizer);
    }
}

/** phMaterialMgr::SaveMaterial @ 0x82410AF0 | size: 0x78. A block without the name. */
void phMaterialMgr::SaveMaterial(const phMaterial& material, fiAsciiTokenizer& tokenizer) const {
    tokenizer.WriteBlockOpen();
    material.Save(tokenizer);
    tokenizer.WriteBlockClose();
}

// ── phMaterialMgrImpl ────────────────────────────────────────────────────────────────────────────

void phMaterialMgrImpl::Create() {
    g_pMaterialMgr = new phMaterialMgrImpl;
}

/** phMaterialMgrImpl::Destroy @ 0x8222A460 | size: 0x48 */
void phMaterialMgrImpl::Destroy() {
    delete this;
    g_pMaterialMgr = nullptr;
}

/** Makes room for a number of materials besides the default one. The array is created @ 0x8222A838 */
void phMaterialMgrImpl::Reserve(int count) {
    m_byName.Rehash(atHashMap_ChooseBucketCount(static_cast<uint16_t>(count)));
    m_materials.Create(static_cast<uint16_t>(count));
}

bool phMaterialMgrImpl::IsDefaultName(const char* name) const {
    return strcmp(name, m_default.m_pName) == 0;
}

/** Fills the default material or a new one. @ 0x8222AA18 | size: 0xE0 (was phMaterialMgrImpl_AA18_wrh) */
void phMaterialMgrImpl::LoadFile(fiStreamBuf* pStream, const char* name) {
    fiAsciiTokenizer tokenizer;
    tokenizer.Start(name, pStream);
    LoadMaterial(_stricmp(name, "default") == 0 ? m_default : AddMaterial(name), tokenizer);
}

/**
 * phMaterialMgrImpl::Load @ 0x8222A040 | size: 0x420
 *
 * Loads the materials that "materials.list" names, or without that file every
 * .mtl file of the folder.
 */
void phMaterialMgrImpl::Load(int extraCount) {
    char folder[0x100];
    fiAssetManager_BuildPath(&g_assetManager, folder, sizeof(folder), "", "", 0);
    const int folderLength = static_cast<int>(strlen(folder));
    if (folderLength > 0 && folder[folderLength - 1] == '.') {
        folder[folderLength - 1] = '\0';
    }
    char* const folderCopy = rage_strDuplicate(folder);
    rage_free(m_pFolder);
    m_pFolder = folderCopy;

    int count = extraCount;
    if (fiStreamBuf* const pList = fiStreamBuf_OpenAll(&g_assetManager, "materials", "list", 1, true)) {
        fiAsciiTokenizer tokenizer;
        char name[kNameSize];
        tokenizer.Start("materials", pList);
        while (tokenizer.GetToken(name, sizeof(name)) != 0) {
            ++count;
        }
        Reserve(count);

        fiStreamBuf_Reset(pList, 0);
        tokenizer.Start("materials", pList);
        while (tokenizer.GetToken(name, sizeof(name)) != 0) {
            if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, name, kExtension, 0, true)) {
                LoadFile(pStream, name);
                fiStreamBuf_Close(pStream);
            } else {
                rage_DebugLog("Material file %s.mtl in materials.list but not found in the directory.", name);
            }
        }
        fiStreamBuf_Close(pList);
        return;
    }

    fiDevice* const pDevice = fiDevice::GetDevice(folder, true);
    fiFindData file;
    int32_t search = fiDevice::kInvalidHandle;
    if (pDevice != nullptr) {
        search = pDevice->FindFileBegin(folder, &file);
    }
    if (search == fiDevice::kInvalidHandle) {
        Reserve(count);
        return;
    }
    do {
        if (HasExtension(file.m_name)) {
            ++count;
        }
    } while (pDevice->FindFileNext(search, &file));
    pDevice->FindFileEnd(search);
    Reserve(count);

    // Files of other kinds are tried here too, although they were not counted.
    search = pDevice->FindFileBegin(folder, &file);
    do {
        if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, file.m_name, kExtension, 1, true)) {
            char name[0x100];
            const int length = static_cast<int>(strlen(file.m_name)) - 4;   // without ".mtl"
            strncpy(name, file.m_name, length);
            name[length] = '\0';
            LoadFile(pStream, name);
            fiStreamBuf_Close(pStream);
        }
    } while (pDevice->FindFileNext(search, &file));
    pDevice->FindFileEnd(search);
}

/** phMaterialMgrImpl::FindMaterial @ 0x8222A4B8 | size: 0x98 */
const phMaterial& phMaterialMgrImpl::FindMaterial(const char* name) const {
    char key[kNameSize];
    phNormalizePath(key, name, sizeof(key));
    if (!IsDefaultName(key)) {
        if (pongSurface* const* const ppMaterial = m_byName.Find(key)) {
            return **ppMaterial;
        }
    }
    return m_default;
}

/** phMaterialMgrImpl::GetMaterialId @ 0x8222A550 | size: 0x68. The place behind the last one passes too. */
int32_t phMaterialMgrImpl::GetMaterialId(const phMaterial& material) const {
    const int32_t count = m_materials.GetCount();
    if (&material == &m_default || count == 0) {
        return 0;
    }
    const intptr_t offset = reinterpret_cast<intptr_t>(&material) - reinterpret_cast<intptr_t>(m_materials.begin());
    const int32_t index = static_cast<int32_t>(offset / static_cast<intptr_t>(sizeof(pongSurface)));
    return index >= 0 && index <= count ? index + 1 : kInvalidId;
}

/** phMaterialMgrImpl::AddMaterial @ 0x8222A5C0 | size: 0x80 */
phMaterial& phMaterialMgrImpl::AddMaterial(const char* name) {
    pongSurface& material = m_materials.Append();
    char key[kNameSize];
    phNormalizePath(key, name, sizeof(key));
    material.m_pName = m_byName.Insert(key, &material)->m_key;      // 0x821E7550
    return material;
}

/** phMaterialMgrImpl::GetMaterialImpl @ 0x8222A640 | size: 0x30 */
const phMaterial& phMaterialMgrImpl::GetMaterialImpl(int32_t id) const {
    return id > 0 && id <= m_materials.GetCount() ? m_materials[id - 1] : m_default;
}

/** phMaterialMgrImpl::FindMaterialIdImpl @ 0x8222A670 | size: 0xC8 */
int32_t phMaterialMgrImpl::FindMaterialIdImpl(const char* name) const {
    char key[kNameSize];
    phNormalizePath(key, name, sizeof(key));
    if (IsDefaultName(key)) {
        return 0;
    }
    pongSurface* const* const ppMaterial = m_byName.Find(key);
    return ppMaterial != nullptr ? GetMaterialId(**ppMaterial) : kInvalidId;
}

}  // namespace rage
