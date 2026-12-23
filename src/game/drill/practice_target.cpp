/**
 * practice_target.cpp — targets drawn on the table, or on the floor, in training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/practice_target.hpp"

#include <algorithm>

#include "game/camera/camera_viewport.hpp"
#include "game/player/pong_player_internal.hpp"
#include "game/random_order.hpp"
#include "graphics/grc_draw.hpp"
#include "graphics/grc_immediate.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"

using rage::cmVec4;

extern "C" void  rage_free(void* memory);                                   // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);                       // @ 0x820C29E0
extern "C" uint32_t* util_PackColorRGBA(uint32_t* pColor, const float* pRgba);   // @ 0x8223F840
void Vector_RotateY(float* vector, float angle);                            // @ 0x8223AB70
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);   // @ 0x822E5908
extern "C" void grcState_SetTexture(int group, int stage, void* pTexture);             // @ 0x820F76F8 (was hudFlashBase_76F8_g)  selects a texture
extern "C" void* g_pNoneTexture;            // @ 0x825EBA20
extern void* g_pHudOverlay;                 // @ 0x825EBAA0  the current cameraViewport

extern float   g_tableTargetMargin;         // @ 0x8271A360  margin of the area tested last
extern int32_t g_tableTargetSetCount;       // @ 0x826063AC
extern pongDrawBucketManager* g_pDrawBucketManager;    // @ 0x826064F4

static int32_t  s_targetIndex;                              // @ 0x826063B0  target of the set in use
static uint32_t s_defaultColor = 0x3F0019EF;                // @ 0x825CA198  ARGB
static uint32_t s_hitColor = 0x3FFFFF00;                    // @ 0x825CA19C
// Lines between the areas of the target in use, as fractions of half the table.
static float s_columns[tableTarget::kLineCount] = {-1.0f, -0.33f, 0.33f, 1.0f};     // @ 0x825C99E0
static float s_rows[tableTarget::kLineCount] = {-1.0f, -0.78f, -0.59f, -0.4f};      // @ 0x825C99F0
static float s_areaHeight = 0.764f;                         // @ 0x825C9A00

static const float kActiveMargin = 0.025f;      // @ 0x825C8144, a writable global in the original

// ─────────────────────────────────────────────────────────────────────────────
// Files
// ─────────────────────────────────────────────────────────────────────────────

/** practiceTargetLook::practiceTargetLook @ 0x82113D10 | size: 0xE4 */
practiceTargetLook::practiceTargetLook() : m_pColor(new cmVec4{}), m_pAltColor(new cmVec4{}) {}

practiceTargetLook::~practiceTargetLook() {
    rage_free(m_pTextureName);
    delete m_pColor;
    delete m_pAltColor;
}

/** practiceTargetLook::Load @ 0x82113DF8 | size: 0x124 */
void practiceTargetLook::Load(rage::fiAsciiTokenizer& file) {
    if (fiAsciiTokenizer_CheckToken(&file, "TextureName", true)) {
        char name[0x40];
        file.GetToken(name, sizeof(name));
        m_pTextureName = rage_strDuplicate(name);
    }
    if (fiAsciiTokenizer_CheckToken(&file, "Color", true)) {
        file.GetVector4NoStage(&m_pColor->x);
    }
    if (fiAsciiTokenizer_CheckToken(&file, "AltColor", true)) {
        file.GetVector4NoStage(&m_pAltColor->x);
    }
    if (fiAsciiTokenizer_CheckToken(&file, "HeightOffset", true)) {
        m_heightOffset = file.GetFloat();
    }
}

tableTargetSet::~tableTargetSet() {
    if (m_count != 0) {
        delete[] m_pTargets;
    }
}

/** tableTargetSet::Load @ 0x82113F20 | size: 0x1E4 */
void tableTargetSet::Load(rage::fiAsciiTokenizer& file) {
    if (fiAsciiTokenizer_CheckToken(&file, "NumTargets", true)) {
        m_count = file.GetInt();
        m_pTargets = new tableTarget[m_count];
    }
    for (int i = 0; i < m_count; ++i) {
        for (int area = 0; area < tableTarget::kAreaCount; ++area) {
            const int32_t isActive = file.GetInt();
            m_pTargets[i].m_isActive[area] = isActive;
        }
        for (int line = 0; line < tableTarget::kLineCount; ++line) {
            const float column = file.GetFloat();
            m_pTargets[i].m_columns[line] = column;
        }
        for (int line = 0; line < tableTarget::kLineCount; ++line) {
            const float row = file.GetFloat();
            m_pTargets[i].m_rows[line] = row;
        }
    }
}

/** Reads red, green, blue and alpha from 0 to 1. */
static uint32_t ReadColor(rage::fiAsciiTokenizer& file) {
    const float red = file.GetFloat();
    const float green = file.GetFloat();
    const float blue = file.GetFloat();
    const float alpha = file.GetFloat();
    const auto toByte = [](float value) { return static_cast<uint32_t>(static_cast<int32_t>(value * 255.0f)) & 0xFF; };
    return toByte(alpha) << 24 | toByte(red) << 16 | toByte(green) << 8 | toByte(blue);
}

/** gmPracticeTarget::Load @ 0x82112DF8 | size: 0x4B4 [vtable slot 1] */
void gmPracticeTarget::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "$/fx");
    if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, "fx_target", "fx", false, true)) {
        rage::fiAsciiTokenizer file;
        file.Start("fx_target", pStream);
        m_look.Load(file);
        fiStreamBuf_Close(pStream);
    }
    if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, "fx_target2", "fx", false, true)) {
        rage::fiAsciiTokenizer file;
        file.Start("fx_target2", pStream);
        m_look2.Load(file);
        fiStreamBuf_Close(pStream);
    }

    int32_t largestSet = 0;
    if (fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, "practice_targets", "fx", false, true)) {
        rage::fiAsciiTokenizer file;
        file.Start("practice_targets", pStream);
        if (fiAsciiTokenizer_CheckToken(&file, "NumSets", true)) {
            g_tableTargetSetCount = file.GetInt();
            m_pSets = new tableTargetSet[g_tableTargetSetCount];
            if (fiAsciiTokenizer_CheckToken(&file, "TargetDefaultColor", true)) {
                s_defaultColor = ReadColor(file);
            }
            if (fiAsciiTokenizer_CheckToken(&file, "TargetHitColor", true)) {
                s_hitColor = ReadColor(file);
            }
            for (int i = 0; i < g_tableTargetSetCount; ++i) {
                if (fiAsciiTokenizer_CheckToken(&file, "Set", true)) {
                    char brace[0x40];
                    brace[0] = '\0';
                    file.GetToken(brace, sizeof(brace));
                    m_pSets[i].Load(file);
                    brace[0] = '\0';
                    file.GetToken(brace, sizeof(brace));
                    largestSet = std::max(largestSet, m_pSets[i].m_count);
                }
            }
        }
        fiStreamBuf_Close(pStream);
    }
    m_pOrder->Init(largestSet, false, true);
    --g_assetManager.m_folderDepth;

    // Nothing is loaded from here.
    fiAssetManager_PushFolder(&g_assetManager, "$/fx/tex");
    --g_assetManager.m_folderDepth;
}

// ─────────────────────────────────────────────────────────────────────────────
// Creation
// ─────────────────────────────────────────────────────────────────────────────

/** gmPracticeTarget::gmPracticeTarget @ 0x82112B58 | size: 0x114 */
gmPracticeTarget::gmPracticeTarget() {
    m_sortKey = 0.0f;
    m_unk08 = 0;
    m_lightGroup = -1;
    m_pOrder = new randomOrder;
    UpdateAreas();
}

/** gmPracticeTarget::~gmPracticeTarget @ 0x82112CC0 | size: 0x138; the deleting destructor is 0x82112C70 */
gmPracticeTarget::~gmPracticeTarget() {
    m_unk1C = 0;
    m_unk20 = 0;
    delete[] m_pSets;
    m_pSets = nullptr;
    g_tableTargetSetCount = 0;
    delete m_pOrder;
}

// ─────────────────────────────────────────────────────────────────────────────
// Drawing
// ─────────────────────────────────────────────────────────────────────────────

/** gmPracticeTarget::Show @ 0x82113448 | size: 0x48 [vtable slot 2] */
void gmPracticeTarget::Show() {
    if (m_isVisible && m_isEnabled) {
        m_sortKey = 0.0f;
        m_unk08 = 0;
        pongDrawBucket_AddEntry(g_pDrawBucketManager, static_cast<pongRenderable*>(this), 4);
    }
}

/** DrawAreaCorner @ 0x82112A58 | size: 0xA4. The callers pass a height, but it is not used. */
static void DrawAreaCorner(float x, float /*height*/, float z) {
    grcImmediateState& state = g_grcImmediate;
    if (state.m_wantedCount == 0 || state.m_pNextVertex != nullptr) {
        grcImmediateVertex& vertex = *state.m_pNextVertex++;
        vertex.m_position[0] = x;
        vertex.m_position[1] = s_areaHeight;
        vertex.m_position[2] = z;
        vertex.m_color = g_grcImmediateColor;
        vertex.m_normal[0] = state.m_normalX;
        vertex.m_normal[1] = state.m_normalY;
        vertex.m_normal[2] = state.m_normalZ;
        vertex.m_u = state.m_u;
        vertex.m_v = state.m_v;
    }
    ++state.m_vertexCount;
}

/** gmPracticeTarget::Draw @ 0x82113490 | size: 0x320 [slot 0 of pongRenderable] */
void gmPracticeTarget::Draw(int /*bucket*/) {
    const rage::cmMatrix34 identity = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};
    cameraViewport* const pViewport = static_cast<cameraViewport*>(g_pHudOverlay);
    pViewport->SetWorldMatrix(identity, identity);
    pViewport->SetWorldMatrix(identity, identity);
    grcSetLighting(0);
    grcState_FlushIfNeeded();

    const float radius = m_radius;
    uint32_t color;
    util_PackColorRGBA(&color, m_wasHit ? &m_look.m_pAltColor->x : &m_look.m_pColor->x);

    if (m_showsAreas) {
        for (int i = 0; i < tableTarget::kAreaCount; ++i) {
            if (g_tableTargetActive[i] == 1) {
                g_grcImmediateColor = m_wasHit ? s_hitColor : s_defaultColor;
                grcBegin(grcdmTriangleStrip, 4);
                for (const tableTargetArea::Corner& corner : g_tableTargetAreas[i].m_corners) {
                    DrawAreaCorner(corner.m_x, s_areaHeight, corner.m_z);
                }
                grcEnd();
            }
        }
        pongDrawBucket_SetDefaultSamplerStates();
        return;
    }

    // A circle with a cross in it
    const cmVec4 center = {m_position[0], m_position[1], m_position[2], 0.0f};
    cmVec4 axisX = {1.0f, 0.0f, 0.0f, 0.0f};
    cmVec4 axisZ = {0.0f, 0.0f, 1.0f, 0.0f};
    Vector_RotateY(&axisX.x, m_angle);
    Vector_RotateY(&axisZ.x, m_angle);
    grcState_SetDefaults();
    grcState_SetTexture(0, 0, g_pNoneTexture);
    g_grcImmediateColor = color;
    grcDrawCircle(radius, center, axisX, axisZ);
    axisX = axisX * radius;
    axisZ = axisZ * radius;
    grcDrawLine(center - axisX, center + axisX, color);
    grcDrawLine(center - axisZ, center + axisZ, color);
    pongDrawBucket_SetDefaultSamplerStates();
}

// ─────────────────────────────────────────────────────────────────────────────
// Targets
// ─────────────────────────────────────────────────────────────────────────────

/** gmPracticeTarget::UpdateAreas @ 0x821132B0 | size: 0x194 */
void gmPracticeTarget::UpdateAreas() {
    const float halfWidth = TableDims()->m_extentX * 0.5f;
    const float halfLength = TableDims()->m_extentZ * 0.5f;
    for (int i = 0; i < tableTarget::kAreaCount; ++i) {
        const int column = i % 3;
        const int row = i / 3;
        const float minX = s_columns[column] * halfWidth;
        const float maxX = s_columns[column + 1] * halfWidth;
        const float minZ = s_rows[row] * halfLength;
        const float maxZ = s_rows[row + 1] * halfLength;
        g_tableTargetAreas[i] = {{{minX, minZ}, {minX, maxZ}, {maxX, minZ}, {maxX, maxZ}}};
    }
}

/** gmPracticeTarget::SelectSet @ 0x821137B0 | size: 0x2E8 */
void gmPracticeTarget::SelectSet(int32_t setId, int32_t /*unk1*/, int32_t /*unk2*/) {
    gmPracticeTarget* const self = g_pTableTargets;
    if (setId != self->m_setId) {
        self->m_setId = setId;
        self->m_pOrder->SetCount(self->m_pSets[setId].m_count);
    }

    s_targetIndex = self->m_pOrder->Next();
    const tableTarget& target = self->m_pSets[self->m_setId].m_pTargets[s_targetIndex];
    std::copy(target.m_isActive, target.m_isActive + tableTarget::kAreaCount, g_tableTargetActive);
    std::copy(target.m_columns, target.m_columns + tableTarget::kLineCount, s_columns);
    std::copy(target.m_rows, target.m_rows + tableTarget::kLineCount, s_rows);
    self->UpdateAreas();
}

/** gmPracticeTarget::SetRandomPosition @ 0x82113A98 | size: 0x110 */
void gmPracticeTarget::SetRandomPosition(int32_t /*unk*/) {
    constexpr float kRandomScale = 1.1920929e-07f;          // @ 0x82079E68
    constexpr float kRadius = 0.2f;                         // @ 0x825C8084, a writable global in the original
    constexpr float kNetDistance = 0.2f;

    const float maxX = TableDims()->m_extentX * 0.5f - kRadius;
    const float minX = kRadius - TableDims()->m_extentX * 0.5f;
    const float minZ = kRadius - TableDims()->m_extentZ * 0.5f;
    const float randomX = static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
    const float randomZ = static_cast<float>(NextRandom() & 0x7FFFFF) * kRandomScale;
    const float target[4] = {
        (maxX - minX) * randomX + minX,
        TableDims()->m_surfaceY,
        randomZ * (minZ + kNetDistance) - kNetDistance,
        kRadius,
    };
    SetPosition(target);
}

/** gmPracticeTarget::SetPosition @ 0x82113BA8 | size: 0x8C */
void gmPracticeTarget::SetPosition(const float target[4]) {
    m_position[0] = target[0];
    m_position[1] = target[1];
    m_position[2] = target[2];
    m_radius = target[3];

    if (m_isOnTable) {
        const float halfWidth = TableDims()->m_extentX * 0.5f;
        const float halfLength = TableDims()->m_extentZ * 0.5f;
        m_position[0] = pongGuest::ClampToRange(m_position[0], -halfWidth, halfWidth);
        m_position[2] = pongGuest::ClampToRange(m_position[2], -halfLength, halfLength);
    }
    m_position[1] = m_look.m_heightOffset + m_position[1];
}

/** gmPracticeTarget::Contains @ 0x82113C38 | size: 0xD4 */
bool gmPracticeTarget::Contains(float /*radius*/, const float position[3]) {
    for (int i = 0; i < tableTarget::kAreaCount; i++) {
        const tableTargetArea& area = g_tableTargetAreas[i];
        const bool isActive = g_tableTargetActive[i] == 1;
        const float margin = isActive ? kActiveMargin : 0.0f;
        g_tableTargetMargin = margin;

        if (isActive && position[0] >= area.MinX() - margin && position[0] <= area.MaxX() + margin &&
            position[2] >= area.MinZ() - margin && position[2] <= area.MaxZ() + margin) {
            m_wasHit = true;
            return true;
        }
    }
    return false;
}
