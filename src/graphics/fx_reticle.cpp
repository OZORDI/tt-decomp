/**
 * fx_reticle.cpp — the marks on the table that show where a player aims
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_reticle.hpp"

#include <cstdio>
#include <iterator>

#include "game/camera/camera_viewport.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/player/pong_player_internal.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_state.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "rage/sys_param.hpp"

extern void* g_pPlayerMgr;                                          // @ 0x82606430
extern void* g_pHudOverlay;                                         // @ 0x825EBAA0  the current cameraViewport
extern "C" const float g_identityMatrix[16];                        // @ 0x825CB800

extern "C" void  rage_free(void* memory);                           // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);               // @ 0x820C29E0
extern "C" int32_t fiStreamBuf_Close(fiStreamBuf* stream);          // @ 0x822E3B38
extern "C" int   Message_GetPlayerID(void* message, uint32_t reportError);                       // @ 0x8225E408 (was SinglesNetworkClient_GetPlayerID_E408)
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);        // @ 0x822E5908

sysParam g_noBaseGridOption("nodrawbasegrid");                      // @ 0x825D0F04

namespace {

/** How far the base grid is below the other one. */
constexpr float kBaseGridDepth = 0.001f;

void SetIdentityWorldMatrix() {
    const auto& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);
}

/** One tile, made smaller on each side by `margin`. */
void DrawTile(const pongGridCell& cell, float margin, float depth, uint32_t color) {
    g_grcImmediateColor = color;
    SetIdentityWorldMatrix();
    grcBegin(grcdmTriangleFan, 4);
    grcVertex3f(cell.m_corner[2].x + margin, cell.m_corner[2].y - depth, cell.m_corner[2].z + margin);
    grcVertex3f(cell.m_corner[1].x + margin, cell.m_corner[1].y - depth, cell.m_corner[1].z - margin);
    grcVertex3f(cell.m_corner[0].x - margin, cell.m_corner[0].y - depth, cell.m_corner[0].z - margin);
    grcVertex3f(cell.m_corner[3].x - margin, cell.m_corner[3].y - depth, cell.m_corner[3].z + margin);
    grcEnd();
}

} // namespace

/**
 * DrawFlatRectangle @ 0x82380840 | size: 0xD8 (was pongShadowMap_0840_g)
 *
 * Level rectangle between two corners, at the height of `to`. Without a colour the current one is used.
 */
void DrawFlatRectangle(const vec3* from, const vec3* to, const uint32_t* color) {
    const vec3 a = *to;
    const float fromX = from->x;
    const float fromZ = from->z;
    if (color != nullptr) {
        g_grcImmediateColor = *color;
    }
    SetIdentityWorldMatrix();
    grcBegin(grcdmTriangleFan, 4);
    grcVertex3f(a.x, a.y, a.z);
    grcVertex3f(a.x, a.y, fromZ);
    grcVertex3f(fromX, a.y, fromZ);
    grcVertex3f(fromX, a.y, a.z);
    grcEnd();
}

namespace {

/** Line of the frame that goes along the X axis. */
void DrawRowEdge(const pongGridEdge& edge, float width, float depth, const uint32_t* color) {
    vec3 end   = edge.m_end;
    vec3 start = edge.m_start;
    end.y   -= depth;
    start.y -= depth;
    end.z   -= width;
    start.z += width;
    DrawFlatRectangle(&end, &start, color);
}

/** Line of the frame that goes along the Z axis. */
void DrawColumnEdge(const pongGridEdge& edge, float width, float depth, const uint32_t* color) {
    vec3 end   = edge.m_end;
    vec3 start = edge.m_start;
    end.y   -= depth;
    start.y -= depth;
    end.x   -= width;
    end.z   += width;
    start.x += width;
    start.z += width;
    DrawFlatRectangle(&end, &start, color);
}

} // namespace

// ── Parts ───────────────────────────────────────────────────────────────────

/** fxReticleTexture::fxReticleTexture @ 0x823851A8 | size: 0x6C (was LocomotionStateAnim_51A8_p46) */
fxReticleTexture::fxReticleTexture(const rage::ResourceMap& map)
    : m_pTextureName(m_pTextureName), m_size(m_size), m_heightOffset(m_heightOffset), m_pColor(m_pColor) {
    rage::Relocate(m_pTextureName, map);
    rage::Relocate(m_pColor, map);
}

fxReticleTexture::~fxReticleTexture() {
    rage_free(m_pTextureName);
    rage_free(m_pColor);
}

/** fxReticleTexture::Load @ 0x82385218 | size: 0x124 (was atSingleton_5218) */
void fxReticleTexture::Load(rage::fiAsciiTokenizer* tokenizer) {
    if (fiAsciiTokenizer_CheckToken(tokenizer, "TextureName", true)) {
        char name[0x40];
        tokenizer->GetToken(name, sizeof(name));
        m_pTextureName = rage_strDuplicate(name);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "Size", true)) {
        m_size = tokenizer->GetFloat();
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "Color", true)) {
        tokenizer->GetVector4NoStage(m_pColor);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "HeightOffset", true)) {
        m_heightOffset = tokenizer->GetFloat();
    }
}

/** fxReticleGrid::fxReticleGrid @ 0x82385340 | size: 0xA0 (was LocomotionStateAnim_5340_p46) */
fxReticleGrid::fxReticleGrid(const rage::ResourceMap& map)
    : m_width(m_width), m_pFrameColor(m_pFrameColor), m_pSelectedTileColor(m_pSelectedTileColor),
      m_pDefaultTileColor(m_pDefaultTileColor) {
    rage::Relocate(m_pFrameColor, map);
    rage::Relocate(m_pSelectedTileColor, map);
    rage::Relocate(m_pDefaultTileColor, map);
}

fxReticleGrid::~fxReticleGrid() {
    rage_free(m_pFrameColor);
    rage_free(m_pSelectedTileColor);
    rage_free(m_pDefaultTileColor);
}

/** fxReticleGrid::Load @ 0x823853E0 | size: 0x2F8 (was atSingleton_53E0_w) */
void fxReticleGrid::Load(const char* name, rage::fiAsciiTokenizer* tokenizer) {
    char key[0x40];
    const auto readColor = [&](const char* format, const auto& getColor) {
        std::snprintf(key, sizeof(key), format, name);
        if (fiAsciiTokenizer_CheckToken(tokenizer, key, true)) {
            alignas(16) float color[4];
            tokenizer->GetVector4NoStage(color);
            const auto toByte = [](float value) { return static_cast<uint32_t>(static_cast<int32_t>(value * 255.0f)) & 0xFF; };
            *getColor() = toByte(color[3]) << 24 | toByte(color[0]) << 16 | toByte(color[1]) << 8 | toByte(color[2]);
        }
    };

    std::snprintf(key, sizeof(key), "%s_Width", name);
    if (fiAsciiTokenizer_CheckToken(tokenizer, key, true)) {
        m_width = tokenizer->GetFloat();
    }
    readColor("%s_FrameColor", [this] { return m_pFrameColor; });
    readColor("%s_SelectedTileColor", [this] { return m_pSelectedTileColor; });
    readColor("%s_DefaultTileColor", [this] { return m_pDefaultTileColor; });
}

// ── fxReticle ───────────────────────────────────────────────────────────────

/** fxReticle::fxReticle @ 0x823845D8 | size: 0xD8 (was game_45D8) */
fxReticle::fxReticle(const rage::ResourceMap& map)
    : m_isVisible(m_isVisible), m_unk19(m_unk19), m_usesGridA(m_usesGridA), m_slot(m_slot),
      m_pIdealTexture(m_pIdealTexture), m_pActualTexture(m_pActualTexture), m_ideal(map), m_actual(map),
      m_target(map), m_base(map) {
    g_pGrcTextureFactory->PlaceTexture(map, &m_pIdealTexture, 1);
    g_pGrcTextureFactory->PlaceTexture(map, &m_pActualTexture, 1);
}

/** fxReticle::~fxReticle @ 0x823846B0 | size: 0xCC (was rage_46B0_1). The deleting destructor is 0x82384588. The entry of the second base is 0x823856D8. */
fxReticle::~fxReticle() {
    m_pIdealTexture->Release();
    m_pIdealTexture = nullptr;
    m_pActualTexture->Release();
    m_pActualTexture = nullptr;
    UnregisterMessageSink(this);
}

/** fxReticle::LoadTextures @ 0x82384930 | size: 0x88 (was fxReticle_vfn_1) */
void fxReticle::LoadTextures() {
    fiAssetManager_PushFolder(&g_assetManager, "$/fx/tex");
    if (m_actual.m_pTextureName != nullptr) {
        m_pActualTexture = g_pGrcTextureFactory->Create(m_actual.m_pTextureName);
    }
    if (m_ideal.m_pTextureName != nullptr) {
        m_pIdealTexture = g_pGrcTextureFactory->Create(m_ideal.m_pTextureName);
    }
    --g_assetManager.m_folderDepth;
}

/** fxReticle::LoadTuning @ 0x82384780 | size: 0x1B0 (was fxReticle_vfn_2) */
void fxReticle::LoadTuning() {
    const auto open = [](const char* name) {
        return static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "fx", 0, 1));
    };

    fiAssetManager_PushFolder(&g_assetManager, "$/fx");
    if (fiStreamBuf* const stream = open("ideal_reticle")) {
        rage::fiAsciiTokenizer tokenizer;
        rage::audOpenTokenizer(&tokenizer, "ideal_reticle", stream);
        m_ideal.Load(&tokenizer);
        fiStreamBuf_Close(stream);
    }
    if (fiStreamBuf* const stream = open("actual_reticle")) {
        rage::fiAsciiTokenizer tokenizer;
        rage::audOpenTokenizer(&tokenizer, "actual_reticle", stream);
        m_actual.Load(&tokenizer);
        fiStreamBuf_Close(stream);
    }
    if (fiStreamBuf* const stream = open("reticle")) {
        rage::fiAsciiTokenizer tokenizer;
        rage::audOpenTokenizer(&tokenizer, "reticle", stream);
        m_target.Load("Target", &tokenizer);
        m_base.Load("Base", &tokenizer);
        fiStreamBuf_Close(stream);
    }
    --g_assetManager.m_folderDepth;
}

/** fxReticle::Process @ 0x823849B8 | size: 0x178 (was fxReticle_rtti_AEAC_1) */
void fxReticle::Process(const pongMessage* message) {
    switch (message->m_id) {
    case msgPlyr::kSwingAnimStart:
        if (Message_GetPlayerID(const_cast<pongMessage*>(message), 1) != m_slot) {
            break;
        }
        [[fallthrough]];
    case msgTraining::kEnterTrainingMode:
    case msgGame::kStartServeMeter:
    case msgGame::kServeToss:
        m_unk19 = 1;
        break;
    case msgTraining::kExitTrainingMode:
    case msgGame::kStopServeMeter:
    case msgGame::kPointScoredA:
    case msgGame::kPointScoredB:
    case msgTraining::kTrySuccessful:
    case msgTraining::kTryFailed:
        m_unk19 = 0;
        break;
    }
}

/** fxReticle::Render @ 0x82384B30 | size: 0xD0 (was fxReticle_rtti_AEBC_0) */
void fxReticle::Render(int) {
    grcState_Reset();
    SetIdentityWorldMatrix();
    SetIdentityWorldMatrix();
    grcSetLighting(0);
    grcState_FlushIfNeeded();
    DrawGrids(m_slot);
    pongDrawBucket_SetDefaultSamplerStates();
}

/** fxReticle::DrawGrids @ 0x82384C00 | size: 0x5A8 (was pongShadowMap_4C00_g) */
void fxReticle::DrawGrids(int slot) {
    const PlayerManagerView* const manager = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    const pongPlayer* const player = reinterpret_cast<const pongPlayer*>(manager->m_pPlayers[manager->m_slotPlayers[slot]]);
    const pongSwingTracker* const tracker = static_cast<const pongSwingTracker*>(player->m_pSwingTracker);
    const pongSwingGrid& grid = m_usesGridA != 0 ? tracker->m_gridA : tracker->m_gridB;
    const pongGridCell* const selected = &grid.m_cells[grid.m_column * 3 + grid.m_row];

    // As in the original: once a tile of the base has been drawn, its width is also used for the tiles in front.
    float width = m_target.m_width;
    for (size_t i = 0; i < std::size(grid.m_cells); ++i) {
        const pongGridCell& cell = grid.m_cells[i];
        DrawTile(cell, width, 0.0f,
                 &cell == selected ? *m_target.m_pSelectedTileColor : *m_target.m_pDefaultTileColor);
        if (!g_noBaseGridOption.IsSet()) {
            width = m_base.m_width;
            DrawTile(grid.m_cellsFlat[i], width, kBaseGridDepth, *m_base.m_pDefaultTileColor);
        }
    }
    for (int i = 0; i < 4; ++i) {
        DrawRowEdge(grid.m_rowEdges[i], m_target.m_width, 0.0f, m_target.m_pFrameColor);
        if (!g_noBaseGridOption.IsSet()) {
            DrawRowEdge(grid.m_rowEdgesFlat[i], m_base.m_width, kBaseGridDepth, m_base.m_pFrameColor);
        }
    }
    for (int i = 0; i < 4; ++i) {
        DrawColumnEdge(grid.m_columnEdges[i], m_target.m_width, 0.0f, m_target.m_pFrameColor);
        if (!g_noBaseGridOption.IsSet()) {
            DrawColumnEdge(grid.m_columnEdgesFlat[i], m_base.m_width, kBaseGridDepth, m_base.m_pFrameColor);
        }
    }
}
