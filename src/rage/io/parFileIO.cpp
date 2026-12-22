/**
 * parFileIO.cpp — base of the classes that keep their values in a text file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/parFileIO.hpp"

#include "rage/data/asset_folders.hpp"
#include "rage/data/dat_parser.hpp"

extern "C" void rage_free(void* pMemory);       // @ 0x820C00C0

namespace rage {

/** parFileIO::~parFileIO @ 0x82177630 | size: 0x58 (scalar deleting wrapper at 0x821775E0) */
parFileIO::~parFileIO() {
    if (m_pFileName != nullptr) {
        rage_free(m_pFileName);
        m_pFileName = nullptr;
    }
}

/** parFileIO::Save @ 0x82177688 | size: 0xD4 */
bool parFileIO::Save() {
    const char* const pFileType = GetFileType();
    PreSave();
    datParser parser(pFileType);
    RegisterFields(&parser);

    fiAssetManager_PushFolder(&g_assetManager, GetDirectory());
    const bool isSaved = parser.Save(GetFileName(), pFileType, false);
    --g_assetManager.m_folderDepth;
    return isSaved;
}

/** parFileIO::Load @ 0x82177760 | size: 0xD0 */
bool parFileIO::Load() {
    const char* const pFileType = GetFileType();
    datParser parser(pFileType);
    RegisterFields(&parser);

    fiAssetManager_PushFolder(&g_assetManager, GetDirectory());
    const bool isLoaded = parser.Load(GetFileName(), pFileType);
    PostLoad();
    --g_assetManager.m_folderDepth;
    return isLoaded;
}

/** parFileIO::GetDirectory @ 0x82177830 */
const char* parFileIO::GetDirectory() const {
    return "tune";
}

/** parFileIO::GetFileType @ 0x82177840 */
const char* parFileIO::GetFileType() const {
    return "parFileIO";
}

} // namespace rage
