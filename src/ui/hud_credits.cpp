/**
 * hud_credits.cpp — credits roll screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "credits" movie. pongCreditsContext in pong_states.cpp drives it.
 */

#include "hud_internal.hpp"

#include <cstring>

#include "../game/audio/pong_audio_manager.hpp"
#include "../game/data/xml_enum_types.hpp"
#include "../game/pong_controls.hpp"
#include "localized_text.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/swf_definitions.hpp"

extern ControllerRecords* g_pInputDataMgr;          // @ 0x8271A31C

// Sound manager. Only the field passed back to it below is known here.
extern void* g_pAudioManager;                       // @ 0x82606410  the sound manager

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

// A new map. It takes its nodes from a pool if poolSize is not 0. @ 0x821764E0
extern atStringMap* atStringMap_Create(int bucketCount, int poolSize, int maxKeyLength, bool usesCurrentHeap);

namespace {

enum : uint32_t {
    TYPE_FONT = 0x825C2BAC,
    TYPE_CREDITS = 0x825C2BB4,
    TYPE_SETTINGS = 0x825C2BB8,
};

enum Alignment { ALIGN_LEFT = 0, ALIGN_CENTER = 1, ALIGN_RIGHT = 2, ALIGN_COUNT };

// Members of an entry of "cells".
enum {
    CELL_IS_SHOWN = 1,
    CELL_TEXT = 2,
    CELL_X = 3,
    CELL_Y = 4,
    CELL_SCALE = 5,
    CELL_COLOR = 6,
};

const float kScreenWidth = 1280.0f;
const float kScreenHeight = 720.0f;
const float kNarrowScreenStretch = 1.33f;
const float kPercent = 0.01f;           // @ 0x825C8078, writable
const char kLineEnd = '\r';

/** Pixels, for each face. @ 0x820290C8 */
const float kLineHeights[] = {40.0f, 40.0f, 45.0f};

// Button codes of ControllerRecord::IsButtonDown, named after what they do
// here. Which physical inputs they are is not established.
enum {
    BUTTON_RAISE_SPEED = 0x12,
    BUTTON_LOWER_SPEED = 0x13,
};

// Indices into ControllerRecord::m_pButtons.
enum {
    BUTTON_ANY_LEAVE = 2,   // leaves only when the back prompt is hidden
    BUTTON_BACK = 4,
};

float Clamp(float value, float low, float high) {
    const float raised = (value - low >= 0.0f) ? value : low;
    return (raised - high >= 0.0f) ? high : raised;
}

}  // namespace

/** hudCredits::hudCredits @ 0x8231F4C0 | size: 0x16C */
hudCredits::hudCredits()
    : m_pFontMap(nullptr),
      m_pSettings(nullptr),
      m_bHasCheered(0),
      m_bFirstEnter(1),
      m_bShowBackPrompt(0),
      m_unk9C(0),
      m_offset(0.0f),
      m_speed(0.0f),
      m_height(0.0f),
      m_usedCells() {
    m_pMovieInfo = new FlashMovieInfo("credits", 2000, 0x1400);
}

/** hudCredits::~hudCredits @ 0x8231F680 (scalar deleting wrapper at 0x8231F630) */
hudCredits::~hudCredits() {
    delete m_pMovieInfo;
}

/** hudCredits::LoadCreditsData @ 0x8231F728 | size: 0x25C */
void hudCredits::LoadCreditsData() {
    m_fontTree.AddNodeType<fontData>("Font");                // creator @ 0x8231F208
    m_creditsTree.AddNodeType<cellData>("Cell");             // creator @ 0x8231F2B8
    m_creditsTree.AddNodeType<creditsData>("Credit");        // creator @ 0x8231F368
    m_creditsTree.AddNodeType<creditsSettings>("Settings");  // creator @ 0x8231F418
    LoadFonts();
    LoadCredits();
    LayOut();
}

/** hudCredits::LoadFonts @ 0x8231F988 | size: 0x1D0 */
void hudCredits::LoadFonts() {
    if (m_pFontMap == nullptr) {
        m_pFontMap = atStringMap_Create(101, 0, 0x20, true);
    }
    rage_debugLog("Loading credit fonts...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/credits");
    m_fontTree.Load("fonts.xml", 0, 1);
    --g_assetManager.m_folderDepth;

    int fontCount = 0;
    for (xmlNode* node = m_fontTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_FONT)) {
            ++fontCount;
        } else {
            rage_debugLog("unknown node type found in %s: %s", "fonts.xml", node->GetName());
        }
    }
    m_fonts.Allocate(fontCount);
    for (xmlNode* node = m_fontTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_FONT)) {
            m_fonts.Append(static_cast<fontData*>(node));
            fontData* const font = m_fonts[m_fonts.m_count - 1];
            m_pFontMap->Insert(font->m_pFontName, font);
        }
    }
    rage_debugLog("credit fonts load done...");
}

/** hudCredits::LoadCredits @ 0x8231FB58 | size: 0x318 */
void hudCredits::LoadCredits() {
    rage_debugLog("Loading credits...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/credits");
    m_creditsTree.Load("credits.xml", 0, 1);
    --g_assetManager.m_folderDepth;

    int creditCount = 0;
    for (xmlNode* node = m_creditsTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_CREDITS)) {
            ++creditCount;
        } else if (!node->IsType(TYPE_SETTINGS)) {
            rage_debugLog("unknown node type found in %s: %s", "credits.xml", node->GetName());
        }
    }
    m_credits.Allocate(creditCount);
    for (xmlNode* node = m_creditsTree.m_pRoot->m_pFirstChild; node != nullptr; node = node->m_pNextSibling) {
        if (node->IsType(TYPE_CREDITS)) {
            if (m_pSettings == nullptr) {
                rage_debugLog("Please specify the credits setting before any credits!");
            }
            creditsData* const credit = static_cast<creditsData*>(node);
            const int cellCount = credit->m_cells.m_count;
            for (int i = 0; i < cellCount; ++i) {
                const int maxLength = m_pSettings->m_maxStringTableLength;
                cellData* const cell = credit->m_cells[i];
                if (cell->m_pText != nullptr && cell->m_bIsStringId) {
                    char* const text = new char[maxLength];
                    CopyLocalizedText(cell->m_pText, text, maxLength);
                    char* const copy = rage_strDuplicate(text);
                    delete[] cell->m_pText;
                    cell->m_pText = copy;
                    delete[] text;
                }
            }
            m_credits.Append(credit);
        } else if (node->IsType(TYPE_SETTINGS)) {
            m_pSettings = static_cast<creditsSettings*>(node);
        }
    }
    if (m_pSettings == nullptr) {
        rage_debugLog("No credits settings!");
    }
    rage_debugLog("credits load done...");
}

/** hudCredits::LayOut @ 0x8231FE70 | size: 0x2C8 */
void hudCredits::LayOut() {
    FlashLock lock(this);
    rage::swfFILE* const movieFile = GetMovieFile();
    float y = 0.0f;
    for (int i = 0; i < m_credits.m_count; ++i) {
        m_credits[i]->m_y = y;
        float height = 0.0f;
        for (int k = 0; k < m_credits[i]->m_cells.m_count; ++k) {
            cellData* const cell = m_credits[i]->m_cells[k];
            if (cell->m_pFontName == nullptr) {
                continue;
            }
            fontData* const font = static_cast<fontData*>(m_pFontMap->Find(cell->m_pFontName));
            if (font == nullptr) {
                continue;
            }
            cell->m_pFont = font;

            const char* const text = cell->m_pText;
            int lineCount = 1;
            if (text != nullptr) {
                const int length = static_cast<int>(strlen(text));
                for (int c = 0; c < length; ++c) {
                    if (text[c] == kLineEnd) {
                        ++lineCount;
                    }
                }
            }
            const float lineHeight = static_cast<float>(font->m_scale) * kPercent * kLineHeights[font->m_face];
            const float cellHeight = static_cast<float>(lineCount) * lineHeight;
            if (cellHeight > height) {
                height = cellHeight;
            }
            if (text == nullptr) {
                continue;
            }

            float width = movieFile->MeasureText(g_faceFieldType.GetNames()[font->m_face],
                                                 m_pSettings->m_fontPointSize, text);
            width = static_cast<float>(font->m_scale) * kPercent * width;
            if (GetMovieAspect() == 0) {
                width *= kNarrowScreenStretch;
            }
            cell->m_width = width;
            if (cell->m_alignment < 0 || cell->m_alignment >= ALIGN_COUNT) {
                cell->m_alignment = font->m_defaultAlignment;
            }
        }
        m_credits[i]->m_height = height;
        y += height;
        if (!m_credits[i]->m_bNoGap) {
            y += m_pSettings->m_gapSize;
        }
    }
    m_height = y;
}

/** hudCredits::OnEnter @ 0x82320138 | size: 0x194 */
void hudCredits::OnEnter() {
    AdvanceOneFrame();

    {
        FlashLock lock(this);
        m_bLeaveRequested = 0;
        m_bHasCheered = 0;
        m_unk9C = 0;
        m_offset = m_pSettings->m_initialOffset;
        m_speed = m_pSettings->m_initialSpeed;

        rage::swfCONTEXT* movie = GetFlashContext();
        if (m_bFirstEnter) {
            m_bFirstEnter = 0;
            movie->SetInt("aspect", GetMovieAspect());
            movie->ReadInt("NUM_CELLS", &m_cellCount);
            CopyLocalizedText("stxt_back", m_backText, sizeof(m_backText));
            GetFlashContext()->SetString("t_back", m_backText);
        }
        movie->SetInt("reset", 1);
        movie->SetInt("back_prompt_alpha", m_bShowBackPrompt ? 100 : 0);
    }

    AdvanceOneFrame();
}

/** hudCredits::Update @ 0x823202D0 | size: 0x5B0 */
void hudCredits::Update() {
    Advance(g_timeManager.m_realFrameTime);
    m_offset += m_speed * g_timeManager.m_realFrameTime;
    if (!m_bLeaveRequested) {
        m_bLeaveRequested = m_offset < -m_height;
    }

    FlashLock lock(this);
    // cells[font][number] is an object for one text.
    const rage::swfVALUE* const cells = GetFlashContext()->FindVariable("cells");
    rage::swfVALUE value(0);
    for (int font = 0; font < kFontCount; ++font) {
        rage::swfVALUE fontCells;
        cells->ToObject()->GetMember(rage::swfVALUE(font), fontCells);
        for (int i = 0; i < m_cellCount; ++i) {
            rage::swfVALUE cell;
            fontCells.ToObject()->GetMember(rage::swfVALUE(i), cell);
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_IS_SHOWN), value);
        }
    }
    for (int& count : m_usedCells) {
        count = 0;
    }

    const int creditCount = m_credits.m_count;
    for (int i = 0; i < creditCount; ++i) {
        // Only the upper half is looked at.
        const float halfHeight = m_credits[i]->m_height * 0.5f;
        const float top = m_credits[i]->m_y - halfHeight + m_offset;
        const float middle = top + halfHeight;
        const bool isVisible = (top >= 0.0f && top <= kScreenHeight) || (middle >= 0.0f && middle <= kScreenHeight);
        if (!isVisible) {
            continue;
        }
        const int textCount = m_credits[i]->m_cells.m_count;
        for (int k = 0; k < textCount; ++k) {
            const cellData* const data = m_credits[i]->m_cells[k];
            const char* const text = data->m_pText;
            if (text == nullptr) {
                continue;
            }
            if (!m_bHasCheered && strstr(text, "Whitcher") != nullptr) {
                pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
                sounds->Play2dSound("CROWD_RS:CHEER_SM_FRNT01", sounds->m_pHudGroup, 7, 1.0f, 0.0f);
                m_bHasCheered = 1;
            }

            const fontData* const font = data->m_pFont;
            const int face = font->m_face;
            if (m_usedCells[face] >= m_cellCount - 1) {
                rage_debugLog("Ran out of flash cells for this font! Only %d can be on screen at the same time!",
                              m_cellCount);
            }
            rage::swfVALUE fontCells;
            cells->ToObject()->GetMember(rage::swfVALUE(face), fontCells);
            rage::swfVALUE cell;
            fontCells.ToObject()->GetMember(rage::swfVALUE(m_usedCells[face]++), cell);

            cell.ToObject()->SetMember(rage::swfVALUE(CELL_IS_SHOWN), rage::swfVALUE(1));
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_TEXT), rage::swfVALUE(text));
            float x = 0.0f;
            if (data->m_alignment == ALIGN_CENTER) {
                x = kScreenWidth * 0.5f - data->m_width * 0.5f;
            } else if (data->m_alignment == ALIGN_RIGHT) {
                x = kScreenWidth - data->m_width;
            }
            x += static_cast<float>(font->m_indent);
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_X), rage::swfVALUE(x));
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_Y), rage::swfVALUE(top));
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_SCALE), rage::swfVALUE(font->m_scale));
            cell.ToObject()->SetMember(rage::swfVALUE(CELL_COLOR), rage::swfVALUE(font->m_color));
        }
    }
}

/** hudCredits::Draw @ 0x82320880 | size: 0x10 */
void hudCredits::Draw() {
    m_sortKey = 1.0f;
    hudFlashBase::Draw();
}

/** hudCredits::HandleInput @ 0x82320890 | size: 0x18C */
void hudCredits::HandleInput() {
    if (m_bLeaveRequested) {
        return;
    }

    const ControllerRecord& controller = g_pInputDataMgr->m_records[g_pInputDataMgr->m_activeIndex];
    ButtonState* buttons = controller.m_pButtons;
    if (CheckButtonPressed(&buttons[BUTTON_BACK])) {
        pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
        sounds->Play2dSound("HUD:BACK", sounds->m_pHudGroup, 0, 1.0f, 0.0f);
        m_bLeaveRequested = 1;
    } else if (CheckButtonPressed(&buttons[BUTTON_ANY_LEAVE]) && !m_bShowBackPrompt) {
        m_bLeaveRequested = 1;
    }

    const float maxSpeed = m_pSettings->m_maxSpeed;
    if (controller.IsButtonDown(BUTTON_LOWER_SPEED)) {
        m_speed = Clamp(m_speed - m_pSettings->m_acceleration, -maxSpeed, maxSpeed);
    } else if (controller.IsButtonDown(BUTTON_RAISE_SPEED)) {
        m_speed = Clamp(m_speed + m_pSettings->m_acceleration, -maxSpeed, maxSpeed);
    }

    // Past the offset limit only negative speeds are allowed.
    if (m_offset > m_pSettings->m_offsetClamp) {
        m_speed = Clamp(m_speed, -maxSpeed, 0.0f);
    }
}
