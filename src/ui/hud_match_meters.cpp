/**
 * hud_match_meters.cpp — the meters of the players and the names over their heads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "hud_match.hpp"

#include <cmath>

#include "game/ball/pong_ball.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "game/network/pong_network_helpers.hpp"
#include "game/player/pong_player.hpp"
#include "hud_match_internal.hpp"

using namespace hudMatch;
using rage::swfCONTEXT;
using rage::swfVALUE;

extern void* g_pCameraMgr;                  // @ 0x8260641C  pongCameraMgr
extern void* g_pMatchConfig;                // @ 0x8271A32C  ActiveCamera
extern bool pongLiveManager_IsGamerSignedIn(const void* gamer);     // @ 0x823695A8
extern int WrapInclusive(int value, int low, int high);             // @ 0x820DC4E8
extern int RoundToInt(float value);         // @ 0x8210CB88
/** 2 when the point is in front of the camera and inside of the picture. @ 0x821528D8 */
int grcViewport_ProjectPoint(const float (&point)[3], float& x, float& y, const cameraMatrix44& pointToView,
                             const cameraViewport& viewport);
extern netGamerId* PongNetRoundRobinCoordinator_CF68_g(void* sessionManager);   // @ 0x823ACF68  id of the opponent

namespace {

constexpr float kHalfPi = 1.57079637f;
constexpr float kFadeSpeed = 300.0f;        // percent of the full alpha in a second
constexpr int kFullAlpha = 100;

pongPlayer* GetPlayer(int side) {
    const plrPlayerMgr* const players = static_cast<const plrPlayerMgr*>(g_pPlayerMgr);
    return reinterpret_cast<pongPlayer*>(players->m_pPlayers[players->m_slotPlayers[side]]);
}

const pongCreature* GetCreature(int side) {
    const plrPlayerMgr* const players = static_cast<const plrPlayerMgr*>(g_pPlayerMgr);
    const PlayerView* const player = players->m_pPlayers[players->m_slotPlayers[side]];
    return player != nullptr ? reinterpret_cast<const pongCreature*>(player->m_pUnk1C4) : nullptr;
}

/** The place of the head's bone. */
const float (&GetHeadPosition(const pongCreature& creature))[3] {
    const float* const matrix = creature.m_skeleton->m_boneMatrices[creature.m_headBone->m_index];
    return *reinterpret_cast<const float (*)[3]>(matrix + 12);
}

/** One step of a fade. */
float Fade(float alpha, bool isShown) {
    const float step = g_cm_unwarpedFrameTime * kFadeSpeed;
    return ClampPercent(isShown ? step + alpha : alpha - step);
}

int RoundAlpha(float alpha) {
    return static_cast<int>(alpha < 0.0f ? alpha - 0.5f : alpha + 0.5f);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Meters
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::UpdateMeters @ 0x822F2588 | size: 0x5F8 (was SinglesNetworkClient_2588_g) */
void hudHUD::UpdateMeters() {
    constexpr float kMeterFull = 0.999899983f;
    swfCONTEXT* const movie = GetFlashContext();
    char name[0x20];
    name[0] = '\0';

    for (int i = 0; i < kPlayerCount; ++i) {
        pongPlayer* const player = GetPlayer(i);
        if (player == nullptr) {
            continue;
        }
        const int number = i + 1;
        rage_snprintf(name, sizeof(name), "ITZ_p%d", number);
        movie->SetInt(name, static_cast<int32_t>(player->m_focusMeter * 0.1f));
        rage_snprintf(name, sizeof(name), "ghostITZ_p%d", number);
        movie->SetInt(name, static_cast<int32_t>(player->m_unk1870 * 0.1f));

        rage_snprintf(name, sizeof(name), "intensity_p%d", number);
        player->m_unk1954 = std::min(std::max(player->m_unk1954, 0.0f), 1.0f);
        movie->SetInt(name, static_cast<int32_t>(player->m_unk1954 * 100.0f));
        rage_snprintf(name, sizeof(name), "intensity_ghost_p%d", number);
        player->m_unk1958 = std::min(std::max(player->m_unk1958, 0.0f), 1.0f);
        movie->SetInt(name, static_cast<int32_t>(player->m_unk1958 * 100.0f));

        int32_t color;
        if (g_pGameData->m_unkAC[i][2].m_isSet) {
            color = m_specialFocusColor;
        } else if (player->m_unk1888 == 0) {
            color = m_focusColors[0];
        } else if (player->m_unk1888 == 1) {
            color = m_focusColors[1];
        } else {
            color = m_focusColors[2];
        }
        rage_snprintf(name, sizeof(name), "focusColor_p%d", number);
        movie->SetInt(name, color);

        const bool isFlashing = player->m_unk195C || player->m_unk195D || player->m_unk1960 >= 1.0f;
        rage_snprintf(name, sizeof(name), "flashingIntensity_p%d", number);
        movie->SetInt(name, isFlashing ? 1 : 0);

        const int side = player->m_inputSlotIdx;
        const gdGameData::NotifiedFlag (&states)[3] = g_pGameData->m_unkAC[side];
        if (states[0].m_isSet || states[1].m_isSet || states[2].m_isSet) {
            rage_snprintf(name, sizeof(name), "focus_alpha_p%d", side + 1);
            GetFlashContext()->SetInt(name, kFullAlpha);
            PulseAlpha(side, 1.0f);
        } else if (player->m_focusMeter * 0.001f > kMeterFull) {
            rage_snprintf(name, sizeof(name), "P%d_alpha", side + 1);
            GetFlashContext()->SetInt(name, kFullAlpha);
            PulseFocusAlpha(side, 1.0f);
        } else {
            m_pulsePhases[i] = kHalfPi;
            m_focusPulsePhases[i] = kHalfPi;
            int32_t alpha = 0;
            int32_t focusAlpha = 0;
            rage_snprintf(name, sizeof(name), "P%d_alpha", side + 1);
            movie->ReadInt(name, &alpha);
            rage_snprintf(name, sizeof(name), "focus_alpha_p%d", side + 1);
            movie->ReadInt(name, &focusAlpha);
            if (alpha < kFullAlpha) {
                RaiseAlpha("P%d_alpha", side);
            }
            if (focusAlpha < kFullAlpha) {
                RaiseAlpha("focus_alpha_p%d", side);
            }
        }
    }
}

/** Expanded inline in the original. */
void hudHUD::RaiseAlpha(const char* format, int player) {
    char name[0x20];
    name[0] = '\0';
    rage_snprintf(name, sizeof(name), format, player + 1);
    int32_t alpha = 0;
    GetFlashContext()->ReadInt(name, &alpha);
    GetFlashContext()->SetInt(name, std::min(std::max(alpha + 1, 0), kFullAlpha));
}

/** hudHUD::PulseAlpha @ 0x822EF598 | size: 0xF0 (was SinglesNetworkClient_F598_g) */
void hudHUD::PulseAlpha(int player, float /*unused*/) {
    char name[0x20];
    name[0] = '\0';
    m_pulsePhases[player] += 0.1f;
    const float strength = std::min(std::max(1.0f - std::fabs(std::sin(m_pulsePhases[player])), 0.0f), 1.0f);
    rage_snprintf(name, sizeof(name), "P%d_alpha", player + 1);
    GetFlashContext()->SetInt(name, static_cast<int32_t>(100.0f - strength * 80.0f));
}

/** hudHUD::PulseFocusAlpha @ 0x822EF688 | size: 0xF0 (was SinglesNetworkClient_F688_g) */
void hudHUD::PulseFocusAlpha(int player, float /*unused*/) {
    char name[0x20];
    name[0] = '\0';
    m_focusPulsePhases[player] += 0.1f;
    const float strength = std::min(std::max(1.0f - std::fabs(std::sin(m_focusPulsePhases[player])), 0.0f), 1.0f);
    rage_snprintf(name, sizeof(name), "focus_alpha_p%d", player + 1);
    GetFlashContext()->SetInt(name, static_cast<int32_t>(100.0f - strength * 75.0f));
}

/** hudHUD::AreMetersOff @ 0x822F9478 | size: 0x58 (was io_9478). By a cheat, which does not work in a network match. */
bool hudHUD::AreMetersOff() {
    return !g_pGameData->IsOnlineMatch() && lbl_825C5EC8[kCheatNoMeters].m_bEntered;
}

/** hudHUD::ShowMeters @ 0x822F61D0 | size: 0xB8 (was io_61D0) */
void hudHUD::ShowMeters(bool isShown, bool isImmediate) {
    m_bMetersShown = isShown;
    if (!isShown) {
        m_unkDA8 = false;
    }
    if (isImmediate) {
        const bool isVisible = isShown && m_spectatorMode != SPECTATOR_WATCHING
                               && m_spectatorMode != SPECTATOR_WAITING && !AreMetersOff();
        m_metersAlpha = isVisible ? 100.0f : 0.0f;
    }
}

/** Expanded inline in Update in the original. */
void hudHUD::UpdateMetersAlpha() {
    if (m_spectatorMode == SPECTATOR_WATCHING || m_spectatorMode == SPECTATOR_WAITING || AreMetersOff()) {
        m_metersAlpha = 0.0f;
    } else {
        m_metersAlpha = Fade(m_metersAlpha, m_bMetersShown);
    }
}

/** hudHUD::PlaceServeMeter @ 0x822F2B80 | size: 0x128 (was SinglesNetworkClient_2B80_g) */
void hudHUD::PlaceServeMeter() {
    if (m_server < 0 || static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera == nullptr) {
        return;
    }
    const int x = RoundToInt(m_serveMeterX);
    GetFlashContext()->SetInt("ServeMeterX", x);
    const int y = RoundToInt(m_serveMeterY);
    GetFlashContext()->SetInt("ServeMeterY", y);
    const int32_t timer = static_cast<int32_t>(GetPlayer(m_server)->m_unk19C8);
    GetFlashContext()->SetInt("playerServeTimer", timer);
    GetFlashContext()->SetInt("ServeMeterscale", m_serveMeterScale);
}

/** hudHUD::StartServeMeter @ 0x822F4938 | size: 0x188 (was SinglesNetworkClient_4938_g) */
void hudHUD::StartServeMeter() {
    m_serveMeterX = 0.0f;
    m_serveMeterY = 0.0f;
    m_unkFC = g_pGameData->m_unk40[m_server] == static_cast<const ActiveCamera*>(g_pMatchConfig)->m_unk05;

    const pongPlayer* const player = GetPlayer(m_server);
    const int32_t spin = static_cast<int32_t>(player->m_unk19C8);
    if (g_playerShots[player->m_inputSlotIdx].m_hit.m_isServeMeterLeft) {
        m_serveMeterX = 790.0f;
        m_serveMeterY = 510.0f;
    } else {
        m_serveMeterX = 575.0f;
        m_serveMeterY = 520.0f;
    }
    PlaceServeMeter();
    ShowServeMeter(GetFlashContext(), true);
    GetFlashContext()->SetInt("playersSpin", spin);
    GetFlashContext()->SetInt("spinalpha", 1);
}

/** hudHUD::StopServeMeter @ 0x822F4AC0 | size: 0x90 (was SinglesNetworkClient_4AC0_g) */
void hudHUD::StopServeMeter() {
    m_skipDelay = 0.0f;
    m_bLet = false;
    MatchFlashLock lock(this);
    ShowServeMeter(GetFlashContext(), false);
}

/** hudHUD::ShowServeMeter @ 0x822F95B0 | size: 0xA8 (was SinglesNetworkClient_95B0_g) */
void hudHUD::ShowServeMeter(swfCONTEXT* movie, bool isShown) {
    if (!AreMetersOff()) {
        movie->SetInt("toggleServeMeter", isShown ? 1 : -1);
    }
}

/** hudHUD::SetServe @ 0x822F1408 | size: 0xA0 (was SinglesNetworkClient_SetFloatContextProperty) */
void hudHUD::SetServe(float value) {
    MatchFlashLock lock(this);
    GetFlashContext()->SetInt("playersServe", static_cast<int32_t>(value));
}

/** hudHUD::SetRallyCommand @ 0x822F94D0 | size: 0xE0 (was SinglesNetworkClient_94D0_g) */
void hudHUD::SetRallyCommand(swfCONTEXT* movie, int command) {
    if (AreMetersOff()) {
        return;
    }
    if (command == RALLY_START) {
        m_bCountsRally = true;
    } else if (command == RALLY_COUNT) {
        if (!m_bCountsRally) {
            return;
        }
    } else if (command == RALLY_STOP) {
        if (!m_bCountsRally) {
            return;
        }
        m_bCountsRally = false;
    }
    movie->SetInt("rallyCommand", command);
}

/** hudHUD::SetRallyCount @ 0x822F4D08 | size: 0x130 (was SinglesNetworkClient_4D08_g) */
void hudHUD::SetRallyCount(int count) {
    constexpr int kMaxCount = 9999;     // that there is room for

    MatchFlashLock lock(this);
    if (count > kMaxCount) {
        SetRallyCommand(GetFlashContext(), RALLY_STOP);
    } else {
        SetRallyCommand(GetFlashContext(), RALLY_COUNT);
        GetFlashContext()->SetInt("rallyCount", count);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Gamertags
// ─────────────────────────────────────────────────────────────────────────────

/** hudHUD::ShowGamertags @ 0x822F6558 | size: 0x78 (was io_6558) */
void hudHUD::ShowGamertags(bool isShown) {
    m_bGamertagsShown = (g_pGameData->IsOnlineMatch() || lbl_825C5EC8[kCheatGamertags].m_bEntered) && isShown;
}

/** Null when nobody is there. Expanded inline in the original. */
const char* hudHUD::FindGamertagName(int player, char (&text)[kTextSize]) {
    if (g_pGameData->IsOnlineMatch()) {
        const netGamerId* gamer;
        if (pongnet::PongNet::Get()->m_clientIndex == pongnet::PongNet::kSpectator) {
            gamer = &GetSpectatorClient()->m_gamers[player == 0 ? 0 : 1];
        } else {
            const int number = player == 0 ? g_pLiveManager->m_sessions[0].m_ownPlayer : g_pLiveManager->m_opponentPlayer;
            if (!pongnet::IsKnownPlayer(0, number)) {
                return nullptr;
            }
            // The original uses a bad pointer without a controller.
            gamer = player == 0 ? &g_pLiveManager->m_gamers[g_pInputDataMgr->m_activeIndex].GetId()
                                : PongNetRoundRobinCoordinator_CF68_g(g_pLiveManager);
        }
        return gamer != nullptr ? FindGamerName(gamer->m_name) : nullptr;
    }

    switch (g_pGameData->m_controlModes[player]) {
    case gdGameData::CONTROL_HUMAN: {
        const uint32_t controller = static_cast<uint32_t>(g_pInputDataMgr->m_playerControllers[player]);
        if (controller < static_cast<uint32_t>(kControllerCount)) {
            const pongLiveManager::Gamer& gamer = g_pLiveManager->m_gamers[controller];
            if (pongLiveManager_IsGamerSignedIn(&gamer)) {
                return gamer.GetName();
            }
        }
        char format[kTextSize];
        CopyLocalizedText("stxt_no_name", format, sizeof(format));
        rage_snprintf(text, sizeof(text), format, player + 1);
        return text;
    }
    case gdGameData::CONTROL_CPU:
        CopyLocalizedText("stxt_cpu", text, sizeof(text));
        return text;
    default:
        return nullptr;
    }
}

/** hudHUD::SetGamertagNames @ 0x822F65D0 | size: 0x488 (was SinglesNetworkClient_65D0_g) */
void hudHUD::SetGamertagNames(bool keepsPlaces) {
    if (!keepsPlaces) {
        m_bGamertagsShown = false;
    }
    MatchFlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    for (int i = 0; i < kPlayerCount; ++i) {
        hudGamertag& gamertag = m_gamertags[i];
        if (!keepsPlaces) {
            gamertag.ClearName();
            gamertag.Reset(i == 1);
        }
        char text[kTextSize];
        const char* const name = FindGamertagName(i, text);
        rage::swfFILE* const file = GetMovieFile();
        if (name != nullptr) {
            gamertag.SetName(name, file);
        } else {
            gamertag.ClearName();
        }

        char variable[0x10];
        rage_snprintf(variable, sizeof(variable), "Gamertag%d", i + 1);
        const swfVALUE value(static_cast<const char*>(gamertag.m_name));
        const swfVALUE* const properties = movie->FindVariable(variable);
        const swfVALUE* const names = movie->FindVariable("Gamertags");
        SetElement(*properties, 0, value);
        SetElement(*names, i, value);
        SetElement(*properties, 4, swfVALUE(0));
    }
}

/** hudHUD::UpdateGamertags @ 0x822F6A58 | size: 0x530 (was SinglesNetworkClient_6A58_g) */
void hudHUD::UpdateGamertags() {
    constexpr int kInPicture = 2;

    for (int i = 0; i < kPlayerCount; ++i) {
        hudGamertag& gamertag = m_gamertags[i];
        if (!m_bGamertagsShown && !(gamertag.m_alpha > 0.0f)) {
            continue;
        }
        MatchFlashLock lock(this);
        swfCONTEXT* const movie = GetFlashContext();
        const cameraViewport& viewport = *static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pView->m_pCamera->m_pViewport;

        float headX = 0.0f;
        float headY = 0.0f;
        const pongCreature* const creature = GetCreature(i);
        if (creature != nullptr && creature->m_isVisible
            && grcViewport_ProjectPoint(GetHeadPosition(*creature), headX, headY, viewport.m_view, viewport)
                   == kInPicture) {
            gamertag.AddPoint(headX, headY);
        } else {
            gamertag.Reset(i == 1);
        }

        char variable[0x10];
        rage_snprintf(variable, sizeof(variable), "Gamertag%d", i + 1);
        const swfVALUE* const properties = movie->FindVariable(variable);
        const int height = static_cast<int>(viewport.m_height * viewport.m_window.m_height);
        const int width = static_cast<int>(viewport.m_width * viewport.m_window.m_width);
        if (gamertag.Place(headX, headY, width, height)) {
            gamertag.m_alpha = Fade(gamertag.m_alpha, m_bGamertagsShown);
            const float x = gamertag.m_isPlaced ? gamertag.m_x : 0.0f;
            float y = gamertag.m_isPlaced ? gamertag.m_y : 0.0f;
            const hudGamertag& first = m_gamertags[0];
            if (i == 1
                && (gamertag.HasCornerInside(gamertag, first) || gamertag.HasCornerInside(first, gamertag))) {
                const float firstX = first.m_isPlaced ? first.m_x : 0.0f;
                const float firstY = first.m_isPlaced ? first.m_y : 0.0f;
                rage_debugLog("Gamer Tags Intersect: (%d,%d,%f) --> (%d,%d,%f)", static_cast<int>(firstX),
                              static_cast<int>(firstY), first.m_halfWidth, static_cast<int>(x), static_cast<int>(y),
                              gamertag.m_halfWidth);
                y = firstY - first.m_halfHeight * 2.0f;
            }
            SetElement(*properties, 1, swfVALUE(x));
            SetElement(*properties, 2, swfVALUE(y));
            SetElement(*properties, 3, swfVALUE(100));
        }
        SetElement(*properties, 4, swfVALUE(RoundAlpha(gamertag.m_alpha)));
    }
}

/** hudGamertag::Reset @ 0x822F8D10 | size: 0x60 (was game_8D10) */
void hudGamertag::Reset(bool isSecond) {
    m_end = 0;
    m_first = 0;
    m_alpha = 0.0f;
    m_side = isSecond ? 1.0f : -1.0f;
    m_x = 0.0f;
    m_y = 0.0f;
    m_isPlaced = false;
}

void hudGamertag::ClearName() {
    m_halfHeight = 0.0f;
    m_name[0] = '\0';
    m_halfWidth = 0.0f;
}

/** hudGamertag::SetName @ 0x822F8F40 | size: 0x160 (was game_8F40) */
void hudGamertag::SetName(const char* name, rage::swfFILE* movie) {
    if (movie == nullptr) {
        ClearName();
        return;
    }
    CopyText(m_name, name, kNameSize);

    // The font and the scale the movie uses.
    constexpr const char* kFontName = "Samson";
    constexpr float kFontSize = 92.0f;
    constexpr float kScale = 0.225f;
    const float stretch = GetMovieAspect() == 0 ? 1.33f : 1.0f;
    m_halfWidth = movie->MeasureText(kFontName, kFontSize, m_name) * stretch * kScale * 0.5f;
    m_halfHeight = movie->MeasureText(kFontName, kFontSize, "W") * stretch * kScale * 0.5f;
}

void hudGamertag::AddPoint(float x, float y) {
    m_points[m_end].m_x = x;
    m_points[m_end].m_y = y;
    m_end = (m_end + 1) % kPointCount;
    if (m_end == m_first) {
        m_first = WrapInclusive(m_first + 1, 0, kPointCount - 1);
    }
}

/** Expanded inline in the original. */
float hudGamertag::KeepOffHead(float x, float headX) const {
    constexpr float kMargin = 70.0f;
    const float distance = m_halfWidth + kMargin;
    if ((m_side > 0.0f && x < distance + headX) || (m_side < 0.0f && x > headX - distance)) {
        return m_side * distance + headX;
    }
    return x;
}

/** hudGamertag::Place @ 0x822F8D70 | size: 0x1D0 (was game_8D70) */
bool hudGamertag::Place(float headX, float /*headY*/, int width, int height) {
    constexpr float kMargin = 70.0f;

    float sumX = 0.0f;
    float sumY = 0.0f;
    int count = 0;
    for (int i = m_first; i != m_end; i = (i + 1) % kPointCount) {
        sumX += m_points[i].m_x;
        sumY += m_points[i].m_y;
        ++count;
    }
    if (count <= 0) {
        return false;
    }

    const float meanX = 1.0f / static_cast<float>(count) * sumX;
    const float distance = m_halfWidth + kMargin;
    m_x = KeepOffHead(m_side * distance + meanX, headX);
    m_y = 1.0f / static_cast<float>(count) * sumY;

    // Changes the side at the edge of the picture. The left edge is a part of the height in the original, too.
    if ((m_side > 0.0f && m_halfWidth + m_x >= static_cast<float>(width) * 0.9f)
        || (m_side < 0.0f && m_x - m_halfWidth <= static_cast<float>(height) * 0.1f)) {
        m_side = -m_side;
        m_x = KeepOffHead(m_side * distance + meanX, headX);
    }
    m_isPlaced = true;
    return true;
}

/** hudGamertag::HasCornerInside @ 0x822F90A0 | size: 0x128 (was SinglesNetworkClient_90A0_wrh) */
bool hudGamertag::HasCornerInside(const hudGamertag& area, const hudGamertag& other) const {
    if (!area.m_isPlaced || !other.m_isPlaced) {
        return false;
    }
    const float left = area.m_x - area.m_halfWidth;
    const float right = area.m_halfWidth + area.m_x;
    const float bottom = area.m_halfHeight + area.m_y;
    const float top = area.m_y - area.m_halfHeight;
    const Point corners[] = {
        {other.m_x - other.m_halfWidth, other.m_y - other.m_halfHeight},
        {other.m_x + other.m_halfWidth, other.m_y - other.m_halfHeight},
        {other.m_x + other.m_halfWidth, other.m_y + other.m_halfHeight},
        {other.m_x - other.m_halfWidth, other.m_y + other.m_halfHeight},
    };
    for (const Point& corner : corners) {
        if (corner.m_x <= right && corner.m_x >= left && corner.m_y <= bottom && corner.m_y >= top) {
            return true;
        }
    }
    return false;
}
