/**
 * hud_list.cpp — table of texts that can be scrolled
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The movie shows the lines and knows how many of them fit; the owner decides
 * which part of the table they come from.
 */

#include "hud_list.hpp"

#include <cstdio>

#include "hud_internal.hpp"

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

const int kOpaque = 100;    // percent

}  // namespace

/** hudList::hudList @ 0x82304E58 | size: 0x138. 0x82304E48 is the constructor of an element of its lines. */
hudList::hudList() {
    m_visibleLines = 0;
    m_bCloseRequested = false;
    m_bClosing = false;
    m_bClosed = false;
    m_bLoadTexts = true;
    m_bCanScrollUp = false;
    m_bCanScrollDown = false;
    m_pMovieInfo = new FlashMovieInfo("list", 400, 0x1400);
    m_pMovieInfo->m_objectCount = 1000;
    m_unk50 = 200.0f;
    m_sortKey = 1.0f;
}

/** hudList::~hudList @ 0x82304FE0 (scalar deleting wrapper at 0x82304F90) */
hudList::~hudList() {
    delete m_pMovieInfo;
}

/** hudList::OnEnter @ 0x82305050 | size: 0x208 */
void hudList::OnEnter() {
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("aspect", GetMovieAspect());
    movie->SetInt("reset", 1);
    movie->SetInt("LOADING", g_pShell->m_bClearColor == 0 ? 1 : 0);

    if (const rage::swfVALUE* const lineCount = movie->FindVariable("NUM_LINES")) {
        m_visibleLines = lineCount->ToInt();
    }
    m_bCloseRequested = false;
    m_bClosing = false;
    m_bClosed = false;
    if (m_visibleLines > kMaxLines) {
        rage_debugLog("%d lines in the flash file, but code only supports up to %d", m_visibleLines, kMaxLines);
    }

    if (m_bLoadTexts) {
        m_bLoadTexts = false;
        SetLocalizedText(movie, "PROMPT_PREV", "stxt_list_prev", m_previousText);
        SetLocalizedText(movie, "PROMPT_NEXT", "stxt_list_next", m_nextText);
        SetLocalizedText(movie, "PROMPT_BACK", "stxt_list_back", m_backText);
    }
}

/** hudList::Update @ 0x82305258 | size: 0x138 */
void hudList::Update() {
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetInt("UP_ARROW_ALPHA", m_bCanScrollUp ? kOpaque : 0);
    movie->SetInt("DOWN_ARROW_ALPHA", m_bCanScrollDown ? kOpaque : 0);

    if (m_bCloseRequested) {
        if (!m_bClosing) {
            movie->SetInt("quit", 1);
            m_bClosing = true;
        }
        int32_t done;
        movie->ReadInt("done", &done);
        m_bClosed = done > 0;
    }
}

/** hudList::SetLines @ 0x82305390 | size: 0x210 */
void hudList::SetLines(const char* title, hudListSource* source, int firstLine, int gamer) {
    if (m_bClosing) {
        return;
    }
    for (int i = 0; i < m_visibleLines; ++i) {
        for (hudListLine::Column& column : m_lines[i].m_columns) {
            column.m_text[0] = '\0';
            column.m_type = 0;
        }
    }
    source->GetLines(gamer, firstLine, m_lines, m_visibleLines);

    FlashLock lock(this);
    rage::swfCONTEXT* const movie = GetFlashContext();
    movie->SetString("TITLE", title);
    for (int i = 0; i < m_visibleLines; ++i) {
        for (int j = 0; j < hudListLine::kColumns; ++j) {
            const hudListLine::Column& column = m_lines[i].m_columns[j];
            char variable[0x20];
            rage::swfVALUE value;

            snprintf(variable, sizeof(variable), "COLUMN%d_TEXT", j);
            value.m_string = column.m_text;
            value.m_type = rage::SWF_VALUE_STRING;
            movie->SetArrayElement(variable, i, value);

            snprintf(variable, sizeof(variable), "COLUMN%d_TYPE", j);
            value.m_int = column.m_type;
            value.m_type = rage::SWF_VALUE_INT;
            movie->SetArrayElement(variable, i, value);
        }
    }
    movie->SetInt("CMD", 1);
}
