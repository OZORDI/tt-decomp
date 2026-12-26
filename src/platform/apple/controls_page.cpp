/**
 * controls_page.cpp — the line Motion Controls in the game options of the main menu and of the pause menu
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The movies stay as they are and get one more line below Vibration (main menu) or at the end
 * (pause menu), see movie_lists.hpp.
 *
 * A page of the main menu draws ten lines, and its game options have ten already. The movie reads the values from
 * LIST_GAME_OPTIONS and draws LIST_CURRENT, so the first list gets all eleven lines and the second one ten of them: without the
 * last one, or, when the player goes on from there, without the first one. Both have the same lines, not copies.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_controls_page.hpp"

#include "platform/apple/motion_controls.hpp"
#include "platform/apple/movie_lists.hpp"
#include "ui/front_end_state.hpp"
#include "ui/hud_pause.hpp"

using namespace movieLists;
using rage::swfCONTEXT;
using rage::swfVALUE;

namespace {

const Text kMotionControls = {"MOTION CONTROLS", "CONTROL POR MOVIMIENTO", "DÉTECTION DE MOUVEMENT", "BEWEGUNGSSTEUERUNG",
                              "COMANDI DI MOVIMENTO"};

constexpr int  kFrontEndMenu = 8;    // indices in the lists of the menus
constexpr int  kPauseMenu = 7;
constexpr int  kFrontEndLines = 10;
constexpr int  kPauseLines = 7;
constexpr int  kPlaceInFrontEnd = 2;    // below Vibration
constexpr char kTopLines[] = "MOTION_LINES_TOP";
constexpr char kBottomLines[] = "MOTION_LINES_BOTTOM";

bool s_isAtBottom = false;
int  s_selection = 0;
int  s_frontEndPage = FE_NONE;
int  s_pausePage = hudPause::PAGE_NONE;

/** The memory of the movie has to be bound. */
swfVALUE MakeLine(const swfVALUE& state, int language) {
    std::vector<swfVALUE> line = {swfVALUE(kMotionControls[language]), state, swfVALUE(motion::IsOn() ? 1 : 0),
                                  swfVALUE(kOff[language]), swfVALUE(kOn[language])};
    return MakeArray(line);
}

void SetVariable(swfCONTEXT& movie, const char* pName, const swfVALUE& value) {
    if (swfVALUE* const pVariable = movie.FindOrAddVariable(pName)) {
        *pVariable = value;
    }
}

void ReadLine(const swfVALUE& line) {
    motion::Set(GetElement(line, kValueColumn).ToInt() > 0);
}

/** Only for the list that the movie has made itself, so also after it was made anew. */
void AddFrontEndLine(swfCONTEXT& movie, int language) {
    std::vector<swfVALUE> lines = GetElements(GetVariable(movie, "LIST_GAME_OPTIONS"));
    std::vector<swfVALUE> defaults = GetElements(GetVariable(movie, "DEFAULTS_GAME_OPTIONS"));
    if (lines.size() != kFrontEndLines || defaults.size() < kFrontEndLines) {
        return;
    }
    defaults.resize(kFrontEndLines);
    const swfVALUE state = GetVariable(movie, "FE_GAME_OPTIONS");    // the movie also compares the types
    movie.Bind(true);
    const swfVALUE line = MakeLine(state, language);
    std::vector<swfVALUE> shown = lines;
    shown.insert(shown.begin() + kPlaceInFrontEnd, line);
    std::vector<swfVALUE> top(shown.begin(), shown.end() - 1);
    std::vector<swfVALUE> bottom(shown.begin() + 1, shown.end());
    // At the end, because the movie has fixed numbers for the others.
    lines.push_back(line);
    defaults.push_back(swfVALUE(0));
    SetVariable(movie, kTopLines, MakeArray(top));
    SetVariable(movie, kBottomLines, MakeArray(bottom));
    SetVariable(movie, "DEFAULTS_GAME_OPTIONS", MakeArray(defaults));
    SetVariable(movie, "LIST_GAME_OPTIONS", MakeArray(lines));
    movie.Unbind();
}

/** Where the movie goes from one end of its ten lines to the other, the eleventh one comes first. */
void Scroll(swfCONTEXT& movie) {
    constexpr int kLast = kFrontEndLines - 1;
    int selection = GetElement(GetVariable(movie, "MENU_SELECTIONS"), kFrontEndMenu).ToInt();
    const bool goesDown = s_selection == kLast && selection == 0;
    const bool goesUp = s_selection == 0 && selection == kLast;
    if (goesDown || goesUp) {
        s_isAtBottom = !s_isAtBottom;
        selection = s_isAtBottom ? kLast : 0;
        movie.SetArrayElement("MENU_SELECTIONS", kFrontEndMenu, swfVALUE(selection));
    }
    s_selection = selection;
}

}  // namespace

void hostControlsPage_UpdateFrontEnd(swfCONTEXT& movie, int page, int language) {
    const bool isNew = page != s_frontEndPage;
    s_frontEndPage = page;
    if (page != FE_OPTIONS && page != FE_GAME_OPTIONS) {
        return;
    }
    AddFrontEndLine(movie, GetTextLanguage(language));
    if (movie.FindVariable(kTopLines) == nullptr) {
        return;    // the stand-in menu has other lists
    }
    const swfVALUE line = GetElement(GetVariable(movie, "LIST_GAME_OPTIONS"), kFrontEndLines);
    if (page == FE_OPTIONS) {
        if (isNew) {
            // Comes back from the page, or the pause menu has changed it.
            motion::Save();
            if (rage::swfBASE* const pLine = line.ToObject()) {
                pLine->SetMember(swfVALUE(kValueColumn), swfVALUE(motion::IsOn() ? 1 : 0));
            }
        }
        s_isAtBottom = false;
        s_selection = 0;
    } else {
        Scroll(movie);
        ReadLine(line);
    }
    movie.SetArrayElement("LIST_CURRENT", kFrontEndMenu, GetVariable(movie, s_isAtBottom ? kBottomLines : kTopLines));
}

void hostControlsPage_UpdatePause(swfCONTEXT& movie, int page, int language) {
    const bool isNew = page != s_pausePage;
    s_pausePage = page;
    if (page != hudPause::PAGE_OPTIONS && page != hudPause::PAGE_OPTIONS_GAME) {
        if (isNew) {
            motion::Save();
        }
        return;
    }
    std::vector<swfVALUE> lines = GetElements(GetVariable(movie, "LIST_iPAUSE_OPTIONS_GAME"));
    if (lines.size() == kPauseLines) {
        const swfVALUE state = GetVariable(movie, "iPAUSE_OPTIONS_GAME");
        movie.Bind(true);
        lines.push_back(MakeLine(state, GetTextLanguage(language)));
        const swfVALUE list = MakeArray(lines);
        SetVariable(movie, "LIST_iPAUSE_OPTIONS_GAME", list);
        movie.Unbind();
        movie.SetArrayElement("LIST_CURRENT", kPauseMenu, list);
    }
    if (lines.size() != kPauseLines + 1) {
        return;
    }
    if (page == hudPause::PAGE_OPTIONS_GAME) {
        ReadLine(lines[kPauseLines]);
    } else if (rage::swfBASE* const pLine = lines[kPauseLines].ToObject(); pLine != nullptr && isNew) {
        pLine->SetMember(swfVALUE(kValueColumn), swfVALUE(motion::IsOn() ? 1 : 0));
    }
}

#endif  // TT_PLATFORM_APPLE
