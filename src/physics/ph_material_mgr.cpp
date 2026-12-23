/**
 * ph_material_mgr.cpp — surface materials: the list, its files and their text format.
 *
 * Covers rage::phMaterial, pongSurface (which adds two effect numbers), and
 * rage::phMaterialMgr with its only implementation.
 */

#include "ph_material_mgr.hpp"
#include "ph_tokenizer.hpp"

extern "C" {
void*    rage_Alloc(uint32_t size);                               // @ 0x820DEC88
void     rage_free(void* memory);                                 // @ 0x820C00C0
char*    rage_strDuplicate(const char* text);                     // @ 0x820C29E0
void     nop_8240E6D0(const char* format, ...);                   // @ 0x8240E6D0
void     atHashMap_Clear(void* map);                              // @ 0x8234C0E0
void*    atHashMap_Find(void* map, const void* key);              // @ 0x8234C208
void     atHashMap_Rehash(void* map, uint16_t bucketCount);       // @ 0x8241D940
uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);        // @ 0x8223A710
/** Returns the new entry, which begins with the address of its copy of the key. */
void*    atHashMap_InsertPointer(void* map, const char* key, const uint32_t* value);  // @ 0x821E7550
void*    fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                             int unknown2);                       // @ 0x822E3040
int      fiStreamBuf_Reset(void* stream, int position);           // @ 0x822E3AC8
int      fiStreamBuf_Close(void* stream);                         // @ 0x822E3B38
void*    fiDevice_GetDevice(const char* path, int isReadOnly);    // @ 0x822E12A0
int      _stricmp(const char* left, const char* right);           // @ 0x82433A40
}
struct fiAssetManager;
extern fiAssetManager g_assetManager;                             // @ 0x825D0080
void fiAssetManager_BuildPath(fiAssetManager* manager, char* path, int pathSize, const char* name,
                              const char* extension, int root);   // @ 0x822E2B50

void phNormalizePath(char* out, const char* path, int size);      // @ 0x820F0908
void fiAsciiTokenizer_SkipBlock(void* tokenizer);                 // @ 0x822E5CC8

namespace {

constexpr uint32_t VTABLE_DAT_BASE = 0x820276C4;
constexpr uint32_t VTABLE_MATERIAL_MGR = 0x8204EA3C;
constexpr uint32_t VTABLE_MATERIAL_MGR_IMPL = 0x8204EAEC;
constexpr uint32_t VTABLE_PONG_SURFACE = 0x8204F70C;

constexpr int     kNameSize = 32;
constexpr char    kExtension[] = "mtl";
constexpr int32_t kInvalidMaterial = -1;

/** Entry of a folder, filled in by the file device. */
struct FolderEntry {
    char    m_name[0x100];
    uint8_t m_unk100[0x20];
};

inline phMaterialMgrLayout* Layout(void* self) {
    return static_cast<phMaterialMgrLayout*>(self);
}

inline phMaterialLayout* Elements(const phMaterialMgrLayout* mgr) {
    return phGuestPtr<phMaterialLayout>(mgr->m_materials.m_pElements);
}

bool IsDefaultName(const phMaterialMgrLayout* mgr, const char* name) {
    return strcmp(name, phGuestPtr<const char>(mgr->m_default.m_pName)) == 0;
}

bool HasExtension(const char* fileName) {
    const char* dot = strrchr(fileName, '.');
    return dot != nullptr && _stricmp(dot + 1, kExtension) == 0;
}

inline void PutText(void* tokenizer, const char* text) {
    phGuestVCall<37>(tokenizer, text);
}

/** Writes `text` followed by a number of tabs. */
inline void PutTextAndTabs(void* tokenizer, const char* text, int tabCount) {
    phGuestVCall<36>(tokenizer, text, tabCount);
}

inline void PutInt(void* tokenizer, int value) {
    phGuestVCall<35>(tokenizer, value);
}

inline void PutFloat(void* tokenizer, float value) {
    phGuestVCall<34>(tokenizer, value);
}

inline void SaveFloat(void* tokenizer, const char* label, float value) {
    PutText(tokenizer, label);
    PutFloat(tokenizer, value);
    PutText(tokenizer, "\n");
}

inline void LoadOptionalFloat(void* tokenizer, const char* label, float* value) {
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, label, 1)) {
        *value = phTokenizer_GetFloat(tokenizer);
    }
}

} // namespace

// =============================================================================
// Materials
// =============================================================================

/** phMaterial::Load (atSingleton_0B68_p46) @ 0x82410B68 | size: 0x90 — the two labels are not checked */
void phMaterial_Load(void* self, void* tokenizer) {
    phMaterialLayout* material = static_cast<phMaterialLayout*>(self);
    char label[0x40];
    label[0] = '\0';
    phTokenizer_GetToken(tokenizer, label, sizeof label);
    material->m_elasticity = phTokenizer_GetFloat(tokenizer);
    label[0] = '\0';
    phTokenizer_GetToken(tokenizer, label, sizeof label);
    material->m_friction = phTokenizer_GetFloat(tokenizer);
}

/** phMaterial::Save (pongSurface_0BF8_2hr) @ 0x82410BF8 | size: 0xC0 */
void phMaterial_Save(const void* self, void* tokenizer) {
    const phMaterialLayout* material = static_cast<const phMaterialLayout*>(self);
    SaveFloat(tokenizer, "\telasticity: ", material->m_elasticity);
    SaveFloat(tokenizer, "\tfriction: ", material->m_friction);
}

/** ph_0CB8 @ 0x82410CB8 | size: 0x1F8 — the values after the first two are optional, but have a fixed order */
void phMaterialEx_Load(void* self, void* tokenizer) {
    phMaterialLayout* material = static_cast<phMaterialLayout*>(self);
    phMaterial_Load(self, tokenizer);
    LoadOptionalFloat(tokenizer, "grip:", &material->m_grip);
    LoadOptionalFloat(tokenizer, "drag:", &material->m_drag);
    LoadOptionalFloat(tokenizer, "width:", &material->m_width);
    LoadOptionalFloat(tokenizer, "height:", &material->m_height);
    LoadOptionalFloat(tokenizer, "depth:", &material->m_depth);
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "ptxindex:", 1)) {
        material->m_ptxIndex[0] = static_cast<int16_t>(phTokenizer_GetInt(tokenizer));
        material->m_ptxIndex[1] = static_cast<int16_t>(phTokenizer_GetInt(tokenizer));
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "ptxthreshold:", 1)) {
        material->m_ptxThreshold[0] = phTokenizer_GetFloat(tokenizer);
        material->m_ptxThreshold[1] = phTokenizer_GetFloat(tokenizer);
    }
}

/** pongSurface_0EB0_fw @ 0x82410EB0 | size: 0x2B8 */
void phMaterialEx_Save(const void* self, void* tokenizer) {
    const phMaterialLayout* material = static_cast<const phMaterialLayout*>(self);
    phMaterial_Save(self, tokenizer);
    SaveFloat(tokenizer, "\tgrip: ", material->m_grip);
    SaveFloat(tokenizer, "\tdrag: ", material->m_drag);
    SaveFloat(tokenizer, "\twidth: ", material->m_width);
    SaveFloat(tokenizer, "\theight: ", material->m_height);
    SaveFloat(tokenizer, "\tdepth: ", material->m_depth);

    PutText(tokenizer, "\tptxindex: ");
    PutInt(tokenizer, material->m_ptxIndex[0]);
    PutTextAndTabs(tokenizer, " ", 0);
    PutInt(tokenizer, material->m_ptxIndex[1]);
    PutText(tokenizer, "\n");

    PutText(tokenizer, "\tptxthreshold: ");
    PutFloat(tokenizer, material->m_ptxThreshold[0]);
    PutTextAndTabs(tokenizer, " ", 0);
    PutFloat(tokenizer, material->m_ptxThreshold[1]);
    PutText(tokenizer, "\n");
}

/** The default values of a new pongSurface. */
static inline void InitPongSurface(phMaterialLayout* material) {
    material->m_pVtable = VTABLE_PONG_SURFACE;
    material->m_unk04 = 2;
    material->m_pName = phGuestAddress("default");
    material->m_friction = 0.5f;
    material->m_elasticity = 0.1f;
    material->m_grip = 1.0f;
    material->m_drag = 0.0f;
    material->m_width = 1.0f;
    material->m_height = 0.0f;
    material->m_depth = 0.0f;
    material->m_ptxIndex[0] = -1;
    material->m_ptxIndex[1] = -1;
    material->m_ptxThreshold[0] = 0.25f;  // @ 0x825C8080, writable
    material->m_ptxThreshold[1] = 0.5f;
    material->m_effect = -1;
    material->m_soundEffect = -1;
    material->m_unk38 = 0;
}

/** pongSurface::pongSurface (grcDisplay_Create) @ 0x82243E20 | size: 0x88 */
extern "C" phMaterialLayout* pongSurface_Construct(phMaterialLayout* material) {
    InitPongSurface(material);
    return material;
}

/** pongSurface slot 0 @ 0x8222A960 | size: 0xB8 — flag 1 frees the memory, flag 2 is for a whole array */
void* pongSurface_Delete(void* self, uint32_t flags) {
    phMaterialLayout* material = static_cast<phMaterialLayout*>(self);
    if ((flags & 2) != 0) {
        uint32_t* const block = static_cast<uint32_t*>(self) - 1;  // the element count
        for (int32_t i = static_cast<int32_t>(*block) - 1; i >= 0; i--) {
            material[i].m_pVtable = VTABLE_DAT_BASE;
        }
        if ((flags & 1) != 0) {
            rage_free(block);
        }
        return block;
    }
    material->m_pVtable = VTABLE_DAT_BASE;
    if ((flags & 1) != 0) {
        rage_free(material);
    }
    return material;
}

/** pongSurface slot 1 @ 0x82243EA8 | size: 0xD0 */
void pongSurface_Load(void* self, void* tokenizer) {
    phMaterialLayout* material = static_cast<phMaterialLayout*>(self);
    phMaterialEx_Load(self, tokenizer);
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "effect:", 1) &&
        !fiAsciiTokenizer_CheckToken(tokenizer, "none", true)) {
        material->m_effect = static_cast<int16_t>(phTokenizer_GetInt(tokenizer));
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "SndFx:", 1) &&
        !fiAsciiTokenizer_CheckToken(tokenizer, "none", true)) {
        material->m_soundEffect = static_cast<int16_t>(phTokenizer_GetInt(tokenizer));
    }
}

/** pongSurface slot 2 @ 0x82243F78 | size: 0xC8 */
void pongSurface_Save(const void* self, void* tokenizer) {
    const phMaterialLayout* material = static_cast<const phMaterialLayout*>(self);
    phMaterialEx_Save(self, tokenizer);
    PutText(tokenizer, "\teffect: ");
    PutInt(tokenizer, material->m_effect);
    PutText(tokenizer, "\n");
    PutText(tokenizer, "\tSndFx: ");
    PutInt(tokenizer, material->m_soundEffect);
    PutText(tokenizer, "\n");
}

// =============================================================================
// phMaterialMgr: what every material list has
// =============================================================================

/** Slot 0 @ 0x82228BE8 | size: 0x70 */
void phMaterialMgr_Delete(void* self, uint32_t flags) {
    phMaterialMgrLayout* mgr = Layout(self);
    mgr->m_pVtable = VTABLE_MATERIAL_MGR;
    rage_free(phGuestPtr<void>(mgr->m_pFolder));
    mgr->m_pVtable = VTABLE_DAT_BASE;
    if ((flags & 1) != 0) {
        rage_free(mgr);
    }
}

/** Slot 7 @ 0x82410900 | size: 0xA0 — copies the name of a material, at most `size` bytes with the end */
void phMaterialMgr_GetMaterialName(void* self, int32_t id, char* out, int size) {
    const phMaterialLayout* material = phGuestPtr<phMaterialLayout>(phGuestVCall<5, uint32_t>(self, id));
    const char* name = phGuestPtr<const char>(material->m_pName);
    for (int remaining = size - 1; remaining > 0 && *name != '\0'; remaining--) {
        *out++ = *name++;
    }
    *out = '\0';
}

/**
 * Slot 14 @ 0x824109A0 | size: 0x150
 *
 * Reads "[type: T] [mtl NAME] { [version: V] ... }" into a material. The name
 * and the version are not used; the rest of the block is skipped.
 */
void phMaterialMgr_LoadMaterial(void* /*self*/, void* material, void* tokenizer) {
    char type[16];
    char token[kNameSize];
    char name[0x40];
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "type:", 1)) {
        // One byte is too few for a type name; the value is not used.
        phTokenizer_GetToken(tokenizer, type, 1);
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, kExtension, 0)) {  // the token stays
        name[0] = '\0';
        phTokenizer_GetToken(tokenizer, name, sizeof name);
        phTokenizer_GetToken(tokenizer, token, sizeof token);
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "{", 1)) {
        if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "version:", 1)) {
            phTokenizer_GetToken(tokenizer, token, sizeof token);
        }
        phGuestVCall<1>(material, tokenizer);
        fiAsciiTokenizer_SkipBlock(tokenizer);
    }
}

/** Slot 15 @ 0x82410AF0 | size: 0x78 — writes the material as a block, without its name */
void phMaterialMgr_SaveMaterial(void* /*self*/, void* material, void* tokenizer) {
    phGuestVCall<26>(tokenizer);
    phGuestVCall<2>(material, tokenizer);
    phGuestVCall<27>(tokenizer);
}

// =============================================================================
// phMaterialMgrImpl: the list of pongSurfaces
// =============================================================================

/** Makes `capacity` default materials; the count is left alone. @ 0x8222A838 | size: 0x128 */
void phMaterialArray_Allocate(phMaterialArray* array, int capacity) {
    phMaterialLayout* materials = nullptr;
    if (capacity != 0) {
        constexpr uint32_t kMaxCount = 0xFFFFFFFFu / sizeof(phMaterialLayout);
        const uint32_t count = static_cast<uint32_t>(capacity);
        uint32_t size = count <= kMaxCount ? count * static_cast<uint32_t>(sizeof(phMaterialLayout)) : 0xFFFFFFFFu;
        size = size <= 0xFFFFFFFBu ? size + 4 : 0xFFFFFFFFu;
        uint32_t* const block = static_cast<uint32_t*>(rage_Alloc(size));
        if (block != nullptr) {
            *block = count;
            materials = reinterpret_cast<phMaterialLayout*>(block + 1);
            for (int i = 0; i < capacity; i++) {
                InitPongSurface(&materials[i]);
            }
        }
    }
    array->m_capacity = static_cast<uint16_t>(capacity);
    array->m_pElements = phGuestAddress(materials);
}

/** phMaterialMgrImpl::~phMaterialMgrImpl (rage_A738) @ 0x8222A738 | size: 0xB0 */
void phMaterialMgrImpl_Destroy(void* self) {
    phMaterialMgrLayout* mgr = Layout(self);
    mgr->m_pVtable = VTABLE_MATERIAL_MGR_IMPL;
    if (mgr->m_materials.m_capacity != 0 && mgr->m_materials.m_pElements != 0) {
        uint32_t* const block = phGuestPtr<uint32_t>(mgr->m_materials.m_pElements) - 1;
        if (*block != 0) {
            phGuestVCall<0>(block + 1, 3);
        } else {
            rage_free(block);
        }
    }
    atHashMap_Clear(&mgr->m_byName);
    mgr->m_default.m_pVtable = VTABLE_DAT_BASE;
    mgr->m_pVtable = VTABLE_MATERIAL_MGR;
    rage_free(phGuestPtr<void>(mgr->m_pFolder));
    mgr->m_pVtable = VTABLE_DAT_BASE;
}

/** Slot 0 @ 0x8222A7E8 | size: 0x50 */
void phMaterialMgrImpl_Delete(void* self, uint32_t flags) {
    phMaterialMgrImpl_Destroy(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
}

/** Fills the default material or a new one from an open file. @ 0x8222AA18 | size: 0xE0 (phMaterialMgrImpl_AA18_wrh) */
void phMaterialMgrImpl_LoadFile(void* self, void* stream, const char* name) {
    phTokenizerStorage tokenizer;
    tokenizer.Init(name, stream);
    void* material;
    if (_stricmp(name, "default") == 0) {
        material = &Layout(self)->m_default;
    } else {
        material = phGuestPtr<void>(phGuestVCall<10, uint32_t>(self, name));
    }
    phGuestVCall<14>(self, material, static_cast<void*>(&tokenizer));
}

/** Makes room for `count` materials besides the default one. */
static inline void phMaterialMgrImpl_Reserve(phMaterialMgrLayout* mgr, int count) {
    atHashMap_Rehash(&mgr->m_byName, atHashMap_ChooseBucketCount(static_cast<uint16_t>(count)));
    phMaterialArray_Allocate(&mgr->m_materials, count);
}

/**
 * Slot 1 @ 0x8222A040 | size: 0x420
 *
 * Loads the materials of the current asset folder: those that "materials.list"
 * names, or without that file every .mtl file. `extraCount` more materials can
 * be added later.
 */
void phMaterialMgrImpl_LoadAll(void* self, int extraCount) {
    phMaterialMgrLayout* mgr = Layout(self);
    char folder[0x100];
    fiAssetManager_BuildPath(&g_assetManager, folder, sizeof folder, "", "", 0);
    const int folderLength = static_cast<int>(strlen(folder));
    if (folderLength > 0 && folder[folderLength - 1] == '.') {
        folder[folderLength - 1] = '\0';
    }
    char* const folderCopy = rage_strDuplicate(folder);
    rage_free(phGuestPtr<void>(mgr->m_pFolder));
    mgr->m_pFolder = phGuestAddress(folderCopy);

    int count = extraCount;
    void* const list = fiStreamBuf_OpenAll(&g_assetManager, "materials", "list", 1, 1);
    if (list != nullptr) {
        phTokenizerStorage tokenizer;
        char name[kNameSize];
        tokenizer.Init("materials", list);
        while (phTokenizer_GetToken(&tokenizer, name, sizeof name) != 0) {
            count++;
        }
        phMaterialMgrImpl_Reserve(mgr, count);

        fiStreamBuf_Reset(list, 0);
        tokenizer.Init("materials", list);
        while (phTokenizer_GetToken(&tokenizer, name, sizeof name) != 0) {
            void* const stream = fiStreamBuf_OpenAll(&g_assetManager, name, kExtension, 0, 1);
            if (stream != nullptr) {
                phMaterialMgrImpl_LoadFile(self, stream, name);
                fiStreamBuf_Close(stream);
            } else {
                nop_8240E6D0("Material file %s.mtl in materials.list but not found in the directory.", name);
            }
        }
        fiStreamBuf_Close(list);
        return;
    }

    void* const device = fiDevice_GetDevice(folder, 1);
    FolderEntry entry;
    int32_t search = -1;
    if (device != nullptr) {
        search = phGuestVCall<15, int32_t>(device, static_cast<const char*>(folder), &entry);
    }
    if (search == -1) {
        phMaterialMgrImpl_Reserve(mgr, count);
        return;
    }
    do {
        if (HasExtension(entry.m_name)) {
            count++;
        }
    } while (phGuestVCall<16, uint8_t>(device, search, &entry) != 0);
    phGuestVCall<17>(device, search);
    phMaterialMgrImpl_Reserve(mgr, count);

    // Files of other kinds are tried here too, although they were not counted.
    search = phGuestVCall<15, int32_t>(device, static_cast<const char*>(folder), &entry);
    do {
        void* const stream = fiStreamBuf_OpenAll(&g_assetManager, entry.m_name, kExtension, 1, 1);
        if (stream != nullptr) {
            char name[0x100];
            const int length = static_cast<int>(strlen(entry.m_name)) - 4;  // without ".mtl"
            strncpy(name, entry.m_name, length);
            name[length] = '\0';
            phMaterialMgrImpl_LoadFile(self, stream, name);
            fiStreamBuf_Close(stream);
        }
    } while (phGuestVCall<16, uint8_t>(device, search, &entry) != 0);
    phGuestVCall<17>(device, search);
}

/** Slot 2 @ 0x8222A460 | size: 0x48 — deletes the material list */
void phMaterialMgrImpl_Shutdown(void* self) {
    if (self != nullptr) {
        phGuestVCall<0>(self, 1);
    }
    g_display_obj_ptr = nullptr;
}

void phMaterialMgrImpl_Create() {
    phMaterialMgrLayout* const mgr = new phMaterialMgrLayout();     // zeroes
    mgr->m_pVtable = VTABLE_MATERIAL_MGR_IMPL;
    pongSurface_Construct(&mgr->m_default);
    g_display_obj_ptr = mgr;
    mgr->m_default.m_pName = phGuestAddress("default");
}

/** Slot 3 @ 0x8222A4A8 | size: 0x10 — with the default material */
int phMaterialMgrImpl_GetMaterialCount(const void* self) {
    return static_cast<const phMaterialMgrLayout*>(self)->m_materials.m_count + 1;
}

/** Slot 4 @ 0x8222A4B8 | size: 0x98 — the default material if there is none of this name */
phMaterialLayout* phMaterialMgrImpl_FindMaterial(void* self, const char* name) {
    phMaterialMgrLayout* mgr = Layout(self);
    char key[kNameSize];
    phNormalizePath(key, name, sizeof key);
    if (!IsDefaultName(mgr, key)) {
        const uint32_t* const value = static_cast<const uint32_t*>(atHashMap_Find(&mgr->m_byName, key));
        if (value != nullptr) {
            return phGuestPtr<phMaterialLayout>(*value);
        }
    }
    return &mgr->m_default;
}

/** Slot 8 @ 0x8222A550 | size: 0x68 — kInvalidMaterial if it is not in the list. One too many passes. */
int32_t phMaterialMgrImpl_GetMaterialId(const void* self, const void* material) {
    const phMaterialMgrLayout* mgr = static_cast<const phMaterialMgrLayout*>(self);
    const int32_t count = mgr->m_materials.m_count;
    if (material == &mgr->m_default || count == 0) {
        return 0;
    }
    const int32_t offset = static_cast<int32_t>(phGuestAddress(material) - mgr->m_materials.m_pElements);
    const int32_t index = offset / static_cast<int32_t>(sizeof(phMaterialLayout));
    return index >= 0 && index <= count ? index + 1 : kInvalidMaterial;
}

/** Slot 9 @ 0x8222A5B8 | size: 0x8 */
phMaterialLayout* phMaterialMgrImpl_GetDefaultMaterial(void* self) {
    return &Layout(self)->m_default;
}

/** Slot 10 @ 0x8222A5C0 | size: 0x80 — the capacity is not checked. The map gets the address of the material. */
phMaterialLayout* phMaterialMgrImpl_AddMaterial(void* self, const char* name) {
    phMaterialMgrLayout* mgr = Layout(self);
    phMaterialLayout* const material = Elements(mgr) + mgr->m_materials.m_count++;
    char key[kNameSize];
    phNormalizePath(key, name, sizeof key);
    const uint32_t value = phGuestAddress(material);
    const uint32_t* const entry = static_cast<const uint32_t*>(atHashMap_InsertPointer(&mgr->m_byName, key, &value));
    material->m_pName = *entry;  // the entry begins with its copy of the key
    return material;
}

/** Slot 11, also behind slot 5 @ 0x8222A640 | size: 0x30 — the default material for 0 and invalid ids */
phMaterialLayout* phMaterialMgrImpl_GetMaterial(void* self, int32_t id) {
    phMaterialMgrLayout* mgr = Layout(self);
    if (id > 0 && id <= mgr->m_materials.m_count) {
        return &Elements(mgr)[id - 1];
    }
    return &mgr->m_default;
}

/** Slot 12, also behind slot 6 @ 0x8222A670 | size: 0xC8 — kInvalidMaterial if there is none of this name */
int32_t phMaterialMgrImpl_FindMaterialId(void* self, const char* name) {
    phMaterialMgrLayout* mgr = Layout(self);
    char key[kNameSize];
    phNormalizePath(key, name, sizeof key);
    if (IsDefaultName(mgr, key)) {
        return 0;
    }
    const uint32_t* const value = static_cast<const uint32_t*>(atHashMap_Find(&mgr->m_byName, key));
    if (value == nullptr) {
        return kInvalidMaterial;
    }
    return phGuestVCall<8, int32_t>(self, phGuestPtr<void>(*value));
}
