/**
 * gd_asset_data.cpp — lists of assets that can lie in several folders
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_asset_data.hpp"
#include "rage/data/xml_field_types.hpp"

#include <cstring>

#include "rage/fiAssetManager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

enum : uint32_t { TYPE_ASSET = 0x825C5C7C };

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdAssetRootMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdAssetRootMgr::~gdAssetRootMgr @ 0x82212218 | size: 0x68, deleting destructor @ 0x822121C8 — the roots are not freed. */
gdAssetRootMgr::~gdAssetRootMgr() {}

/** gdAssetRootMgr::FindLoader @ 0x82212280 | size: 0x70 */
int gdAssetRootMgr::FindLoader(const gdAssetLoader* loader) const {
    bool isFound = false;
    int i = 0;
    if (loader != nullptr) {
        for (; i < m_loaders.GetCount() && !isFound; ++i) {
            isFound = m_loaders[i] == loader;
        }
    }
    return isFound ? i : -1;
}

/** gdAssetRootMgr::AddRoot @ 0x822122F0 | size: 0xFC */
void gdAssetRootMgr::AddRoot(const char* path) {
    int slot = -1;
    for (int i = 0; i < m_roots.GetCount() && slot == -1; ++i) {
        if (m_roots[i] == nullptr) {
            slot = i;
        }
    }
    if (slot == -1) {
        m_roots.Append();
        slot = m_roots.GetCount() - 1;
    }
    m_roots[slot] = new Root(path);
}

/** gdAssetRootMgr::AddLoader @ 0x822123F0 | size: 0xBC */
void gdAssetRootMgr::AddLoader(gdAssetLoader* loader) {
    if (FindLoader(loader) != -1) {
        rage_DebugLog("attempting to add a loader that is already in list");
        return;
    }
    bool isAdded = false;
    for (int i = 0; i < m_loaders.GetCount(); ++i) {
        // Every free place gets it.
        if (m_loaders[i] == nullptr) {
            m_loaders[i] = loader;
            isAdded = true;
        }
    }
    if (!isAdded) {
        m_loaders.Append() = loader;
    }
}

/** gdAssetRootMgr::LoadRoots @ 0x822124B0 | size: 0xCC */
void gdAssetRootMgr::LoadRoots() {
    for (int i = 0; i < m_roots.GetCount(); ++i) {
        if (m_roots[i]->m_state != Root::STATE_WAITING) {
            continue;
        }
        const char* const path = m_roots[i]->m_path.m_pText;
        rage_DebugLog("gdAssetRootMgr: loading \"%s\"", path);
        for (int k = 0; k < m_loaders.GetCount(); ++k) {
            if (m_loaders[k] != nullptr) {
                m_loaders[k]->LoadRoot(path);
            }
        }
        m_roots[i]->m_state = Root::STATE_LOADED;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gdAssetData
// ─────────────────────────────────────────────────────────────────────────────

/** gdAssetData::~gdAssetData @ 0x82211310 | size: 0x70 */
gdAssetData::~gdAssetData() {
    rage_free(m_pEntityName);
    rage_free(m_pAssetName);
}

/** gdAssetData::IsType @ 0x82212580 | size: 0x48 */
bool gdAssetData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_ASSET);
}

/** gdAssetData::GetTypeName @ 0x822125C8 | size: 0xC */
const char* gdAssetData::GetTypeName() const {
    return "gdAssetData";
}

/** gdAssetData::AddValues @ 0x822125D8 | size: 0x6C */
void gdAssetData::AddValues() {
    RegisterSerializedField(this, "AssetName", &m_pAssetName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "EntityName", &m_pEntityName, &g_stringFieldType, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// gdAssetDataFile
// ─────────────────────────────────────────────────────────────────────────────

/** gdAssetDataFile::~gdAssetDataFile @ 0x82212698 | size: 0x6C, deleting destructor @ 0x82212648 */
gdAssetDataFile::~gdAssetDataFile() {}

/** gdAssetDataFile::AddNodeTypes @ 0x82212708 | size: 0x70 */
void gdAssetDataFile::AddNodeTypes() {
    m_tree.AddNodeType<xmlRoot>("root");  // creator @ 0x82227AD0
}

/** gdAssetDataFile::Load @ 0x82212778 | size: 0xFC */
void gdAssetDataFile::Load(const char* root, const char* folder, const ConstString* name, const ConstString* extension) {
    m_root = root;
    m_folder = folder;
    m_pName = name;
    m_pExtension = extension;
    OnLoading();
    AddNodeTypes();
    fiAssetManager_PushFolder(&g_assetManager, folder);
    char fileName[0x100];
    rage_snprintf(fileName, sizeof(fileName), "%s.%s", m_pName->m_pText, m_pExtension->m_pText);
    m_tree.Load(fileName, 0, 1);
    --g_assetManager.m_folderDepth;
    OnLoaded();
}

// ─────────────────────────────────────────────────────────────────────────────
// gdAssetDataMgr
// ─────────────────────────────────────────────────────────────────────────────

/** gdAssetDataMgr::gdAssetDataMgr @ 0x82212878 | size: 0x74 */
gdAssetDataMgr::gdAssetDataMgr(const char* className) : m_pClassName(className) {
    m_files.Create(kMaxFiles);
}

/** gdAssetDataMgr::~gdAssetDataMgr @ 0x82212940 | size: 0x6C, deleting destructor @ 0x822128F0 — the files are not freed. */
gdAssetDataMgr::~gdAssetDataMgr() {}

/** gdAssetDataMgr::GetAsset @ 0x822129B0 | size: 0xB0 */
gdAssetData* gdAssetDataMgr::GetAsset(AssetId id) const {
    if (static_cast<int32_t>(id) < 0) {
        return nullptr;
    }
    const uint32_t fileIndex = (id >> 24) & 0x7F;
    const uint32_t position = id & 0xFFFFFF;
    if (fileIndex < static_cast<uint32_t>(m_files.GetCount())) {
        const gdAssetDataFile* const file = m_files[fileIndex];
        if (position < static_cast<uint32_t>(file->m_assets.GetCount())) {
            return file->m_assets[position];
        }
    }
    rage_DebugLog("received invalid asset ID in %s", m_pClassName);
    return nullptr;
}

/** gdAssetDataMgr::LoadRoot @ 0x82212A60 | size: 0x168 */
void gdAssetDataMgr::LoadRoot(const char* root) {
    if (m_files.GetCount() >= kMaxFiles) {
        rage_DebugLog("did not load, hit maximum file count (%d) on root \"%s\"", kMaxFiles, root);
        return;
    }
    if (FindFile(root) != -1) {
        rage_DebugLog("%s: attempting to load %s\\%s.%s again from root %s", m_pClassName, m_folder.m_pText, m_name.m_pText,
                      m_extension.m_pText, root);
        return;
    }
    bool exists = false;
    if (root != nullptr) {
        fiAssetManager_PushFolder(&g_assetManager, root);
        fiAssetManager_PushFolder(&g_assetManager, m_folder.m_pText);
        exists = fiAssetManager_Exists(&g_assetManager, m_name.m_pText, m_extension.m_pText);
        g_assetManager.m_folderDepth -= 2;
    }
    if (!exists) {
        rage_DebugLog("%s: %s\\%s.%s not found in root %s", m_pClassName, m_folder.m_pText, m_name.m_pText, m_extension.m_pText, root);
        return;
    }
    gdAssetDataFile* const file = CreateFile();
    m_files.Append() = file;
    // The root is not on the stack of folders any more.
    file->Load(root, m_folder.m_pText, &m_name, &m_extension);
    OnRootLoaded(root);
    rage_DebugLog("%s: loaded data file in root %s", m_pClassName, root);
}

/** gdAssetDataMgr::UnloadRoot @ 0x82212BC8 | size: 0xFC — the file stays in the list. */
void gdAssetDataMgr::UnloadRoot(const char* root) {
    if (!m_bIsInitialized) {
        rage_DebugLog("attempting to unload root \"%s\" before initializing manager %s", root, m_pClassName);
        return;
    }
    for (int i = 0; i < m_files.GetCount(); ++i) {
        gdAssetDataFile* const file = m_files[i];
        if (strcmp(root, file->m_root.m_pText) == 0) {
            file->OnUnloading();
            file->OnUnloaded();
        }
    }
    OnRootUnloaded(root);
}

/**
 * gdAssetDataMgr::FindFile @ 0x82212CC8 | size: 0xCC
 *
 * The comparison is the wrong way round in the original: it finds a file of another root folder. With a
 * single root nothing is found, so a root that is loaded twice is not noticed.
 */
int gdAssetDataMgr::FindFile(const char* root, int first) const {
    const int count = m_files.GetCount();
    if (count != 0 && first >= count) {
        rage_DebugLog("attempting to use invalid starting index: %d (max %d)", first, count);
        return -1;
    }
    for (int i = first; i < count; ++i) {
        if (strcmp(root, m_files[i]->m_root.m_pText) != 0) {
            return i;
        }
    }
    return -1;
}

/** gdAssetDataMgr::FindAsset @ 0x82212D98 | size: 0xE0 */
gdAssetDataMgr::AssetId gdAssetDataMgr::FindAsset(const char* name) const {
    for (int i = 0; i < m_files.GetCount(); ++i) {
        const atArray<gdAssetData*>& assets = m_files[i]->m_assets;
        for (int position = 0; position < assets.GetCount(); ++position) {
            if (strcmp(assets[position]->m_pAssetName, name) == 0) {
                return static_cast<uint32_t>(i) << 24 | static_cast<uint32_t>(position);
            }
        }
    }
    return kNoAsset;
}
