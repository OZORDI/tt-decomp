/**
 * movies.cpp — which video plays behind the menus
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "movies.hpp"

#include <cstring>

#include "game/data/xml_node_types.hpp"
#include "game/match/render_thread.hpp"
#include "game/screen_capture.hpp"
#include "graphics/host_window.hpp"
#include "rage/game_loop_types.h"
#include "rage/sys_param.hpp"

struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;              // +0x600
};
extern fiAssetManager g_assetManager;                                                   // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);     // @ 0x822E2E60
extern uint32_t g_phFrameIndex;                 // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;           // @ 0x825C4898  the frame that is being drawn
extern void* g_movieTypeFieldType;              // @ 0x825D1C38
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

pongMovieMgr* g_pMovieMgr = nullptr;            // @ 0x8271A81C
float g_movieDarkness = 0.0f;                   // @ 0x82606620  for the frame that is being drawn
uint8_t g_isMovieOpen = false;                  // @ 0x8260660F

sysParam PARAM_nomovies("nomovies");            // @ 0x825D07CC
sysParam PARAM_xmv("xmv");                      // @ 0x825D08CC

namespace {

const uint32_t TYPE_MOVIE_DATA = 0x825C2BC8;
const char* const kMovieFile = "movies.xml";

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// gdMovieData
// ─────────────────────────────────────────────────────────────────────────────

/** gdMovieData::~gdMovieData @ 0x8240AFF0 | size: 0x68 */
gdMovieData::~gdMovieData() {
    rage_free(m_pName);
    rage_free(m_pFile);
}

/** gdMovieData::PostLoadProperties @ 0x8240B168 | size: 0xD0 */
void gdMovieData::PostLoadProperties() {
    if (m_type < 0 || m_type >= MOVIE_COUNT) {
        rage_debugLog("Invalid Movie: %d", m_type);
    }
    if (m_volume > 1.0f || m_volume < 0.0f) {
        rage_debugLog("Invalid movie volume: %f", m_volume);
    }
    if (m_pFile == nullptr || std::strlen(m_pFile) < 1) {
        rage_debugLog("Invalid Filename for Movie: %d", m_type);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdMovieData::IsType @ 0x8240AFA8 | size: 0x48 */
bool gdMovieData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_MOVIE_DATA);
}

/** gdMovieData::RegisterFields @ 0x8240B058 | size: 0x110 */
void gdMovieData::RegisterFields() {
    RegisterSerializedField(this, "Type", &m_type, &g_movieTypeFieldType, 0);
    RegisterSerializedField(this, "HasWideScreen", &m_hasWideScreen, &g_boolFieldType, 0);
    RegisterSerializedField(this, "HasPal", &m_hasPal, &g_boolFieldType, 0);
    RegisterSerializedField(this, "OverrideUserMusic", &m_overrideUserMusic, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Volume", &m_volume, &g_floatFieldType, 0);
    RegisterSerializedField(this, "File", &m_pFile, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "AllowCrop", &m_allowCrop, &g_boolFieldType, 0);
}

/** gdMovieData::GetTypeName @ 0x82305A78 | size: 0xC */
const char* gdMovieData::GetTypeName() const {
    return "gdMovieData";
}

// ─────────────────────────────────────────────────────────────────────────────
// pongMovieMgr
// ─────────────────────────────────────────────────────────────────────────────

/** pongMovieMgr::~pongMovieMgr @ 0x82305B30 | size: 0x60 */
pongMovieMgr::~pongMovieMgr() {
    for (pongMovie*& movie : m_pMovies) {
        delete movie;
        movie = nullptr;
    }
}

/** pongMovieMgr::Load @ 0x82305B90 | size: 0x1C0 */
void pongMovieMgr::Load() {
    if (PARAM_nomovies.IsSet() || !m_isEnabled) {
        return;
    }
    rage_debugLog("Loading movie data...");
    XmlTree tree = MakeXmlTree();
    AddXmlNodeType<gdMovieData>(tree, "Movie");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/movies");
    xmlTree_Load(&tree, kMovieFile, nullptr, 1);
    --g_assetManager.m_folderDepth;

    for (xmlDataNode* node = tree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_MOVIE_DATA)) {
            AddMovie(static_cast<gdMovieData*>(node));
        } else {
            rage_debugLog("unknown node type found in %s: %s", kMovieFile, node->GetName());
        }
    }
    rage_debugLog("Movie data load done...");
    xmlTree_Destroy(&tree);
}

/** pongMovieMgr::AddMovie @ 0x82306358 | size: 0x1C0 */
void pongMovieMgr::AddMovie(const gdMovieData* data) {
    const int32_t type = data->m_type;
    if (m_pMovies[type] != nullptr) {
        return;
    }
    if (data->m_pName != nullptr) {
        if (m_names.FindValue(data->m_pName) == nullptr) {
            m_names.Insert(data->m_pName, type);
        } else {
            rage_debugLog("duplicate filename[%s] found in %s", data->m_pName, kMovieFile);
        }
    }

    if (PARAM_xmv.IsSet()) {
        m_pMovies[type] = new pongXMVMovie;
    } else {
        m_pMovies[type] = new pongBinkMovie;
    }
    m_pMovies[type]->SetFile(data->m_pFile, data->m_hasWideScreen, data->m_hasPal, data->m_allowCrop);
    m_pMovies[type]->SetOverrideUserMusic(data->m_overrideUserMusic);
    m_pMovies[type]->SetVolume(data->m_volume);
}

/** pongMovieMgr::SwitchMovie @ 0x82305D50 | size: 0x128 */
void pongMovieMgr::SwitchMovie() {
    if (PARAM_nomovies.IsSet()) {
        return;
    }
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    if (m_isEnabled) {
        if (m_isSwitching) {
            if (m_pMovie != nullptr) {
                g_isMovieOpen = false;
                m_pMovie->Unload();
            }
            m_pMovie = m_pNextMovie;
            if (m_pMovie != nullptr) {
                g_isMovieOpen = true;
                m_pMovie->Load();
            }
            m_isSwitching = false;
        }
        g_movieDarkness = m_darkness[g_phFrameCounter];
    }
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
}

/** pongMovieMgr::Update @ 0x82305E78 | size: 0x188 */
void pongMovieMgr::Update() {
    hostWindow_Init();      // PC build only
    if (g_pShell->m_bSkipRender || g_pScreenCaptureMgr->m_captures[0].m_bActive) {
        // gameLoop +0x1ED: a dialog is open.
        if (!m_runsWhenFrozen || g_pShell->_pad2[0] != 0 || g_pShell->_pad2[1] != 0) {
            return;
        }
    }
    if (PARAM_nomovies.IsSet()) {
        return;
    }
    if (!IsRenderThreadRunning()) {
        SwitchMovie();
    }
    if (!m_isEnabled) {
        return;
    }
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    if (m_pMovie != nullptr) {
        m_pMovie->SetLooping(m_isLooping);
        m_pMovie->SetSkippable(m_isSkippable);
        m_pMovie->Update();
    }
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
}

/** pongMovieMgr::Draw @ 0x82306000 | size: 0xD8 */
void pongMovieMgr::Draw() {
    if (PARAM_nomovies.IsSet() || !m_isEnabled) {
        return;
    }
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    if (m_pMovie != nullptr) {
        m_pMovie->QueueDraw();
    }
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
}

/** pongMovieMgr::IsPlaying @ 0x823060D8 | size: 0x110 */
bool pongMovieMgr::IsPlaying() const {
    if (PARAM_nomovies.IsSet() || !m_isEnabled) {
        return false;
    }
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    const bool isPlaying = (m_pMovie != nullptr && m_pMovie->IsPlaying()) || m_isSwitching;
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
    return isPlaying;
}

/** pongMovieMgr::Play @ 0x823061E8 | size: 0x108 */
void pongMovieMgr::Play(int movie, bool isLooping, bool isSkippable, float darkness) {
    if (PARAM_nomovies.IsSet() || !m_isEnabled) {
        return;
    }
    pongMovie* const next = movie != MOVIE_NONE ? m_pMovies[movie] : nullptr;
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    if (m_pMovie != next) {
        m_pNextMovie = next;
        m_isSwitching = true;
    }
    m_isLooping = isLooping;
    m_isSkippable = isSkippable;
    m_darkness[g_phFrameIndex] = darkness;
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
}

/** pongMovieMgr::Play @ 0x823062F0 | size: 0x68 */
void pongMovieMgr::Play(const char* name, bool isLooping, float darkness) {
    const int32_t* const movie = m_names.FindValue(name);
    Play(movie != nullptr ? *movie : MOVIE_NONE, isLooping, false, darkness);
}

/** pongMovieMgr::SetEnabled @ 0x82306518 | size: 0xA0 */
void pongMovieMgr::SetEnabled(bool isEnabled) {
    if (PARAM_nomovies.IsSet()) {
        return;
    }
    if (IsRenderThreadRunning()) {
        LockMovies();
    }
    m_isEnabled = isEnabled;
    if (IsRenderThreadRunning()) {
        UnlockMovies();
    }
}
