/**
 * pcr_serve_blender.cpp - the serve animations of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The objects come out of a creature's resource file; the constructors that
 * take a rage::ResourceMap run over the loaded image and keep its values.
 */

#include "pcr_serve_blender.hpp"

#include "game/player/pong_player_internal.hpp"

#include <new>

using namespace pongGuest;

extern void* lbl_8203A928[];               // @ 0x8203A928  vtable of rage::xmlTree
extern "C" void rage_free(void* pointer);  // @ 0x820C00C0

namespace {

constexpr uint32_t TYPE_SERVE_DATA  = 0x825C9C70;
constexpr float    kRacketThickness = 0.006f;  // @ 0x825D30BC

/** Field types that exist only as addresses here. */
const void* FieldType(uint32_t address) {
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(address));
}
constexpr uint32_t kClipFieldType      = 0x825C9FA0;  // a clip by its name
constexpr uint32_t kServeTypeFieldType = 0x825C9FF0;  // "Forehand" or "Backhand"

/** Radius of the ball's bound, 0 when there is no ball. */
float BallRadius() {
    void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
    if (!ball)
        return 0.0f;
    void* archetype = ReadGuestPtr<void>(ball, 0x04);
    return FieldAt<float>(ReadGuestPtr<void>(archetype, 0x0C), 0x08);
}

}  // namespace

// ── pcrServeData ────────────────────────────────────────────────────────────

/** pcrServeData(map) @ 0x820DDB78 | size: 0x140 */
pcrServeData::pcrServeData(const rage::ResourceMap& map) : m_blends(map) {
    rage::Relocate(m_lowClip, map);
    rage::Relocate(m_highClip, map);
    for (int32_t i = 0; i < m_blends.m_count; ++i) {
        pcrSwingBlend*& blend = m_blends.m_data[i];
        rage::Relocate(blend, map);
        if (blend)
            new (blend) pcrSwingBlend(map);
    }
}

/** pcrServeData::IsType @ 0x820DDA00 | size: 0x20 — the base classes are not accepted. */
bool pcrServeData::IsType(uint32_t typeId) const {
    return typeId == TYPE_SERVE_DATA;
}

/** pcrServeData::RegisterFields @ 0x820DDA68 | size: 0x110 */
void pcrServeData::RegisterFields() {
    RegisterSerializedField(this, "ServeType", &m_serveType, FieldType(kServeTypeFieldType), 0);
    RegisterSerializedField(this, "ReleaseFrame", &m_releaseFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AnticipationFrame", &m_anticipationFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "ContactFrame", &m_contactFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "BlendOutFrame", &m_blendOutFrame, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "LowAnimName", &m_lowClip, FieldType(kClipFieldType), 0);
    RegisterSerializedField(this, "HighAnimName", &m_highClip, FieldType(kClipFieldType), 0);
    RegisterSerializedField(this, "AnimName", &m_lowClip, FieldType(kClipFieldType), 0);
}

/** pcrServeData::GetBallContactPosition @ 0x820DD978 | size: 0x78 (was game_D978) */
vec3 pcrServeData::GetBallContactPosition(int32_t blend) const {
    const pcrSwingBlend* mixture = m_blends.m_data[blend];
    const float distance = BallRadius() + kRacketThickness;
    const vec3& point  = mixture->m_contactPoint;
    const vec3& normal = mixture->m_contactNormal;
    return {__builtin_fmaf(normal.x, distance, point.x), __builtin_fmaf(normal.y, distance, point.y),
            __builtin_fmaf(normal.z, distance, point.z), __builtin_fmaf(normal._pad, distance, point._pad)};
}

// ── pcrServeBlender ─────────────────────────────────────────────────────────

template <class T> ServeList<T>::~ServeList() {
    if (this->m_capacity != 0)
        rage_free(this->m_data);
}

/** pcrServeBlender(map) @ 0x820DD568 | size: 0x388 */
pcrServeBlender::pcrServeBlender(const rage::ResourceMap& map)
    : m_serves(map), m_alternateServes(map), m_allServes(map), m_unk50{}, m_unk60{}, m_frame(map), m_blendFrame(map) {
    rage::Relocate(m_unkB0, map);
    m_tree = {lbl_8203A928, nullptr, nullptr, 0, 0};
    rage::Relocate(m_creature, map);
    xmlRoot::Restore(map, m_root);

    for (int32_t i = 0; i < m_allServes.m_count; ++i) {
        pcrServeData*& serve = m_allServes.m_data[i];
        rage::Relocate(serve, map);
        if (serve)
            new (serve) pcrServeData(map);
    }
    // These two lists hold only references to the same objects.
    for (int32_t i = 0; i < m_serves.m_count; ++i)
        rage::Relocate(m_serves.m_data[i], map);
    for (int32_t i = 0; i < m_alternateServes.m_count; ++i)
        rage::Relocate(m_alternateServes.m_data[i], map);

    m_serve = nullptr;
    m_unkD0 = 0;
    m_unkC8 = -1;
    m_tree.m_pRoot = m_root;
    for (int32_t i = 0; i < m_allServes.m_count; ++i)
        m_root->AppendChild(m_allServes.m_data[i]);
}

/** pcrServeBlender::~pcrServeBlender @ 0x820DCC60 | size: 0xC0 */
pcrServeBlender::~pcrServeBlender() {
    xmlTree_Destroy(&m_tree);
    rage_free(m_unkB0);
}
