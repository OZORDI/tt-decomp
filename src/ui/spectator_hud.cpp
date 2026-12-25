/**
 * spectator_hud.cpp — which hints a spectator sees on the match screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "spectator_hud.hpp"

#include <cstring>

#include "localized_text.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, no-op in the shipped game
/** Whether the next token is this one. Another one stays in the stream. @ 0x822E5908 */
extern bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);

SpectatorHudElement g_spectatorHudElements[kSpectatorHudElementCount] = {      // @ 0x825D0820
    {0, "TableTennisLogo", false, nullptr, nullptr, nullptr, nullptr},
    {1, "ButtonA", true, nullptr, nullptr, nullptr, nullptr},
    {2, "ButtonX", true, nullptr, nullptr, nullptr, nullptr},
    {3, "ButtonY", true, nullptr, nullptr, nullptr, nullptr},
    {4, "ButtonB", true, nullptr, nullptr, nullptr, nullptr},
    {5, "ButtonNoSpec", true, nullptr, nullptr, nullptr, nullptr},
};

namespace {

const int kTokenSize = 200;
const char* const kFileName = "Spectator";
const char* const kExtension = "HudItemPages";

/** By SpectatorHudItem::GetType. @ 0x825C4744 */
const char* const kItemTypeNames[] = {"HudItem", "HudItemWithText"};

/** @ 0x825C474C */
const char* const kPageNames[SPECTATOR_PAGE_COUNT] = {
    "SpectatorDefaultExhibition", "SpectatorDefaultTournament", "SpectatorScoreCardsShown",
    "SpectatorScoreCardsShownCanSpectate", "SpectatorPaused", "SpectatorReplayEmote", "Xbox360HudShown",
    "SpectatorSyncing", "SpectatorPostGame", "SpectatorPostExhibition", "SpectatorPostTournament",
    "SpectatorPostTournamentCanSpectate", "PlayerPostTournament", "PlayerPostTournamentCanSpectate",
};

/** -1 if it is not in the list. */
template <int kCount>
int FindName(const char* const (&names)[kCount], const char* name) {
    for (int i = 0; i < kCount; ++i) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/** Goes to the end of a block. `token` is the current one. */
void SkipBlock(rage::fiAsciiTokenizer* tokenizer, char (&token)[kTokenSize]) {
    while (strcmp(token, "}") != 0) {
        tokenizer->GetToken(token, kTokenSize);
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItem
// ─────────────────────────────────────────────────────────────────────────────

/** SpectatorHudItem::FindElement @ 0x823113E0 | size: 0x68 */
int SpectatorHudItem::FindElement(const char* name) {
    for (int i = 0; i < kSpectatorHudElementCount; ++i) {
        if (strcmp(name, g_spectatorHudElements[i].m_name) == 0) {
            return i;
        }
    }
    return -1;
}

/** SpectatorHudItem::Reset @ 0x82311448 | size: 0x14 */
void SpectatorHudItem::Reset() {
    m_bIsVisible = false;
    m_element = -1;
}

/** SpectatorHudItem::Apply @ 0x82311460 | size: 0x94 */
void SpectatorHudItem::Apply() const {
    const SpectatorHudElement& element = g_spectatorHudElements[m_element];
    if (m_bIsVisible) {
        element.Show(nullptr);
    } else {
        element.Hide();
    }
}

/** SpectatorHudItem::Parse @ 0x823114F8 | size: 0x114 */
bool SpectatorHudItem::Parse(const char* token, int tokenSize, rage::fiAsciiTokenizer* tokenizer, int isQuiet) {
    if (strcmp(token, "hudItem") == 0) {
        // The name of the element takes the place of the token.
        tokenizer->GetToken(const_cast<char*>(token), tokenSize);
        m_element = FindElement(token);
        return true;
    }
    if (strcmp(token, "visible") == 0) {
        m_bIsVisible = tokenizer->GetInt() != 0;
        return true;
    }
    if (isQuiet == 0) {
        rage_DebugLog("Unknown SpectatorHudItem token %s", token);
    }
    return false;
}

/** SpectatorHudItem::Save @ 0x82311610 | size: 0x94 */
void SpectatorHudItem::Save(rage::fiAsciiTokenizer* tokenizer) const {
    const bool isDefined = static_cast<uint32_t>(m_element) < kSpectatorHudElementCount;
    tokenizer->PrintLine("hudItem %s", isDefined ? g_spectatorHudElements[m_element].m_name : "UndefinedItem");
    tokenizer->PrintLine("visible %d", m_bIsVisible ? 1 : 0);
}

/** SpectatorHudItem::Load @ 0x823116A8 | size: 0x13C */
void SpectatorHudItem::Load(rage::fiAsciiTokenizer* tokenizer) {
    char token[kTokenSize];
    tokenizer->GetToken(token, kTokenSize);
    if (strcmp(token, "{") != 0) {
        return;
    }
    tokenizer->GetToken(token, kTokenSize);
    while (strcmp(token, "}") != 0) {
        Parse(token, kTokenSize, tokenizer, 0);
        tokenizer->GetToken(token, kTokenSize);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemWithText
// ─────────────────────────────────────────────────────────────────────────────

/** SpectatorHudItemWithText::Reset @ 0x823117E8 | size: 0x18 */
void SpectatorHudItemWithText::Reset() {
    SpectatorHudItem::Reset();
    m_stringId[0] = '\0';
}

/** SpectatorHudItemWithText::Apply @ 0x82311800 | size: 0x94 */
void SpectatorHudItemWithText::Apply() const {
    const SpectatorHudElement& element = g_spectatorHudElements[m_element];
    if (m_bIsVisible) {
        element.Show(m_text);
    } else {
        element.Hide();
    }
}

/** SpectatorHudItemWithText::Parse @ 0x82311898 | size: 0x9C */
bool SpectatorHudItemWithText::Parse(const char* token, int tokenSize, rage::fiAsciiTokenizer* tokenizer, int isQuiet) {
    if (strcmp(token, "txtStr") == 0) {
        tokenizer->GetToken(m_stringId, kTextSize);
        CopyLocalizedText(m_stringId, m_text, kTextSize);
        return true;
    }
    return SpectatorHudItem::Parse(token, tokenSize, tokenizer, isQuiet + 1);
}

/** SpectatorHudItemWithText::Save @ 0x82311938 | size: 0x4C */
void SpectatorHudItemWithText::Save(rage::fiAsciiTokenizer* tokenizer) const {
    SpectatorHudItem::Save(tokenizer);
    tokenizer->PrintLine("txtStr \"%s\"", m_stringId);
}

// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemPage
// ─────────────────────────────────────────────────────────────────────────────

/** SpectatorHudItemPage::~SpectatorHudItemPage @ 0x823119D8, deleting destructor @ 0x82311988 | size: 0x70 */
SpectatorHudItemPage::~SpectatorHudItemPage() {
    for (SpectatorHudItem*& item : m_pItems) {
        delete item;
        item = nullptr;
    }
}

/** SpectatorHudItemPage::Load @ 0x82311A48 | size: 0x2DC */
void SpectatorHudItemPage::Load(rage::fiAsciiTokenizer* tokenizer) {
    char token[kTokenSize];
    tokenizer->GetToken(token, kTokenSize);
    fiAsciiTokenizer_CheckToken(tokenizer, "{", true);
    int length = tokenizer->GetToken(token, kTokenSize);
    while (length != 0) {
        const int type = FindName(kItemTypeNames, token);
        if (type == -1) {
            if (strcmp(token, "}") != 0) {
                rage_DebugLog("undefined SpectatorHudItem %s", token);
                SkipBlock(tokenizer, token);
            }
            return;
        }
        SpectatorHudItem* const item = type == 0 ? new SpectatorHudItem : new SpectatorHudItemWithText;
        item->Load(tokenizer);
        delete m_pItems[item->m_element];
        m_pItems[item->m_element] = item;
        length = tokenizer->GetToken(token, kTokenSize);
    }
}

/** SpectatorHudItemPage::Apply @ 0x82311D28 | size: 0x88 */
void SpectatorHudItemPage::Apply() const {
    for (int i = 0; i < kSpectatorHudElementCount; ++i) {
        if (m_pItems[i] != nullptr) {
            m_pItems[i]->Apply();
        } else {
            g_spectatorHudElements[i].Hide();
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// SpectatorHudItemPageMgr
// ─────────────────────────────────────────────────────────────────────────────

/** SpectatorHudItemPageMgr::~SpectatorHudItemPageMgr @ 0x82311E00, deleting destructor @ 0x82311DB0 | size: 0x70 */
SpectatorHudItemPageMgr::~SpectatorHudItemPageMgr() {
    for (SpectatorHudItemPage*& page : m_pPages) {
        delete page;
        page = nullptr;
    }
}

/** SpectatorHudItemPageMgr::Load @ 0x82311E70 | size: 0x2AC */
void SpectatorHudItemPageMgr::Load() {
    fiAssetManager_PushFolder(&g_assetManager, "tune/net");
    const bool exists = fiAssetManager_Exists(&g_assetManager, kFileName, kExtension);
    --g_assetManager.m_folderDepth;
    if (!exists) {
        return;
    }

    fiStreamBuf* const stream = OpenFile();
    rage::fiAsciiTokenizer tokenizer;
    tokenizer.Start(kFileName, stream);
    char token[kTokenSize];
    while (tokenizer.GetToken(token, kTokenSize) != 0) {
        fiAsciiTokenizer_CheckToken(&tokenizer, "SpectatorHudItemPage", true);
        tokenizer.GetToken(token, kTokenSize);
        const int page = FindName(kPageNames, token);
        if (page == -1) {
            rage_DebugLog("undefined SpectatorHudItemPage %s", token);
            SkipBlock(&tokenizer, token);
            continue;
        }
        m_pPages[page] = new SpectatorHudItemPage;
        m_pPages[page]->m_id = page;
        m_pPages[page]->Load(&tokenizer);
    }
    fiStreamBuf_Close(stream);
}

/** SpectatorHudItemPageMgr::OpenFile @ 0x82312120 | size: 0xB4 */
fiStreamBuf* SpectatorHudItemPageMgr::OpenFile() {
    fiAssetManager_PushFolder(&g_assetManager, "tune/net");
    fiStreamBuf* const stream = fiAssetManager_Exists(&g_assetManager, kFileName, kExtension)
                                    ? fiStreamBuf_OpenAll(&g_assetManager, kFileName, kExtension, 0, true)
                                    : fiAssetManager_Create(&g_assetManager, kFileName, kExtension);
    --g_assetManager.m_folderDepth;
    return stream;
}

/** SpectatorHudItemPageMgr::Push @ 0x823121D8 | size: 0x74 */
void SpectatorHudItemPageMgr::Push(int page) {
    if (m_depth != 0 && m_pStack[m_depth - 1]->m_id == page) {
        return;
    }
    m_pStack[m_depth++] = m_pPages[page];
    Apply();
}

/** SpectatorHudItemPageMgr::Apply @ 0x82312250 | size: 0xD0 */
void SpectatorHudItemPageMgr::Apply() {
    if (m_depth != 0) {
        const SpectatorHudItemPage* const page = m_pStack[m_depth - 1];
        rage_DebugLog("Setting Current Spectator Hud Page %s",
                      static_cast<uint32_t>(page->m_id) < SPECTATOR_PAGE_COUNT ? kPageNames[page->m_id]
                                                                           : "UndefinedPage");
        page->Apply();
    } else {
        rage_DebugLog("Empty Stack, Setting default settings");
        SpectatorHudItemPage().Apply();
    }
}
