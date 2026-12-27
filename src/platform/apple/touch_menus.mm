/**
 * touch_menus.mm — fingers and the mouse on the menus of the game
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. All its screens are Flash movies. After each one is drawn, this file looks through its
 * parts: a prompt like "ACCEPT A" is a target that presses its button, a line of a list is one that is selected and accepted.
 * So the places are always those of the picture, in every language and on every page. A target is chosen when the finger
 * comes down, and something happens only when it is lifted; until then nothing moves under it.
 *
 * The buttons go the way of a controller (host_input.mm). The movies then do all that belongs to them: sounds, locked lines,
 * saved games. Only the number of the selected line is written directly, where the movie allows it.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/touch_menus.hpp"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <mutex>
#include <string>
#include <vector>

#include "platform/apple/movie_bounds.hpp"
#include "platform/apple/movie_lists.hpp"
#include "platform/host_renderer.hpp"
#include "platform/host_touch.hpp"
#include "rage/swf.hpp"
#include "rage/swf_definitions.hpp"
#include "rage/swf_internal.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using movieLists::GetElement;
using movieLists::GetLength;
using movieLists::GetVariable;
using rage::swfCONTEXT;
using rage::swfEDITTEXT;
using rage::swfINSTANCE;
using rage::swfOBJECT;
using rage::swfVALUE;

constexpr float kScreenWidth = 1280.0f;
constexpr float kScreenHeight = 720.0f;

// ── What lies on the screen ─────────────────────────────────────────────────

/** In pixels of the game's screen. */
struct Box {
    float m_left = FLT_MAX, m_top = FLT_MAX, m_right = -FLT_MAX, m_bottom = -FLT_MAX;

    bool IsEmpty() const { return m_left >= m_right || m_top >= m_bottom; }
    float GetMiddleY() const { return (m_top + m_bottom) * 0.5f; }

    void Add(float x, float y) {
        m_left = std::min(m_left, x);
        m_top = std::min(m_top, y);
        m_right = std::max(m_right, x);
        m_bottom = std::max(m_bottom, y);
    }
    void Add(const Box& other) {
        if (!other.IsEmpty()) {
            Add(other.m_left, other.m_top);
            Add(other.m_right, other.m_bottom);
        }
    }
    /** 0 inside. */
    float GetDistance(float x, float y) const {
        return std::hypot(std::max({m_left - x, x - m_right, 0.0f}), std::max({m_top - y, y - m_bottom, 0.0f}));
    }
};

/** The panels of the main menu lie askew. Their boxes are upright in a screen that is turned with them. */
struct Turn {
    float m_cosine = 1.0f, m_sine = 0.0f;

    void ToTurned(float& x, float& y) const {
        const float oldX = x;
        x = oldX * m_cosine + y * m_sine;
        y = y * m_cosine - oldX * m_sine;
    }
    bool IsOnScreen(const Box& box) const {
        const float x = (box.m_left + box.m_right) * 0.5f;
        const float y = (box.m_top + box.m_bottom) * 0.5f;
        const float screenX = x * m_cosine - y * m_sine;
        const float screenY = x * m_sine + y * m_cosine;
        return !box.IsEmpty() && screenX > 0.0f && screenY > 0.0f && screenX < kScreenWidth && screenY < kScreenHeight;
    }
};

constexpr int kNoRow = -1;

struct Target {
    Box      m_box;
    int      m_row = kNoRow;    // is selected first
    uint16_t m_button = 0;      // is pressed then
    int      m_count = 1;       // so many times
    bool     m_hasValue = false;    // left and right change it
};

/** How a movie lets its selected line be changed. */
enum class Selection {
    kNone,
    kWritten,       // in m_pSelection
    kStepped,       // with the cross, one line after the other
};

struct Movie {
    const swfCONTEXT*   m_pContext = nullptr;
    int                 m_page = 0;             // another one: the targets are others
    int                 m_user = 0;
    bool                m_isReady = true;       // it takes buttons now
    bool                m_isAlone = false;      // nothing below it can be touched
    bool                m_isMenu = false;       // also while it has no targets
    Selection           m_selection = Selection::kNone;
    const char*         m_pSelection = nullptr; // the variable
    bool                m_isInMenuList = false; // the variable is an array with one number for each page
    int                 m_row = kNoRow;         // the selected one
    int                 m_rowCount = 0;         // more than 0: after the last comes the first
    float               m_stepX = 0.0f;         // a finger that has moved so far presses left or right; 0: never
    float               m_stepY = 0.0f;
    Turn                m_turn;                 // of the boxes
    std::vector<Box>    m_scores;               // in play: a tap on one pauses the game
    std::vector<Target> m_targets;
};

constexpr float kPageStep = 150.0f;     // pixels
constexpr float kValueStep = 60.0f;
constexpr float kLineStep = 40.0f;

int GetInt(swfCONTEXT& movie, const char* pName, int missing = 0) {
    const swfVALUE* const pVariable = movie.FindVariable(pName);
    return pVariable != nullptr ? pVariable->ToInt() : missing;
}

bool AreEqual(swfCONTEXT& movie, const char* pFirst, const char* pSecond) {
    const swfVALUE* const pOne = movie.FindVariable(pFirst);
    const swfVALUE* const pOther = movie.FindVariable(pSecond);
    return pOne != nullptr && pOther != nullptr && pOne->ToInt() == pOther->ToInt();
}

bool IsSeen(const swfINSTANCE& instance) {
    return instance.m_bVisible && !instance.m_drawState.IsHidden();
}

bool HasName(const swfINSTANCE& instance, const char* pName) {
    return instance.m_name != nullptr && std::strcmp(instance.m_name, pName) == 0;
}

/** Only among those that are drawn. */
swfINSTANCE* FindSeen(swfINSTANCE* pParent, const char* pName) {
    if (pParent == nullptr || !IsSeen(*pParent)) {
        return nullptr;
    }
    if (HasName(*pParent, pName)) {
        return pParent;
    }
    for (swfINSTANCE* pChild = pParent->m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        if (swfINSTANCE* const pFound = FindSeen(pChild, pName)) {
            return pFound;
        }
    }
    return nullptr;
}

/** A movie and how its boxes are turned. */
struct View {
    swfCONTEXT& m_movie;
    Turn        m_turn;
};

/** The stage of a movie covers the screen. */
void AddCorner(Box& box, const View& view, const rage::swfMATRIX& matrix, float x, float y) {
    float screenX = (matrix.m_a * x + matrix.m_c * y + matrix.m_x) * kScreenWidth / view.m_movie.m_pFile->m_width;
    float screenY = (matrix.m_b * x + matrix.m_d * y + matrix.m_y) * kScreenHeight / view.m_movie.m_pFile->m_height;
    view.m_turn.ToTurned(screenX, screenY);
    box.Add(screenX, screenY);
}

/** As askew as the first of these parts that is seen. */
Turn FindTurn(swfCONTEXT& movie) {
    for (const char* const pName : {"slotsColumn0", "slotsLeft", "buttonPrompts_AB"}) {
        if (const swfINSTANCE* const pPart = FindSeen(movie.m_pRoot, pName)) {
            const rage::swfMATRIX& matrix = pPart->m_drawState.m_worldMatrix;
            const float x = matrix.m_a * kScreenWidth / movie.m_pFile->m_width;
            const float y = matrix.m_b * kScreenHeight / movie.m_pFile->m_height;
            const float length = std::hypot(x, y);
            if (length > 0.0f) {
                return {x / length, y / length};
            }
        }
    }
    return {};
}

std::string GetText(swfCONTEXT& movie, const swfINSTANCE& instance) {
    if (instance.m_pObject == nullptr || instance.m_pObject->m_type != swfOBJECT::kEditText) {
        return "";
    }
    return movieBounds::GetText(movie, *static_cast<const swfEDITTEXT*>(instance.m_pObject), instance.m_drawState);
}

void AddText(Box& box, const View& view, const swfINSTANCE& instance) {
    movieBounds::TextPlace place;
    const swfEDITTEXT& field = *static_cast<const swfEDITTEXT*>(instance.m_pObject);
    if (movieBounds::FindText(view.m_movie, field, instance.m_drawState, place)) {
        AddCorner(box, view, instance.m_drawState.m_worldMatrix, place.m_left, 0.0f);
        AddCorner(box, view, instance.m_drawState.m_worldMatrix, place.m_right, place.m_height);
    }
}

/** All that is drawn of a part. */
void AddDrawn(Box& box, const View& view, swfINSTANCE& instance) {
    constexpr float kTwip = 0.05f;
    if (!IsSeen(instance)) {
        return;
    }
    if (instance.m_pFirstChild != nullptr) {
        for (swfINSTANCE* pChild = instance.m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
            AddDrawn(box, view, *pChild);
        }
        return;
    }
    if (instance.m_pObject == nullptr) {
        return;
    }
    if (instance.m_pObject->m_type == swfOBJECT::kEditText) {
        AddText(box, view, instance);
    } else if (const rage::swfRECT* const pBounds = instance.m_pObject->GetBounds()) {
        const rage::swfRECT bounds = movieBounds::Correct(*instance.m_pObject, *pBounds);
        const rage::swfMATRIX& matrix = instance.m_drawState.m_worldMatrix;
        AddCorner(box, view, matrix, static_cast<float>(bounds.m_left) * kTwip, static_cast<float>(bounds.m_top) * kTwip);
        AddCorner(box, view, matrix, static_cast<float>(bounds.m_right) * kTwip, static_cast<float>(bounds.m_bottom) * kTwip);
    }
}

Box GetBox(const View& view, swfINSTANCE& instance) {
    Box box;
    AddDrawn(box, view, instance);
    return box;
}

// ── Prompts ─────────────────────────────────────────────────────────────────

struct Prompt {
    const char* m_pName;
    uint16_t    m_button;
};

/** The names that the movies give their prompts and arrows. */
constexpr Prompt kPrompts[] = {
    {"button_A", XINPUT_GAMEPAD_A},
    {"accept", XINPUT_GAMEPAD_A},
    {"yes", XINPUT_GAMEPAD_A},
    {"confirm", XINPUT_GAMEPAD_A},
    {"skip", XINPUT_GAMEPAD_A},
    {"promptA", XINPUT_GAMEPAD_A},
    {"continuePrompt", XINPUT_GAMEPAD_A},
    {"button_B", XINPUT_GAMEPAD_B},
    {"back", XINPUT_GAMEPAD_B},
    {"backbutton", XINPUT_GAMEPAD_B},
    {"no", XINPUT_GAMEPAD_B},
    {"promptB", XINPUT_GAMEPAD_B},
    {"prompt_b", XINPUT_GAMEPAD_B},
    {"button_X", XINPUT_GAMEPAD_X},
    {"X_button", XINPUT_GAMEPAD_X},
    {"xButton", XINPUT_GAMEPAD_X},
    {"cancel", XINPUT_GAMEPAD_X},
    {"promptX", XINPUT_GAMEPAD_X},
    {"prompt_x", XINPUT_GAMEPAD_X},
    {"button_Y", XINPUT_GAMEPAD_Y},
    {"Y_button", XINPUT_GAMEPAD_Y},
    {"y_button", XINPUT_GAMEPAD_Y},
    {"promptY", XINPUT_GAMEPAD_Y},
    {"prompt_y", XINPUT_GAMEPAD_Y},
    {"LShoulderButton", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"LB", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"lb_button", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"prompt_lb", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"prev_prompt", XINPUT_GAMEPAD_LEFT_SHOULDER},
    {"RShoulderButton", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"RB", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"rb_button", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"prompt_rb", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"next_prompt", XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {"arrowUp", XINPUT_GAMEPAD_DPAD_UP},
    {"up", XINPUT_GAMEPAD_DPAD_UP},
    {"arrowDown", XINPUT_GAMEPAD_DPAD_DOWN},
    {"down", XINPUT_GAMEPAD_DPAD_DOWN},
    {"arrowLeft", XINPUT_GAMEPAD_DPAD_LEFT},
    {"Arrow_left", XINPUT_GAMEPAD_DPAD_LEFT},
    {"left", XINPUT_GAMEPAD_DPAD_LEFT},
    {"arrowRight", XINPUT_GAMEPAD_DPAD_RIGHT},
    {"Arrow_right", XINPUT_GAMEPAD_DPAD_RIGHT},
    {"right", XINPUT_GAMEPAD_DPAD_RIGHT},
};

/** The dialogs with several pages show these in the place of the usual ones. */
constexpr Prompt kPagePrompts[] = {
    {"yes", XINPUT_GAMEPAD_DPAD_RIGHT},
    {"no", XINPUT_GAMEPAD_B},
    {"cancel", XINPUT_GAMEPAD_DPAD_LEFT},
};

void AddPrompts(Movie& to, const View& view, swfINSTANCE& instance, bool isPaged = false) {
    if (!IsSeen(instance)) {
        return;
    }
    if (instance.m_name != nullptr) {
        isPaged = isPaged || HasName(instance, "prompts2");
        const auto hasName = [&instance](const Prompt& prompt) { return HasName(instance, prompt.m_pName); };
        const Prompt* const pEnd = isPaged ? std::end(kPagePrompts) : std::end(kPrompts);
        const Prompt* const pPrompt = std::find_if(isPaged ? std::begin(kPagePrompts) : std::begin(kPrompts), pEnd, hasName);
        if (pPrompt != pEnd) {
            Target target;
            target.m_box = GetBox(view, instance);
            target.m_button = pPrompt->m_button;
            if (view.m_turn.IsOnScreen(target.m_box)) {
                to.m_targets.push_back(target);
            }
            return;
        }
    }
    for (swfINSTANCE* pChild = instance.m_pFirstChild; pChild != nullptr; pChild = pChild->m_pNextSibling) {
        AddPrompts(to, view, *pChild, isPaged);
    }
}

// ── Lists ───────────────────────────────────────────────────────────────────

struct Line {
    int m_slot;
    Box m_box;
};

/** The children slot0, slot1 and so on that have a text. */
std::vector<Line> FindLines(const View& view, swfINSTANCE& list) {
    std::vector<Line> lines;
    for (swfINSTANCE* pSlot = list.m_pFirstChild; pSlot != nullptr; pSlot = pSlot->m_pNextSibling) {
        int slot = 0;
        if (pSlot->m_name == nullptr || std::sscanf(pSlot->m_name, "slot%d", &slot) != 1) {
            continue;
        }
        const Box box = GetBox(view, *pSlot);
        if (view.m_turn.IsOnScreen(box)) {
            lines.push_back({slot, box});
        }
    }
    std::sort(lines.begin(), lines.end(), [](const Line& one, const Line& other) {
        return one.m_box.GetMiddleY() < other.m_box.GetMiddleY();
    });
    return lines;
}

/** Makes the lines so high that they touch each other, and as wide as their panel. */
void FillPanel(std::vector<Line>& lines, float left, float right) {
    std::vector<float> middles;
    for (const Line& line : lines) {
        middles.push_back(line.m_box.GetMiddleY());
    }
    for (size_t i = 0; i < lines.size(); ++i) {
        const float half = (lines[i].m_box.m_bottom - lines[i].m_box.m_top) * 0.5f;
        const float above = i > 0 ? (middles[i] - middles[i - 1]) * 0.5f : -1.0f;
        const float below = i + 1 < lines.size() ? (middles[i + 1] - middles[i]) * 0.5f : -1.0f;
        Box& box = lines[i].m_box;
        box.m_left = std::min(box.m_left, left);
        box.m_right = std::max(box.m_right, right);
        box.m_top = middles[i] - (above >= 0.0f ? above : below >= 0.0f ? std::min(below, half * 1.5f) : half);
        box.m_bottom = middles[i] + (below >= 0.0f ? below : above >= 0.0f ? std::min(above, half * 1.5f) : half);
    }
}

/** From left to right in the panel of the main menu and the pause menu. */
void FillMenuPanel(const View& view, const swfINSTANCE& list, std::vector<Line>& lines) {
    const float left = GetVariable(view.m_movie, "panel_OffsetX").ToFloat();
    const float width = GetVariable(view.m_movie, "panel_Width").ToFloat();
    Box panel;
    if (list.m_pParent != nullptr && width > 0.0f) {
        const rage::swfMATRIX& matrix = list.m_pParent->m_drawState.m_worldMatrix;
        AddCorner(panel, view, matrix, left, 0.0f);
        AddCorner(panel, view, matrix, left + width, 0.0f);
    } else {
        for (const Line& line : lines) {
            panel.Add(line.m_box);
        }
    }
    FillPanel(lines, panel.m_left, panel.m_right);
}

/** One step of the cross for each line that is not the selected one. */
void AddSteppedLines(Movie& to, const std::vector<Line>& lines, int selectedSlot) {
    to.m_selection = Selection::kStepped;
    to.m_stepY = kLineStep;
    for (const Line& line : lines) {
        Target target;
        target.m_box = line.m_box;
        target.m_row = to.m_row + line.m_slot - selectedSlot;
        target.m_button = XINPUT_GAMEPAD_A;
        if (to.m_rowCount > 0) {
            target.m_row = (target.m_row + to.m_rowCount) % to.m_rowCount;
        }
        to.m_targets.push_back(target);
    }
}

/** The pictures from left to right. The chosen one is accepted, the others are so many steps away. */
void AddPictures(Movie& to, std::vector<Box>& pictures, const Box& chosen) {
    const float middle = (chosen.m_left + chosen.m_right) * 0.5f;
    std::sort(pictures.begin(), pictures.end(), [](const Box& one, const Box& other) { return one.m_left < other.m_left; });
    const auto isBefore = [middle](const Box& box) { return box.m_right < middle; };
    const int place = static_cast<int>(std::count_if(pictures.begin(), pictures.end(), isBefore));
    for (int i = 0; i < static_cast<int>(pictures.size()); ++i) {
        Target target;
        target.m_box = pictures[i];
        target.m_button = i == place ? XINPUT_GAMEPAD_A : i < place ? XINPUT_GAMEPAD_DPAD_LEFT : XINPUT_GAMEPAD_DPAD_RIGHT;
        target.m_count = std::max(std::abs(i - place), 1);
        to.m_targets.push_back(target);
    }
}

/** The faces below a player, or his clothes once he is chosen. */
void AddPlayers(Movie& to, const View& view) {
    const swfVALUE pages = GetVariable(view.m_movie, "charArrows");
    const int state = GetInt(view.m_movie, "STATE_CURRENT");
    for (int i = 0; i < GetLength(pages); ++i) {
        const swfVALUE page = GetElement(pages, i);
        if (GetElement(page, 0).ToInt() != state) {
            continue;
        }
        for (const int side : {0, 1}) {
            swfINSTANCE* const pPlayer = FindSeen(view.m_movie.m_pRoot, side == 0 ? "charSats0" : "charSats1");
            if (pPlayer == nullptr || GetElement(page, 1 + side).ToInt() == 0) {
                continue;    // it is the turn of the other one
            }
            constexpr const char* kFaces[] = {"icon0", "icon1", "icon2", "icon3", "icon4"};
            constexpr const char* kClothes[] = {"var0", "var1", "var2", "var3", "var4"};
            constexpr int kChosenFace = 2;
            std::vector<Box> pictures;
            Box chosen;
            const swfVALUE states =
                GetVariable(view.m_movie, side == 0 ? "GLOBAL_VARIANT_STATES_0" : "GLOBAL_VARIANT_STATES_1");
            for (int k = 0; k < static_cast<int>(std::size(kClothes)); ++k) {
                swfINSTANCE* const pClothes = FindSeen(pPlayer, kClothes[k]);
                const int clothes = GetElement(states, k).ToInt();    // 1: worn, 0: free, -1: locked
                if (pClothes != nullptr && clothes >= 0) {
                    pictures.push_back(GetBox(view, *pClothes));
                    chosen = clothes == 1 ? pictures.back() : chosen;
                }
            }
            const bool hasClothes = !pictures.empty();
            for (int k = 0; !hasClothes && k < static_cast<int>(std::size(kFaces)); ++k) {
                if (swfINSTANCE* const pFace = FindSeen(pPlayer, kFaces[k])) {
                    pictures.push_back(GetBox(view, *pFace));
                    chosen = k == kChosenFace ? pictures.back() : chosen;
                }
            }
            if (!chosen.IsEmpty()) {
                AddPictures(to, pictures, chosen);
            }
        }
    }
}

/** The main menu with all its pages (pongUI_001) and the pause menu (pongPause_001). */
void AddMenuLines(Movie& to, const View& view) {
    swfCONTEXT& movie = view.m_movie;
    constexpr int kStateColumn = 1;
    constexpr int kUnselectable = -3;
    swfINSTANCE* const pRoot = movie.m_pRoot;
    to.m_isMenu = true;
    const int menu = GetInt(movie, "MENU_ID");
    to.m_page = GetInt(movie, "STATE_CURRENT") * 1000 + menu;
    to.m_isReady = AreEqual(movie, "STATE_ACTION", "INPUT_READY_ON");
    to.m_user = GetElement(GetVariable(movie, "GLOBAL_CONTROLLER"), 0).ToInt();
    if (to.m_user < 0 || to.m_user >= kHostPadCount) {
        to.m_user = 0;
    }
    to.m_isReady = to.m_isReady && GetElement(GetVariable(movie, "DELAY"), to.m_user).ToInt() == 0;
    to.m_stepX = kPageStep;

    AddPlayers(to, view);

    // Tables with several columns: players, matches and results.
    if (swfINSTANCE* const pColumn = FindSeen(pRoot, "slotsColumn0")) {
        std::vector<Line> lines = FindLines(view, *pColumn);
        if (!lines.empty()) {
            FillMenuPanel(view, *pColumn, lines);
            to.m_pSelection = "menu_Selection";
            to.m_row = GetInt(movie, to.m_pSelection);
            AddSteppedLines(to, lines, to.m_row);
            return;
        }
    }
    swfINSTANCE* const pList = FindSeen(pRoot, "slotsLeft");
    if (pList == nullptr) {
        return;
    }
    std::vector<Line> lines = FindLines(view, *pList);
    FillMenuPanel(view, *pList, lines);
    if (AreEqual(movie, "STATE_CURRENT", "FE_LEVEL")) {     // the list goes on under the selected line
        swfVALUE cursor(0);
        pList->m_pParent->GetMember(swfVALUE("cursorSubPos"), cursor);
        to.m_pSelection = "GLOBAL_LEVEL_SEL";
        to.m_row = GetInt(movie, to.m_pSelection);
        to.m_rowCount = GetInt(movie, "numLevels");
        AddSteppedLines(to, lines, cursor.ToInt());
        return;
    }
    const swfVALUE page = GetElement(GetVariable(movie, "LIST_CURRENT"), menu);
    to.m_selection = Selection::kWritten;
    to.m_pSelection = "MENU_SELECTIONS";
    to.m_isInMenuList = true;
    to.m_row = GetElement(GetVariable(movie, to.m_pSelection), menu).ToInt();
    to.m_stepX = 0.0f;
    for (const Line& line : lines) {
        const swfVALUE entry = GetElement(page, line.m_slot);
        const int value = GetElement(entry, movieLists::kValueColumn).ToInt();
        if (line.m_slot >= GetLength(page) || value == kUnselectable) {
            continue;
        }
        Target target;
        target.m_box = line.m_box;
        target.m_row = line.m_slot;
        target.m_hasValue = value >= 0;
        // A line that leads to its own page has only a value: A would do nothing.
        const bool isOnlyValue =
            target.m_hasValue && GetElement(entry, kStateColumn).ToInt() == GetInt(movie, "STATE_CURRENT");
        target.m_button = isOnlyValue ? XINPUT_GAMEPAD_DPAD_RIGHT : XINPUT_GAMEPAD_A;
        to.m_targets.push_back(target);
    }
}

/** The menu of the training and its pages with explanations. */
void AddTrainingLines(Movie& to, const View& view) {
    swfCONTEXT& movie = view.m_movie;
    constexpr int kFirstExplanation = 36;
    to.m_isMenu = true;
    const int menu = GetInt(movie, "MENU_ID");
    const int state = GetInt(movie, "STATE_CURRENT");
    to.m_page = state * 1000 + menu;
    to.m_isReady = GetInt(movie, "TRANS") == 0 && GetInt(movie, "SAVING") != 1;
    to.m_stepX = state >= kFirstExplanation ? kPageStep : 0.0f;
    swfINSTANCE* const pList = FindSeen(movie.m_pRoot, "slotsA");
    if (pList == nullptr || !AreEqual(movie, "STATE_CURRENT", "TM_MAIN")) {
        return;
    }
    const swfVALUE page = GetElement(GetVariable(movie, "LIST_CURRENT"), menu);
    to.m_pSelection = "MENU_SELECTIONS";
    to.m_isInMenuList = true;
    to.m_row = GetElement(GetVariable(movie, to.m_pSelection), menu).ToInt();
    to.m_rowCount = GetLength(page);
    std::vector<Line> lines = FindLines(view, *pList);
    Box panel;
    for (const Line& line : lines) {
        panel.Add(line.m_box);
    }
    if (swfINSTANCE* const pRatings = FindSeen(movie.m_pRoot, "cursor")) {
        panel.Add(GetBox(view, *pRatings));
    }
    FillPanel(lines, panel.m_left, panel.m_right);
    // The selected line can be in each of the places; the texts tell in which one.
    char buffer[0x100];
    const char* const pSelected = GetElement(GetElement(page, to.m_row), 0).ToString(buffer, sizeof(buffer));
    for (swfINSTANCE* pSlot = pList->m_pFirstChild; pSlot != nullptr && pSelected != nullptr; pSlot = pSlot->m_pNextSibling) {
        swfINSTANCE* const pText = FindSeen(pSlot, "slot");
        int slot = 0;
        if (pText != nullptr && pSlot->m_name != nullptr && std::sscanf(pSlot->m_name, "slot%d", &slot) == 1 &&
            GetText(movie, *pText) == pSelected) {
            AddSteppedLines(to, lines, slot);
            return;
        }
    }
}

/** What is asked after a match, in the movie of the match. */
void AddRematchLines(Movie& to, const View& view) {
    swfCONTEXT& movie = view.m_movie;
    swfINSTANCE* const pList = FindSeen(movie.m_pRoot, "rematchList");
    if (pList == nullptr || (GetInt(movie, "iRematchInputMode") != 1 && GetInt(movie, "iTournamentInputMode") != 1)) {
        return;
    }
    std::vector<Line> lines = FindLines(view, *pList);
    Box panel;
    for (const Line& line : lines) {
        panel.Add(line.m_box);
    }
    FillPanel(lines, panel.m_left, panel.m_right);
    to.m_selection = Selection::kWritten;
    to.m_pSelection = "currentLevelSelection";
    to.m_row = GetInt(movie, to.m_pSelection);
    for (const Line& line : lines) {
        Target target;
        target.m_box = line.m_box;
        target.m_row = line.m_slot;
        target.m_button = XINPUT_GAMEPAD_A;
        to.m_targets.push_back(target);
    }
}

/** The clothes and arenas that a player can win. They are only looked at. */
void AddPrizes(Movie& to, const View& view, swfINSTANCE& prizes) {
    swfCONTEXT& movie = view.m_movie;
    constexpr const char* kNames[] = {"portraits", "shirt0", "shirt1", "shirt2", "shirt3", "shirt4", "level0", "level1"};
    to.m_stepX = kPageStep;
    to.m_selection = Selection::kWritten;
    to.m_pSelection = "CURRENT_SELECTION";
    to.m_row = GetInt(movie, to.m_pSelection);
    for (int i = 0; i < static_cast<int>(std::size(kNames)); ++i) {
        if (swfINSTANCE* const pPrize = FindSeen(&prizes, kNames[i])) {
            Target target;
            target.m_box = GetBox(view, *pPrize);
            target.m_row = i;
            if (view.m_turn.IsOnScreen(target.m_box)) {
                to.m_targets.push_back(target);
            }
        }
    }
}

/** The first line of the table has the names of the columns, so the players begin with 1. */
void AddLeaderboardLines(Movie& to, const View& view, swfINSTANCE& names) {
    swfCONTEXT& movie = view.m_movie;
    std::vector<Line> lines = FindLines(view, names);
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const Line& line) { return line.m_slot == 0; }), lines.end());
    constexpr float kMargin = 80.0f;
    FillPanel(lines, kMargin, kScreenWidth - kMargin);
    to.m_stepX = kPageStep;
    to.m_pSelection = "currentSelection";
    to.m_row = GetInt(movie, to.m_pSelection);
    AddSteppedLines(to, lines, to.m_row);
}

/** What a player has reached. The panels that a drill does not use wait above the picture. */
void AddScores(Movie& to, const View& view, swfINSTANCE* pParent, std::initializer_list<const char*> names) {
    for (const char* const pName : names) {
        swfINSTANCE* const pScore = FindSeen(pParent, pName);
        const Box box = pScore != nullptr ? GetBox(view, *pScore) : Box();
        if (!box.IsEmpty() && box.m_top + box.m_bottom > 0.0f) {
            to.m_scores.push_back(box);
        }
    }
}

/** A value can have a line of its own below the selected one, with an arrow at each side. It belongs to the selected line. */
void AddValueLine(Movie& to) {
    const auto isArrow = [](const Target& target) {
        return target.m_row == kNoRow &&
               (target.m_button == XINPUT_GAMEPAD_DPAD_LEFT || target.m_button == XINPUT_GAMEPAD_DPAD_RIGHT);
    };
    const auto arrow = std::find_if(to.m_targets.begin(), to.m_targets.end(), isArrow);
    const auto selected = std::find_if(to.m_targets.begin(), to.m_targets.end(), [&to](const Target& target) {
        return target.m_row != kNoRow && target.m_row == to.m_row && target.m_hasValue;
    });
    if (arrow == to.m_targets.end() || selected == to.m_targets.end()) {
        return;
    }
    const float end = arrow->m_box.m_bottom;
    const float old = selected->m_box.m_bottom;
    for (Target& target : to.m_targets) {
        if (target.m_row != kNoRow && target.m_box.m_top >= old - 1.0f && target.m_box.m_top < end && target.m_box.m_bottom > end) {
            target.m_box.m_top = end;
            selected->m_box.m_bottom = end;
        }
    }
}

Movie LookAt(swfCONTEXT& movie) {
    Movie found;
    found.m_pContext = &movie;
    swfINSTANCE* const pRoot = movie.m_pRoot;
    if (pRoot == nullptr) {
        return found;
    }
    const View view = {movie, FindTurn(movie)};
    found.m_turn = view.m_turn;
    if (movie.FindVariable("iButtonActive") != nullptr) {    // a dialog
        if (GetInt(movie, "iInputMode") == 0) {
            return found;
        }
        found.m_isAlone = true;
        AddPrompts(found, view, *pRoot);
        return found;
    }
    if (movie.FindVariable("TM_MAIN") != nullptr) {
        AddTrainingLines(found, view);
    } else if (movie.FindVariable("MENU_SELECTIONS") != nullptr) {
        AddMenuLines(found, view);
    } else if (movie.FindVariable("iRematchInputMode") != nullptr) {
        found.m_stepX = kPageStep;
        found.m_stepY = kLineStep;
        AddRematchLines(found, view);
        AddScores(found, view, pRoot, {"itzP1", "itzP2"});
    } else if (swfINSTANCE* const pPrizes = FindSeen(pRoot, "unlockables")) {
        AddPrizes(found, view, *pPrizes);
    } else if (swfINSTANCE* const pRanks = FindSeen(pRoot, "columnRank")) {
        AddLeaderboardLines(found, view, *pRanks);
    } else {
        found.m_stepX = kPageStep;
        found.m_stepY = kLineStep;
        if (swfINSTANCE* const pDrill = FindSeen(pRoot, "HUD")) {    // of the training
            AddScores(found, view, pDrill, {"counter", "timer", "timer2", "charge"});
        }
    }
    AddPrompts(found, view, *pRoot);
    AddValueLine(found);
    return found;
}

// ── Buttons ─────────────────────────────────────────────────────────────────

/** A press or a pause that is too short is not seen by the game, neither when it is slow nor when it is fast. */
constexpr uint32_t kShortestPictures = 4;
constexpr auto     kShortest = std::chrono::milliseconds(50);
constexpr auto     kLongestWait = std::chrono::milliseconds(1500);
constexpr size_t   kMostPresses = 4;    // a fast finger must not keep a list moving after it has gone

struct Press {
    uint16_t          m_button;
    const swfCONTEXT* m_pMovie;    // waits until it takes buttons; null: at once
};

/** A line that shall be selected, and a button for it. */
struct Choice {
    const swfCONTEXT* m_pMovie = nullptr;    // null: none
    int               m_page = 0;
    int               m_row = kNoRow;
    uint16_t          m_button = 0;
    int               m_count = 1;           // so many times
    int               m_steps = 0;           // presses until now
    Clock::time_point m_start;
};

/** What lies below a point. */
struct Place {
    Movie  m_movie;                  // without the targets
    Target m_target;
    bool   m_hasTarget = false;
    bool   m_isTapAnywhere = false;    // nothing on this screen can be chosen: a tap goes on
};

struct Finger {
    uintptr_t m_finger;
    float     m_startX, m_startY;
    float     m_x, m_y;
    float     m_reach;
    bool      m_isMouse = false;     // a click
    bool      m_isDecided = false;   // its target is known
    bool      m_isUp = false;
    bool      m_isGone = false;      // cancelled
    bool      m_isDrag = false;
    bool      m_isSideways = false;
    int       m_steps = 0;           // that the drag has pressed
    Place     m_place;               // below it
};

/** Of the mouse, while no button is held. */
struct Pointer {
    bool              m_hasMoved = false;    // since the last look
    bool              m_isNews = false;      // the game does not know of it yet
    float             m_x = 0.0f, m_y = 0.0f;
    Clock::time_point m_time;
    int               m_page = kNoRow;       // and place of the line that it has selected
    float             m_top = 0.0f;
    int               m_row = kNoRow;
    float             m_chosenX = 0.0f, m_chosenY = 0.0f;    // where it was then
};

struct State {
    std::mutex          m_mutex;
    std::vector<Movie>  m_movies;        // of the picture that is drawn
    std::vector<Movie>  m_shown;         // of the one before
    std::vector<Finger> m_fingers;
    Pointer             m_pointer;
    Choice              m_choice;
    std::deque<Press>   m_presses;
    Clock::time_point   m_pressQueued;
    bool                m_isDown = false;    // the first of m_presses
    uint32_t            m_changePicture = 0;    // of the last change between up and down
    Clock::time_point   m_changeTime;
    int                 m_user = 0;
};
State& s_state = *new State;    // never destroyed, the game's threads can outlive the static objects

/** TT_TOUCH=1: the log tells what can be touched and what happens. */
bool IsLogged() {
    static const char* const s_pTouch = std::getenv("TT_TOUCH");
    return s_pTouch != nullptr && s_pTouch[0] == '1';
}

void Queue(uint16_t button, const swfCONTEXT* pMovie) {
    if (button == 0) {
        return;
    }
    if (s_state.m_presses.empty()) {
        s_state.m_pressQueued = Clock::now();
    }
    s_state.m_presses.push_back({button, pMovie});
}

const Movie* FindShown(const swfCONTEXT* pContext) {
    const auto isIt = [pContext](const Movie& movie) { return movie.m_pContext == pContext; };
    const auto found = std::find_if(s_state.m_shown.begin(), s_state.m_shown.end(), isIt);
    return found != s_state.m_shown.end() ? &*found : nullptr;
}

/** While the movie is locked. */
void GoOnWithChoice(const Movie& movie, swfCONTEXT& context) {
    Choice& choice = s_state.m_choice;
    if (choice.m_pMovie != movie.m_pContext) {
        return;
    }
    constexpr int kMostSteps = 40;
    if (movie.m_page != choice.m_page || choice.m_steps > kMostSteps ||
        (!movie.m_isReady && Clock::now() - choice.m_start > kLongestWait)) {
        choice = {};
        return;
    }
    if (!movie.m_isReady || !s_state.m_presses.empty()) {
        return;
    }
    if (choice.m_row == kNoRow || movie.m_row == choice.m_row) {
        for (int i = 0; i < choice.m_count; ++i) {
            Queue(choice.m_button, movie.m_pContext);
        }
        choice = {};
        return;
    }
    if (movie.m_selection == Selection::kWritten) {
        if (movie.m_isInMenuList) {
            context.SetArrayElement(movie.m_pSelection, GetInt(context, "MENU_ID"), swfVALUE(choice.m_row));
        } else {
            context.SetInt(movie.m_pSelection, choice.m_row);
        }
        ++choice.m_steps;
        return;
    }
    int way = choice.m_row - movie.m_row;
    if (movie.m_rowCount > 0) {
        way = (way + movie.m_rowCount) % movie.m_rowCount;
        way = way > movie.m_rowCount / 2 ? way - movie.m_rowCount : way;
    }
    Queue(way > 0 ? XINPUT_GAMEPAD_DPAD_DOWN : XINPUT_GAMEPAD_DPAD_UP, movie.m_pContext);
    choice.m_start = Clock::now();
    ++choice.m_steps;
}

// ── Fingers ─────────────────────────────────────────────────────────────────

/** Prompts and arrows can lie on a line, so they come first; beside all targets the nearest one counts. */
Place FindPlace(float pointX, float pointY, float reach) {
    Place found;
    float best = FLT_MAX;
    bool isMenu = false;
    bool hasTargets = false;
    bool isAsking = false;    // there is more than one thing to do
    for (auto movie = s_state.m_shown.rbegin(); movie != s_state.m_shown.rend(); ++movie) {
        float x = pointX;
        float y = pointY;
        movie->m_turn.ToTurned(x, y);
        for (const Target& target : movie->m_targets) {
            const bool isLine = target.m_row != kNoRow;
            const float distance = target.m_box.GetDistance(x, y);
            const float order = distance > 0.0f ? distance + 1.0f : isLine ? 0.5f : 0.0f;
            if (distance <= reach && order < best) {
                best = order;
                found.m_target = target;
                found.m_hasTarget = true;
                found.m_movie = *movie;
            }
            isAsking = isAsking || isLine || target.m_button != XINPUT_GAMEPAD_A;
        }
        isAsking = isAsking || movie->m_isAlone;
        isMenu = isMenu || movie->m_isMenu;
        hasTargets = hasTargets || !movie->m_targets.empty();
        if (movie->m_isAlone) {
            break;
        }
        if (found.m_movie.m_pContext == nullptr && (movie->m_isMenu || !movie->m_targets.empty())) {
            found.m_movie = *movie;
        }
    }
    // The start screen is a page of the main menu without lines. Where only "continue" or "skip" is seen, or nothing, there
    // is no need to hit it.
    const bool isStart = isMenu && !hasTargets && found.m_movie.m_isReady;
    found.m_isTapAnywhere = !isAsking && !found.m_hasTarget && (!isMenu || isStart);
    found.m_movie.m_targets.clear();
    return found;
}

/**
 * The lines can move while the mouse rests: a long list goes on when a line is selected, and the line of a value opens and
 * closes. The line that the mouse has selected stays its line then, until it has really gone on; or the selection would run
 * away below it.
 */
bool KeepsLine(const Place& place, float x, float y) {
    constexpr float kSamePlace = 4.0f;    // pixels
    constexpr float kHalfLine = 12.0f;
    const Pointer& pointer = s_state.m_pointer;
    const Target& target = place.m_target;
    if (!place.m_hasTarget || target.m_row == kNoRow || pointer.m_page != place.m_movie.m_page || pointer.m_row == target.m_row) {
        return false;
    }
    if (std::fabs(pointer.m_top - target.m_box.m_top) < kSamePlace) {
        return true;
    }
    return std::hypot(x - pointer.m_chosenX, y - pointer.m_chosenY) < kHalfLine &&
           FindPlace(pointer.m_chosenX, pointer.m_chosenY, 0.0f).m_target.m_row != pointer.m_row;
}

/** A click takes the line that is lit. */
void TakeKeptLine(Place& place, float x, float y) {
    const Pointer& pointer = s_state.m_pointer;
    const Movie* const pShown = FindShown(place.m_movie.m_pContext);
    if (pShown == nullptr || pShown->m_row != pointer.m_row || !KeepsLine(place, x, y)) {
        return;
    }
    for (const Target& target : pShown->m_targets) {
        if (target.m_row == pointer.m_row) {
            place.m_target = target;
        }
    }
}

void Decide(Finger& finger) {
    finger.m_isDecided = true;
    finger.m_place = FindPlace(finger.m_startX, finger.m_startY, finger.m_reach);
    Place& place = finger.m_place;
    if (finger.m_isMouse) {
        TakeKeptLine(place, finger.m_startX, finger.m_startY);
    }
    if (place.m_hasTarget && place.m_target.m_hasValue) {
        place.m_movie.m_stepX = kValueStep;
    }
    if (IsLogged()) {
        std::fprintf(stderr, "[touch] finger at %.0f,%.0f: line %d, button %04X, page %d%s\n", finger.m_startX, finger.m_startY,
                     place.m_target.m_row, static_cast<unsigned>(place.m_target.m_button), place.m_movie.m_page,
                     place.m_isTapAnywhere ? ", anywhere" : place.m_hasTarget ? "" : ", no target");
    }
}

void Choose(const Place& place, uint16_t button) {
    s_state.m_user = place.m_movie.m_user;
    s_state.m_choice = {place.m_movie.m_pContext, place.m_movie.m_page, place.m_target.m_row, button,
                        place.m_target.m_count, 0, Clock::now()};
}

/** A list follows the finger: what is below comes up. */
void Drag(Finger& finger) {
    const float x = finger.m_x - finger.m_startX;
    const float y = finger.m_y - finger.m_startY;
    if (!finger.m_isDrag) {
        constexpr float kShortestDrag = 16.0f;
        if (std::hypot(x, y) < std::max(kShortestDrag, finger.m_reach * 0.6f)) {
            return;
        }
        finger.m_isDrag = true;
        finger.m_isSideways = std::fabs(x) > std::fabs(y);
        if (finger.m_isSideways && finger.m_place.m_hasTarget && finger.m_place.m_target.m_hasValue) {
            Choose(finger.m_place, 0);
        }
    }
    const Movie& movie = finger.m_place.m_movie;
    const float step = finger.m_isSideways ? movie.m_stepX : movie.m_stepY;
    if (step <= 0.0f || movie.m_pContext == nullptr) {
        return;
    }
    const Movie* const pShown = FindShown(movie.m_pContext);
    if (pShown == nullptr || pShown->m_page != movie.m_page) {
        return;
    }
    // A value goes the way of the finger, a page or a list the other way.
    const bool isValue = finger.m_isSideways && finger.m_place.m_target.m_hasValue;
    const int steps = static_cast<int>((finger.m_isSideways ? x : y) / step);
    while (finger.m_steps != steps && s_state.m_presses.size() < kMostPresses) {
        const bool isMore = steps > finger.m_steps;
        const bool isNext = isValue == isMore;
        finger.m_steps += isMore ? 1 : -1;
        s_state.m_user = movie.m_user;
        Queue(finger.m_isSideways ? (isNext ? XINPUT_GAMEPAD_DPAD_RIGHT : XINPUT_GAMEPAD_DPAD_LEFT)
                                  : (isNext ? XINPUT_GAMEPAD_DPAD_DOWN : XINPUT_GAMEPAD_DPAD_UP), movie.m_pContext);
    }
}

void Lift(const Finger& finger) {
    if (finger.m_isDrag) {
        return;
    }
    if (finger.m_place.m_isTapAnywhere) {
        s_state.m_user = finger.m_place.m_movie.m_user;
        if (s_state.m_presses.empty()) {    // more taps on such a screen mean nothing more
            Queue(XINPUT_GAMEPAD_A, nullptr);
        }
    } else if (finger.m_place.m_hasTarget) {
        const Movie* const pShown = FindShown(finger.m_place.m_movie.m_pContext);
        if (pShown != nullptr && pShown->m_page == finger.m_place.m_movie.m_page) {
            Choose(finger.m_place, finger.m_place.m_target.m_button);
        }
    }
}

// ── The mouse ───────────────────────────────────────────────────────────────

/** The movie of the menus says so at each button. Otherwise the game shows its film after 20 seconds, whatever the mouse does. */
void TellOfPerson(const Movie& movie, swfCONTEXT& context) {
    constexpr const char* kSign = "GLOBAL_START_ATTRACT";
    if (s_state.m_pointer.m_isNews && movie.m_isMenu && context.FindVariable(kSign) != nullptr) {
        s_state.m_pointer.m_isNews = false;
        context.SetInt(kSign, 1);
    }
}

/** Where only the pointer is, a line is selected and nothing is pressed. A page that is just opening gets a moment. */
void FollowPointer() {
    constexpr auto kPatience = std::chrono::milliseconds(500);
    Pointer& pointer = s_state.m_pointer;
    if (!pointer.m_hasMoved) {
        return;
    }
    pointer.m_isNews = true;
    if (!s_state.m_fingers.empty() || s_state.m_choice.m_button != 0) {
        pointer.m_hasMoved = false;    // a click counts more
        return;
    }
    const Place place = FindPlace(pointer.m_x, pointer.m_y, 0.0f);
    if (place.m_movie.m_pContext != nullptr && !place.m_movie.m_isReady && Clock::now() - pointer.m_time < kPatience) {
        return;
    }
    pointer.m_hasMoved = false;
    const Target& target = place.m_target;
    if (!place.m_hasTarget || target.m_row == kNoRow || !place.m_movie.m_isReady) {
        pointer.m_page = kNoRow;
        return;
    }
    if (KeepsLine(place, pointer.m_x, pointer.m_y)) {
        return;
    }
    pointer.m_page = place.m_movie.m_page;
    pointer.m_top = target.m_box.m_top;
    pointer.m_row = target.m_row;
    pointer.m_chosenX = pointer.m_x;
    pointer.m_chosenY = pointer.m_y;
    if (target.m_row != place.m_movie.m_row) {
        if (IsLogged()) {
            std::fprintf(stderr, "[touch] pointer at %.0f,%.0f: line %d, page %d\n", pointer.m_x, pointer.m_y, target.m_row,
                         place.m_movie.m_page);
        }
        Choose(place, 0);
    }
}

/** When something has changed on the screen. */
void LogTargets() {
    static std::string s_last;
    std::string text;
    for (const Movie& movie : s_state.m_shown) {
        char line[0x100];
        std::snprintf(line, sizeof(line), "[touch] page %d%s%s, line %d%s\n", movie.m_page, movie.m_isMenu ? " of a menu" : "",
                      movie.m_isAlone ? ", a dialog" : "", movie.m_row, movie.m_isReady ? "" : ", waits");
        text += line;
        if (!movie.m_isReady) {
            continue;    // its parts are moving
        }
        for (const Target& target : movie.m_targets) {
            std::snprintf(line, sizeof(line), "[touch]   %4.0f %4.0f %4.0f %4.0f line %d button %04X%s\n", target.m_box.m_left,
                          target.m_box.m_top, target.m_box.m_right, target.m_box.m_bottom, target.m_row,
                          static_cast<unsigned>(target.m_button), target.m_hasValue ? " value" : "");
            text += line;
        }
    }
    if (text != s_last) {
        s_last = text;
        std::fprintf(stderr, "[touch] picture %u\n%s", hostRenderer_GetPictureNumber(), text.c_str());
    }
}

}  // namespace

void hostTouch_SeeMovie(rage::swfCONTEXT& movie) {
    Movie found = LookAt(movie);
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    GoOnWithChoice(found, movie);
    TellOfPerson(found, movie);
    s_state.m_movies.push_back(std::move(found));
}

namespace touch::menus {

void Pass(const Contact& contact, double reach, bool isMouse) {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    const float x = static_cast<float>(contact.m_point.x);
    const float y = static_cast<float>(contact.m_point.y);
    if (contact.m_phase == Phase::kBegan) {
        Finger finger = {};
        finger.m_finger = contact.m_finger;
        finger.m_startX = finger.m_x = x;
        finger.m_startY = finger.m_y = y;
        finger.m_reach = static_cast<float>(reach);
        finger.m_isMouse = isMouse;
        s_state.m_fingers.push_back(finger);
        return;
    }
    for (Finger& finger : s_state.m_fingers) {
        if (finger.m_finger != contact.m_finger || finger.m_isUp || finger.m_isGone) {
            continue;
        }
        if (contact.m_phase == Phase::kCancelled) {
            finger.m_isGone = true;
            continue;
        }
        finger.m_x = x;
        finger.m_y = y;
        finger.m_isUp = contact.m_phase == Phase::kEnded;
    }
}

void Hover(CGPoint point) {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    Pointer& pointer = s_state.m_pointer;
    pointer.m_hasMoved = true;
    pointer.m_x = static_cast<float>(point.x);
    pointer.m_y = static_cast<float>(point.y);
    pointer.m_time = Clock::now();
}

void Step(CGPoint point, int lines) {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    const Place place = FindPlace(static_cast<float>(point.x), static_cast<float>(point.y), 0.0f);
    const Movie& movie = place.m_movie;
    if (movie.m_pContext == nullptr || !movie.m_isReady || (movie.m_row == kNoRow && movie.m_stepY <= 0.0f)) {
        return;
    }
    s_state.m_user = movie.m_user;
    for (int i = 0; i < std::abs(lines) && s_state.m_presses.size() < kMostPresses; ++i) {
        Queue(lines > 0 ? XINPUT_GAMEPAD_DPAD_DOWN : XINPUT_GAMEPAD_DPAD_UP, movie.m_pContext);
    }
}

void GoBack() {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    for (auto movie = s_state.m_shown.rbegin(); movie != s_state.m_shown.rend() && !movie->m_isAlone; ++movie) {
        for (const Target& target : movie->m_targets) {
            if (target.m_button == XINPUT_GAMEPAD_B && target.m_row == kNoRow) {
                s_state.m_user = movie->m_user;
                Queue(XINPUT_GAMEPAD_B, movie->m_pContext);
                return;
            }
        }
    }
}

void FinishPicture() {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    s_state.m_shown = std::move(s_state.m_movies);
    s_state.m_movies.clear();
    if (IsLogged()) {
        LogTargets();
    }
    for (Finger& finger : s_state.m_fingers) {
        if (!finger.m_isDecided) {
            Decide(finger);
        }
        Drag(finger);
        if (finger.m_isUp) {
            Lift(finger);
        }
    }
    FollowPointer();
    const auto isDone = [](const Finger& finger) { return finger.m_isUp || finger.m_isGone; };
    s_state.m_fingers.erase(std::remove_if(s_state.m_fingers.begin(), s_state.m_fingers.end(), isDone), s_state.m_fingers.end());
    if (s_state.m_choice.m_pMovie != nullptr && FindShown(s_state.m_choice.m_pMovie) == nullptr) {
        s_state.m_choice = {};
    }
}

bool IsOnScore(CGPoint point, double reach) {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    const auto isOver = [](const Movie& movie) { return movie.m_isMenu || movie.m_isAlone; };
    if (std::any_of(s_state.m_shown.begin(), s_state.m_shown.end(), isOver)) {
        return false;
    }
    for (const Movie& movie : s_state.m_shown) {
        for (const Box& box : movie.m_scores) {
            if (box.GetDistance(static_cast<float>(point.x), static_cast<float>(point.y)) <= reach) {
                return true;
            }
        }
    }
    return false;
}

void OpenPause() {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    s_state.m_user = 0;
    Queue(XINPUT_GAMEPAD_START, nullptr);
}

void AddPresses(uint32_t user, XINPUT_GAMEPAD& pad) {
    const std::lock_guard<std::mutex> lock(s_state.m_mutex);
    if (s_state.m_presses.empty() || user != static_cast<uint32_t>(s_state.m_user)) {
        return;
    }
    const auto now = Clock::now();
    const uint32_t picture = hostRenderer_GetPictureNumber();
    const Press press = s_state.m_presses.front();
    const bool isLongEnough =
        picture - s_state.m_changePicture >= kShortestPictures && now - s_state.m_changeTime >= kShortest;
    if (s_state.m_isDown) {
        if (isLongEnough) {
            s_state.m_isDown = false;
            s_state.m_presses.pop_front();
            s_state.m_pressQueued = now;
            s_state.m_changePicture = picture;
            s_state.m_changeTime = now;
            return;
        }
    } else {
        if (now - s_state.m_pressQueued > kLongestWait) {    // the game has not asked for so long, as while it loads
            s_state.m_presses.clear();
            return;
        }
        const Movie* const pMovie = FindShown(press.m_pMovie);
        const bool isTaken = press.m_pMovie == nullptr || (pMovie != nullptr && pMovie->m_isReady);
        if (!isLongEnough || !isTaken) {
            return;
        }
        s_state.m_isDown = true;
        s_state.m_changePicture = picture;
        s_state.m_changeTime = now;
        if (IsLogged()) {
            std::fprintf(stderr, "[touch] picture %u: button %04X for player %d\n", picture,
                         static_cast<unsigned>(press.m_button), s_state.m_user + 1);
        }
    }
    pad.wButtons |= press.m_button;
}

}  // namespace touch::menus

#endif  // TT_PLATFORM_APPLE
