/**
 * pong_light_glow.cpp — The glow around the lamps of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/pong_light_glow.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>

#include "game/camera/camera_viewport.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/data/xml_tree.hpp"
#include "graphics/color.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_sprite.hpp"
#include "graphics/grc_state.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/fiAssetManager.hpp"

using rage::cmMatrix34;
using rage::cmVec4;

extern "C" const float g_identityMatrix[16];            // @ 0x825CB800
extern void* g_pHudOverlay;                             // @ 0x825EBAA0  the current cameraViewport
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, empty in the shipped game
/** Binds an XML attribute to a field. @ 0x821A8F58 */
extern void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

#if defined(__powerpc__)
static_assert(sizeof(pongLightGlowSquare) == 0x40, "size of pongLightGlowSquare");
static_assert(sizeof(pongLightGlowCapsule) == 0x50, "size of pongLightGlowCapsule");
static_assert(offsetof(pongLightGlowMgr, m_pCapsules) == 0xA0, "wrong pongLightGlowMgr layout");
static_assert(sizeof(pongLightGlowMgr) == 0x120, "size of pongLightGlowMgr");
#endif

namespace {

constexpr uint32_t kSquareType = 0x825C2EB0;
constexpr uint32_t kCapsuleType = 0x825C2EB4;

/** The lamps are less bright while a player is on fire. */
cmVec4 GetLevelColor(const cmVec4& color) {
    const float brightness = g_pLevelDataManager->GetLevelBrightness();
    return {color.x * brightness, color.y * brightness, color.z * brightness, color.w};
}

cmVec4 Cross(const cmVec4& a, const cmVec4& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f};
}

/** Zero stays zero. */
cmVec4 Normalized(const cmVec4& v) {
    const float square = rage::cmDot3(v, v);
    return square != 0.0f ? v * (1.0f / std::sqrt(square)) : cmVec4{};
}

void DrawVertex(const cmVec4& position, float u, float v) {
    g_grcImmediate.m_u = u;
    g_grcImmediate.m_v = v;
    grcVertex3(&position.x);
}

}  // namespace

// ── Round lamps ─────────────────────────────────────────────────────────────

// The function that creates an object is at 0x8237C8F8.

/** pongLightGlowSquare::IsType @ 0x8237C8A0 | size: 0x48 */
bool pongLightGlowSquare::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kSquareType);
}

/** pongLightGlowSquare::RegisterFields @ 0x8237C9A8 | size: 0xA8 */
void pongLightGlowSquare::RegisterFields() {
    RegisterSerializedField(this, "m_color", &m_color, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "m_pos", &m_pos, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_size", &m_size, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_levelPieceAttachment", &m_levelPieceAttachment, &g_enumFieldType, 0);
}

// ── Tubes ───────────────────────────────────────────────────────────────────

// The function that creates an object is at 0x8237CAA8.

/** pongLightGlowCapsule::IsType @ 0x8237CA50 | size: 0x48 */
bool pongLightGlowCapsule::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kCapsuleType);
}

/** pongLightGlowCapsule::RegisterFields @ 0x8237CB68 | size: 0xD0 */
void pongLightGlowCapsule::RegisterFields() {
    RegisterSerializedField(this, "m_color", &m_color, &g_vector4FieldType, 0);
    RegisterSerializedField(this, "m_posA", &m_posA, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_posB", &m_posB, &g_vectorFieldType, 0);
    RegisterSerializedField(this, "m_size", &m_size, &g_floatFieldType, 0);
    RegisterSerializedField(this, "m_levelPieceAttachment", &m_levelPieceAttachment, &g_enumFieldType, 0);
}

/**
 * pongLightGlowCapsule::Draw @ 0x8237CC38 | size: 0x428 (was pongBinkMovie_CC38_h)
 *
 * Three strips: the round end beyond A, the one beyond B, and the tube. The
 * tube repeats the middle column of the texture.
 */
void pongLightGlowCapsule::Draw() const {
    const cmVec4& cameraPosition = static_cast<const cameraViewport*>(g_pHudOverlay)->m_camera.m_aRows[3];
    const cmVec4 direction = Normalized(m_posA - m_posB);
    const cmVec4 side = Normalized(Cross(Normalized(m_posA - cameraPosition), direction)) * m_size;
    const cmVec4 along = direction * m_size;
    const cmVec4 color = GetLevelColor(m_color);

    grcBegin(grcdmTriangleStrip, 4);
    grcSetImmediateColor(&color.x);
    DrawVertex(m_posA - side + along, 0.0f, 0.0f);
    DrawVertex(m_posA + side + along, 0.0f, 1.0f);
    DrawVertex(m_posA - side, 0.5f, 0.0f);
    DrawVertex(m_posA + side, 0.5f, 1.0f);
    grcEnd();

    grcBegin(grcdmTriangleStrip, 4);
    grcSetImmediateColor(&color.x);
    DrawVertex(m_posB - side - along, 1.0f, 0.0f);
    DrawVertex(m_posB + side - along, 1.0f, 1.0f);
    DrawVertex(m_posB - side, 0.5f, 0.0f);
    DrawVertex(m_posB + side, 0.5f, 1.0f);
    grcEnd();

    grcBegin(grcdmTriangleStrip, 4);
    grcSetImmediateColor(&color.x);
    DrawVertex(m_posA - side, 0.5f, 0.0f);
    DrawVertex(m_posA + side, 0.5f, 1.0f);
    DrawVertex(m_posB - side, 0.5f, 0.0f);
    DrawVertex(m_posB + side, 0.5f, 1.0f);
    grcEnd();
}

// ── Manager ─────────────────────────────────────────────────────────────────

/** In the original a part of Create. */
pongLightGlowMgr::pongLightGlowMgr()
    : m_pSquareTexture(g_pGrcTextureFactory->Create("fx/tex/fx_light_glow")),
      m_pCapsuleTexture(g_pGrcTextureFactory->Create("fx/tex/fx_capsule_glow")) {}

/** pongLightGlowMgr::~pongLightGlowMgr @ 0x8237D060 | size: 0x78 */
pongLightGlowMgr::~pongLightGlowMgr() {
    if (m_pSquareTexture != nullptr) {
        m_pSquareTexture->Release();
    }
    if (m_pCapsuleTexture != nullptr) {
        m_pCapsuleTexture->Release();
    }
}

/** pongLightGlowMgr::Create @ 0x8237D0D8 | size: 0xF0 (was xe_D0D8) */
void pongLightGlowMgr::Create() {
    g_pLightGlowMgr = new pongLightGlowMgr;
}

/** pongLightGlowMgr::LoadGlows @ 0x8237D1C8 | size: 0x1F8 (was atSingleton_D1C8_g) */
void pongLightGlowMgr::LoadGlows() {
    const int levelCount = g_pLevelDataManager->m_levelCount;
    m_ppFiles = new XmlTree*[levelCount];
    for (int i = 0; i < levelCount; ++i) {
        m_ppFiles[i] = new XmlTree;
        m_ppFiles[i]->AddNodeType<pongLightGlowSquare>("pongLightGlowSquare");    // creator @ 0x8237C8F8
        m_ppFiles[i]->AddNodeType<pongLightGlowCapsule>("pongLightGlowCapsule");  // creator @ 0x8237CAA8
        LoadLevel(m_ppFiles[i], g_pLevelDataManager->GetLevel(i)->m_pName);
    }
}

/** pongLightGlowMgr::LoadLevel @ 0x8237D3C0 | size: 0x90 (was atSingleton_D3C0_g) */
void pongLightGlowMgr::LoadLevel(XmlTree* pTree, const char* pLevelName) {
    rage_debugLog("Loading light glows");
    fiAssetManager_PushFolder(&g_assetManager, "tune/level");
    char name[0x40];
    snprintf(name, sizeof(name), "%s_light_glows.xml", pLevelName);
    pTree->Load(name, 0, 1);
    --g_assetManager.m_folderDepth;
    rage_debugLog("light glow tuning load done...");
}

/** pongLightGlowMgr::SetLevel @ 0x8237D450 | size: 0xD8 (was fxAmbientMgr_D450_p46) */
void pongLightGlowMgr::SetLevel(int level) {
    m_squareCount = 0;
    m_capsuleCount = 0;
    const xmlNode* const pRoot = m_ppFiles[level]->m_pRoot;
    if (pRoot == nullptr) {
        return;
    }
    int squareCount = 0;
    int capsuleCount = 0;
    for (const xmlNode* pNode = pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        if (pNode->IsType(kSquareType)) {
            m_pSquares[squareCount++] = static_cast<const pongLightGlowSquare*>(pNode);
        }
        if (pNode->IsType(kCapsuleType)) {
            m_pCapsules[capsuleCount++] = static_cast<const pongLightGlowCapsule*>(pNode);
        }
    }
    m_squareCount = squareCount;
    m_capsuleCount = capsuleCount;
}

/** pongLightGlowMgr::Draw @ 0x8237D528 | size: 0x5E8 (was hudFlashBase_D528_g) */
void pongLightGlowMgr::Draw(bool isBelowFloor) {
    if (m_squareCount <= 0 && m_capsuleCount <= 0) {
        return;
    }
    const uint32_t visiblePieces = m_visiblePieces;
    const auto isDrawn = [visiblePieces, isBelowFloor](int piece, float height) {
        const int index = piece - 1 >= 0 ? piece - 1 : 0;
        return (visiblePieces & (1u << index)) != 0 && (isBelowFloor ? height < 0.0f : height >= 0.0f);
    };

    int drawnSquareCount = 0;
    for (int i = 0; i < m_squareCount; ++i) {
        if (isDrawn(m_pSquares[i]->m_levelPieceAttachment, m_pSquares[i]->m_pos.y)) {
            ++drawnSquareCount;
        }
    }

    const cmMatrix34& identity = *reinterpret_cast<const cmMatrix34*>(g_identityMatrix);
    static_cast<cameraViewport*>(g_pHudOverlay)->SetWorldMatrix(identity, identity);
    grcSetState(grcsBlendSet, grcbsAdd);
    grcSetState(grcsDepthWrite, 0);
    g_grcMaxLighting = grclmNone;
    if (g_grcState[grcsLighting] > grclmNone) {
        grcSetState(grcsLighting, grclmNone);
    }

    if (drawnSquareCount > 0) {
        grcSetTexture(m_pSquareTexture != nullptr ? m_pSquareTexture : g_pNoneTexture);
        g_grcSpriteFrames = g_grcGridFrames[0];
        grcBegin(grcdmQuads, 4 * drawnSquareCount);
        for (int i = 0; i < m_squareCount; ++i) {
            const pongLightGlowSquare& glow = *m_pSquares[i];
            if (isDrawn(glow.m_levelPieceAttachment, glow.m_pos.y)) {
                const cmVec4 color = GetLevelColor(glow.m_color);
                uint32_t packedColor;
                util_PackColorRGBA(&packedColor, &color.x);
                grcSprite_Draw(0, 0.0f, glow.m_pos.x, glow.m_pos.y, glow.m_pos.z, glow.m_size, glow.m_size,
                               packedColor);
            }
        }
        grcEnd();
    }

    if (m_capsuleCount > 0) {
        grcSetTexture(m_pCapsuleTexture != nullptr ? m_pCapsuleTexture : g_pNoneTexture);
        grcSetState(grcsCullMode, 0);
        grcState_FlushIfNeeded();
        for (int i = 0; i < m_capsuleCount; ++i) {
            const pongLightGlowCapsule& glow = *m_pCapsules[i];
            if (isDrawn(glow.m_levelPieceAttachment, glow.m_posA.y)) {
                glow.Draw();
            }
        }
        grcSetTexture(g_pNoneTexture);
    }
}
