/**
 * hud_flash_base.cpp — base class of the Flash-driven HUD screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Loading a movie, advancing it, queueing it for drawing, and the semaphore
 * that keeps the game thread and the render thread out of the same movie.
 * The drawing itself is in hud_flash_draw.cpp.
 */

#include "flash_setup.hpp"
#include "hud_internal.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

#include "../game/match/pong_overlays.hpp"
#include "../game/match/render_thread.hpp"
#include "../game/pong_controls.hpp"
#include "../graphics/grc_texture.hpp"
#include "game/pong_shell.hpp"
#include "game/pong_draw_bucket.hpp"
#include "platform/host_frame_time.hpp"
#include "rage/debug_log.h"
#include "rage/fiAssetManager.hpp"
#include "rage/resource_memory.hpp"
#include "rage/swf.hpp"
#include "rage/time_manager.hpp"

uint8_t g_bFlashGameHasSemaphore = 0;  // @ 0x826065EB  set while the flash semaphore is held

extern rage::swfCONTEXT* g_pSwfContext;                                         // @ 0x82602814
extern rage::swfFILE* g_pSwfFile;                                               // @ 0x82602838

// ─────────────────────────────────────────────────────────────────────────────
// hudFlashBase
// ─────────────────────────────────────────────────────────────────────────────

/** hudFlashBase::hudFlashBase @ 0x822EAC88 | size: 0xAC */
hudFlashBase::hudFlashBase()
    : m_bDrawsScene{false, false},
      m_playerAlphaA{0.0f, 0.0f},
      m_playerAlphaB{0.0f, 0.0f},
      m_focus{0.0f, 0.0f},
      m_depthOfField{0.0f, 0.0f},
      m_pSceneTarget(nullptr),
      m_pReservedTexture(nullptr),
      m_pMovieInfo(nullptr),
      m_bAntialiased(false),
      m_backgroundBrightness(1.0f),
      m_reservedAfterBrightness(1.4f),
      m_reservedBeforeControllers(0.0f),
      m_bUpdateControllers(0),
      m_bReportButtons(1),
      m_bNoBackground{false, false},
      m_pMovieFile(nullptr),
      m_pFlashContext(nullptr) {
    m_sortKey = 0.0f;
    pongRenderable::m_lod = 0;
    m_lightGroup = -1;
}

/**
 * hudFlashBase::~hudFlashBase @ 0x822EAD38, body @ 0x822EAD88 | size: 0x6C
 *
 * The movie file and the context are not freed here. m_pMovieInfo belongs to
 * the derived screens.
 */
hudFlashBase::~hudFlashBase() {
    if (m_pSceneTarget != nullptr) {
        m_pSceneTarget->Release();
    }
    if (m_pReservedTexture != nullptr) {
        m_pReservedTexture->Release();
    }
}

/**
 * OnFlashCommand @ 0x822EC418 | size: 0x1A8
 *
 * Handles `FSCommand:MeasureString`: measures the text in one variable of the
 * movie and writes the width to another.
 */
static void OnFlashCommand(const char* command, rage::swfVALUE*) {
    if (strcmp(command, "FSCommand:MeasureString") != 0) {
        return;
    }
    rage::swfFILE* const file = g_pSwfFile;
    rage::swfCONTEXT* const context = g_pSwfContext;

    char fontName[0x40];
    if (const rage::swfVALUE* const font = context->FindVariable("fs_measure_font")) {
        const char* text = font->ToString(fontName, sizeof(fontName));
        if (text != fontName) {
            char* end = fontName;
            while (end < fontName + sizeof(fontName) - 1 && *text != '\0') {
                *end++ = *text++;
            }
            *end = '\0';
        }
    }
    float size = 0.0f;
    if (const rage::swfVALUE* const variable = context->FindVariable("fs_measure_size")) {
        size = variable->ToFloat();
    }
    float width = 0.0f;
    if (const rage::swfVALUE* const text = context->FindVariable("fs_measure_string")) {
        width = file->MeasureText(fontName, size, text->m_string);
    }
    if (rage::swfVALUE* const result = context->FindOrAddVariable("fs_measure_result")) {
        *result = rage::swfVALUE(width);
    }
}

/**
 * hudFlashBase::Load @ 0x822EADF8 | size: 0x1CC
 *
 * A movie file that is already loaded is kept, and so is its context.
 */
void hudFlashBase::Load(int resourceVersion) {
    if (m_pMovieFile == nullptr) {
        const char* movieName = m_pMovieInfo->GetName();
        char builtPath[0x80];
        char resourcePath[0x100];

        g_bWrapFlashTextures = m_pMovieInfo->m_bWrapTextures;

        fiAssetManager_PushFolder(&g_assetManager, "$/flash");
        // The built path is not used afterwards; the load below has its own.
        fiAssetManager_BuildPath(&g_assetManager, builtPath, sizeof(builtPath), movieName, "swf", 0);

        snprintf(resourcePath, sizeof(resourcePath), "%s/%s", "$/resource/flash", movieName);
        uint32_t fileBase;
        uint32_t fileSize;
        void* const image = rage_LoadBuild(resourcePath, resourceVersion, &fileBase, &fileSize);
        if (image != nullptr) {
            const rage::datResourceMap map(image, fileBase, fileSize);
            new (image) rage::swfFILE(map);
        }
        m_pMovieFile = static_cast<rage::swfFILE*>(image);
        --g_assetManager.m_folderDepth;

        const bool locked = LockFlash();
        m_pFlashContext = new rage::swfCONTEXT(m_pMovieFile,
                                               static_cast<uint16_t>(m_pMovieInfo->m_instanceCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_eventCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_symbolCount),
                                               static_cast<uint16_t>(m_pMovieInfo->m_objectCount),
                                               m_pMovieInfo->m_stringBytes);
        if (locked) {
            UnlockFlash();
        }
    }

    if (m_pFlashContext == nullptr) {
        rage_DebugLog("[hudFlashBase] Could not create a context for flash file %s",
                      m_pMovieInfo->GetName());
    }

    g_flashCommandHandler = OnFlashCommand;
}

/** hudFlashBase::AdvanceOneFrame @ 0x822EAFC8 | size: 0x90 */
void hudFlashBase::AdvanceOneFrame() {
    const bool locked = LockFlash();
    Advance(256.0f / static_cast<float>(m_pFlashContext->m_pFile->m_frameRateFixed));
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::Update @ 0x8231EFD0 | size: 0x1C */
void hudFlashBase::Update() {
    Advance(g_timeManager.m_realFrameTime);
}

/** hudFlashBase::Advance @ 0x822EB058 | size: 0x8C */
void hudFlashBase::Advance(float seconds) {
    const bool locked = LockFlash();
    if (m_bUpdateControllers) {
        UpdateControllers();
    }
    if (hostFrameTime_IsConsoleStep()) {
        m_pFlashContext->Advance(seconds, true, false);
    } else {
        AdvanceByTime(seconds);
    }
    if (locked) {
        UnlockFlash();
    }
}

/**
 * Not in the original, where a movie runs one frame per picture. With another number of pictures one can bring no frame of the
 * movie or two, and still each press and release of a button has to be seen by exactly one frame. Until then
 * UpdateControllers keeps it in the variables of the movie, afterwards SettleButtons turns it into "down" and "up". The movie
 * of the dialogs has variables of its own for that.
 */
void hudFlashBase::AdvanceByTime(float seconds) {
    rage::swfCONTEXT* const movie = m_pFlashContext;
    const float frameTime = 256.0f / static_cast<float>(movie->m_pFile->m_frameRateFixed);
    for (float left = seconds; left > frameTime * 0.01f; left -= frameTime) {
        const float part = std::min(left, frameTime);
        const float timeBefore = movie->m_time;
        movie->Advance(part, true, false);
        const bool hasRunFrame = movie->m_time < timeBefore + part * 0.5f;
        if (hasRunFrame && m_bUpdateControllers) {
            SettleButtons();
        }
        if (hasRunFrame && this == g_pHudDialog) {
            g_pHudDialog->ReleaseButtons();
            if (g_pHudDialog->IsMovieDone()) {
                break;  // the next frame takes "iDone" back, and then the box would never close
            }
        }
    }
}

/** hudFlashBase::RestartMovie @ 0x822EB0E8 | size: 0x5C */
void hudFlashBase::RestartMovie() {
    const bool locked = LockFlash();
    if (m_pFlashContext != nullptr) {
        m_pFlashContext->Restart();
    }
    if (locked) {
        UnlockFlash();
    }
}

/** hudFlashBase::Render @ 0x822EB148 | size: 0xA0 */
void hudFlashBase::Draw() {
    pongDrawBucketManager* buckets = g_pDrawBucketManager;
    if (buckets != nullptr && buckets->m_isHudImmediate == 0) {
        PrepareQueuedDraw();
        buckets->AddEntry(this, buckets->m_uiBucketMask);
    } else {
        static_cast<pongRenderable*>(this)->Render(0);
    }
}

/** hudFlashBase::GetFlashContext @ 0x822EB1E8 | size: 0x60 */
rage::swfCONTEXT* hudFlashBase::GetFlashContext() {
    if (GetRenderThread() != nullptr && !g_bFlashGameHasSemaphore) {
        rage_DebugLog("[*** FLASHBASE ERROR ***] Updating without grabbing flash sema!");
    }
    return m_pFlashContext;
}

/** hudFlashBase::GetMovieFile @ 0x822EB248 | size: 0x60 */
rage::swfFILE* hudFlashBase::GetMovieFile() {
    if (GetRenderThread() != nullptr && !g_bFlashGameHasSemaphore) {
        rage_DebugLog("[*** FLASHBASE ERROR ***] Updating without grabbing flash sema!");
    }
    return m_pMovieFile;
}

/** hudFlashBase::LockFlash @ 0x822EB2A8 | size: 0x78 */
bool hudFlashBase::LockFlash() {
    pongRenderThread* const thread = GetRenderThread();
    if (thread == nullptr || g_bFlashGameHasSemaphore) {
        return false;
    }

    sysThread_WaitTimeout(thread->m_hFlashSemaphore, -1);
    g_bFlashGameHasSemaphore = 1;
    return true;
}

/** hudFlashBase::UnlockFlash @ 0x822EB320 | size: 0x60 */
void hudFlashBase::UnlockFlash() {
    pongRenderThread* const thread = GetRenderThread();
    if (thread == nullptr || !g_bFlashGameHasSemaphore) {
        return;
    }

    sysIpcReleaseSema(thread->m_hFlashSemaphore, 1, nullptr);
    g_bFlashGameHasSemaphore = 0;
}

/** hudFlashBase::GetElement @ 0x822EBC10 | size: 0x88 */
void hudFlashBase::GetElement(const rage::swfVALUE& array, int index, rage::swfVALUE& value) {
    rage::swfVALUE length;      // read in the original too, and not used
    array.m_object->GetMember(rage::swfVALUE("length"), length);
    array.m_object->GetMember(rage::swfVALUE(static_cast<int32_t>(index)), value);
}

/** hudFlashBase::SetElement @ 0x822EBC98 | size: 0x88 */
void hudFlashBase::SetElement(const rage::swfVALUE& array, int index, const rage::swfVALUE& value) {
    rage::swfVALUE length;      // see above
    array.m_object->GetMember(rage::swfVALUE("length"), length);
    array.m_object->SetMember(rage::swfVALUE(static_cast<int32_t>(index)), value);
}

/** hudFlashBase::EnableControllers @ 0x822EBF20 | size: 0x64 */
void hudFlashBase::EnableControllers() {
    m_bUpdateControllers = 1;
    FlashLock lock(this);
    m_pFlashContext->SetInt("GLOBAL_OVERRIDE_CONTROLLERS", 1);
}

/**
 * hudFlashBase::UpdateControllerScreen @ 0x822EBD20 | size: 0x1FC
 *
 * The movie's "CTRL_CFG_SCRN" holds whether to show it, the page, x, y and the scale.
 */
void hudFlashBase::UpdateControllerScreen() {
    FlashLock lock(this);
    if (m_pFlashContext == nullptr) {
        return;
    }
    const rage::swfVALUE& request = *m_pFlashContext->FindVariable("CTRL_CFG_SCRN");
    rage::swfVALUE value;
    GetElement(request, 0, value);
    if (value.ToInt() <= 0) {
        if (g_pControllerContext->IsOverlayVisible()) {
            g_pControllerContext->Hide();
        }
        return;
    }

    if (!g_pControllerContext->IsOverlayVisible()) {
        GetElement(request, 1, value);
        const int page = value.ToInt();
        GetElement(request, 2, value);
        const int x = value.ToInt();
        GetElement(request, 3, value);
        const int y = value.ToInt();
        GetElement(request, 4, value);
        g_pControllerContext->Show(page, x, y, value.ToInt());
    } else {
        GetElement(request, 1, value);
        const int page = value.ToInt();
        if (page != g_pControllerContext->m_page) {
            g_pControllerContext->SetPage(page);
        }
    }
}

namespace {

/** What a movie is told about a button. */
enum : int32_t { kUp = 0, kPressed = 1, kReleased = 2, kDown = 3 };

const int32_t kButtons[] = {
    0x12, 0x13, 0x14, 0x15, 0x02, 0x04, 0x03, 0x0B, 0x1A, 0x1B, 0x00, 0x04, 0x1C, 0x1D,
};  // @ 0x8202C51C
constexpr int kButtonCount = static_cast<int>(sizeof(kButtons) / sizeof(kButtons[0]));

bool IsChange(int32_t state) {
    return state == kPressed || state == kReleased;
}

}  // namespace

/** Not in the original, see AdvanceByTime. */
void hudFlashBase::SettleButtons() {
    const rage::swfVALUE& controllers = *m_pFlashContext->FindVariable("controllers");
    for (int i = 0; i < 4; ++i) {
        rage::swfVALUE buttons;
        GetElement(controllers, i, buttons);
        for (int k = 0; k < kButtonCount; ++k) {
            rage::swfVALUE state;
            GetElement(buttons, k, state);
            if (IsChange(state.ToInt())) {
                SetElement(buttons, k, rage::swfVALUE(static_cast<int32_t>(state.ToInt() == kPressed ? kDown : kUp)));
            }
        }
    }
}

/** hudFlashBase::UpdateControllers @ 0x822EBF88 | size: 0x298 */
void hudFlashBase::UpdateControllers() {
    const bool locked = LockFlash();
    const rage::swfVALUE& controllers = *m_pFlashContext->FindVariable("controllers");
    for (int i = 0; i < 4; ++i) {
        rage::swfVALUE buttons;
        GetElement(controllers, i, buttons);
        for (int k = 0; k < kButtonCount; ++k) {
            rage::swfVALUE state(static_cast<int32_t>(kUp));
            if (m_bReportButtons) {
                const gdInputData& controller = g_pInputDataMgr->m_records[i];
                const int button = kButtons[k];
                if (CheckButtonPressed(&controller.m_pButtons[controller.RemapButton(button)])) {
                    state = rage::swfVALUE(static_cast<int32_t>(kPressed));
                } else if (CheckButtonReleased(&controller.m_pButtons[controller.RemapButton(button)])) {
                    state = rage::swfVALUE(static_cast<int32_t>(kReleased));
                } else if (controller.IsButtonDown(button)) {
                    state = rage::swfVALUE(static_cast<int32_t>(kDown));
                }
            }
            if (!hostFrameTime_IsConsoleStep()) {
                rage::swfVALUE last;
                GetElement(buttons, k, last);
                if (IsChange(last.ToInt()) && !IsChange(state.ToInt())) {
                    continue;    // the movie has not seen it yet
                }
            }
            SetElement(buttons, k, state);
        }
        SetElement(controllers, i, buttons);
    }
    if (locked) {
        UnlockFlash();
    }
}
