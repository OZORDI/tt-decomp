/**
 * gd_asset_data.hpp — lists of assets that can lie in several folders
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * gdAssetRootMgr knows the root folders and the loaders. Each loader reads its
 * file, if there is one, from every root. The game has a single root, "$/", and
 * two loaders, for the nets and for the props of the players.
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"
#include "xml_node_types.hpp"

/** Something that has a name and a model.  [vtable @ 0x8204A7AC], 0x1C bytes */
struct gdAssetData : public rage::xmlNodeStruct {
    void* m_pReservedAtStart = nullptr;  // +0x10  only cleared, purpose unknown
    char* m_pAssetName = nullptr;       // +0x14  "AssetName"
    char* m_pEntityName = nullptr;      // +0x18  "EntityName"

    ~gdAssetData() override;                        // [0]  @ 0x82211310
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82212580
    void AddValues() override;                 // [21] @ 0x822125D8
    const char* GetTypeName() const override;       // [22] @ 0x822125C8
    virtual void OnReservedAfterGetTypeName() {}    // [23] no caller found, purpose unknown
};

/** The assets of one root folder.  [vtable @ 0x8204A788], 0x2C bytes */
class gdAssetDataFile : public rage::datBase {
public:
    ~gdAssetDataFile() override;                    // [0] @ 0x82212648 (body 0x82212698)
    /** Makes the classes for the elements known. */
    virtual void AddNodeTypes();                    // [1] @ 0x82212708
    virtual void OnLoading() {}                     // [2] called before AddNodeTypes
    /** Puts the elements into the list. */
    virtual void OnLoaded() {}                      // [3]
    virtual void OnUnloading() {}                   // [4]
    virtual void OnUnloaded() {}                    // [5]

    /** Reads folder/*name.*extension of the root folder. @ 0x82212778 */
    void Load(const char* root, const char* folder, const ConstString* name, const ConstString* extension);

    ConstString m_root;                             // +0x04
    ConstString m_folder;                           // +0x08
    const ConstString* m_pName = nullptr;           // +0x0C  the manager's
    const ConstString* m_pExtension = nullptr;      // +0x10  the manager's
    XmlTree m_tree;                                 // +0x14
    atArray<gdAssetData*> m_assets;                 // +0x24  owned by the tree
};

class gdAssetLoader : public rage::datBase {
public:
    virtual void LoadRoot(const char* root) = 0;    // [1]
    virtual void UnloadRoot(const char* root) = 0;  // [2]
};

/** [vtable @ 0x8204A814], 0x20 bytes */
class gdAssetDataMgr : public gdAssetLoader {
public:
    enum { kMaxFiles = 0x7F };
    /** Number of the file in bits 24 to 30, position in the file below. */
    typedef uint32_t AssetId;
    static constexpr AssetId kNoAsset = 0x80000000;

    explicit gdAssetDataMgr(const char* className); //     @ 0x82212878
    ~gdAssetDataMgr() override;                     // [0] @ 0x822128F0 (body 0x82212940)
    void LoadRoot(const char* root) override;       // [1] @ 0x82212A60
    void UnloadRoot(const char* root) override;     // [2] @ 0x82212BC8
    /** Sets the names and m_bIsInitialized. */
    virtual void Init() = 0;                        // [3]
    virtual void Shutdown() = 0;                    // [4]
    virtual gdAssetDataFile* CreateFile() = 0;      // [5]
    virtual void OnRootLoaded(const char* /*root*/) {}      // [6]
    virtual void OnRootUnloaded(const char* /*root*/) {}    // [7]

    /** Meant to be the position of the file from a root folder, -1 if there is none. @ 0x82212CC8 */
    int FindFile(const char* root, int first = 0) const;
    /** kNoAsset if no file has it. @ 0x82212D98 */
    AssetId FindAsset(const char* name) const;
    /** Null for kNoAsset. @ 0x822129B0 */
    gdAssetData* GetAsset(AssetId id) const;

    const char* m_pClassName;                       // +0x04  for messages
    bool m_bIsInitialized = false;                  // +0x08
    ConstString m_folder;                           // +0x0C
    ConstString m_name;                             // +0x10
    ConstString m_extension;                        // +0x14
    atArray<gdAssetDataFile*> m_files;              // +0x18
};

/** rage::atSingleton<gdAssetRootMgr>, object at *0x8271A7CC  [vtable @ 0x8204A610], 0x18 bytes */
class gdAssetRootMgr : public rage::datBase {
public:
    enum { kMaxLoaders = 2, kMaxRoots = 64 };

    /** [vtable @ 0x8204A61C], 0x0C bytes */
    struct Root : rage::datBase {
        enum State : int32_t { STATE_LOADED = 1, STATE_WAITING = 2 };

        explicit Root(const char* path) : m_state(STATE_WAITING) { m_path = path; }
        ~Root() override {}                         // [0] @ 0x82212158

        State m_state;                              // +0x04
        ConstString m_path;                         // +0x08
    };

    ~gdAssetRootMgr() override;                     // [0] @ 0x822121C8 (body 0x82212218); of atSingleton @ 0x821CA390

    /** Expanded inline in gdGameData::CreateManagers. */
    void Init() {
        if (!m_bIsInitialized) {
            m_loaders.Create(kMaxLoaders);
            m_roots.Create(kMaxRoots);
            AddRoot("$/");
            m_bIsInitialized = true;
        }
    }
    /** @ 0x822122F0 */
    void AddRoot(const char* path);
    /** @ 0x822123F0 */
    void AddLoader(gdAssetLoader* loader);
    /** Loads what is waiting. @ 0x822124B0 */
    void LoadRoots();

    bool m_bIsInitialized = false;                  // +0x04
    atArray<gdAssetLoader*> m_loaders;              // +0x08
    atArray<Root*> m_roots;                         // +0x10

private:
    /** Position + 1 of a loader, -1 if it is not in the list. @ 0x82212280 */
    int FindLoader(const gdAssetLoader* loader) const;
};

extern gdAssetRootMgr* g_pAssetRootMgr;  // @ 0x8271A7CC  a gdAssetRootMgr
