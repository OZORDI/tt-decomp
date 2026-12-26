/**
 * hud_leaderboard.cpp — the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Plays the "leaderboard" movie. pongLeaderboardContext drives it.
 */
#include "hud_leaderboard.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/data/gd_unlock_internal.hpp"
#include "game/network/live_leaderboard.hpp"
#include "hud_internal.hpp"
#include "rage/debug_log.h"
#include "rage/io_pad.hpp"
#include "rage/sys_param.hpp"
#include "xam/input.h"
#include "game/camera/gd_timeline.hpp"
#include "game/network/pong_live_manager.hpp"
#include "game/pong_controls.hpp"
#include "rage/time_manager.hpp"

using rage::rlStatsReader;
using rage::rlStatsView;
using rage::swfCONTEXT;
using rage::swfVALUE;


sysParam PARAM_debugboards("debugboards");              // @ 0x825D0908

int g_leaderboardDebugLevel = 0;                        // @ 0x82606630
bool g_otherColumnsRequested = false;                   // @ 0x82606634  the read is the second one of the page
bool g_leaderboardHasData = false;                      // @ 0x82606635
bool g_hasNoFriends = false;                            // @ 0x82606636
bool g_findLeaderboardUser = true;                      // @ 0x825C40FE  the next page is the one with the player

namespace {

// Columns of the table after the gamertag
constexpr int kExhibitionColumns = 4;
constexpr int kTournamentColumns = 5;

// Leaderboards of the service. Those with "Unk" are not shown.
constexpr int32_t kTournamentSkill = static_cast<int32_t>(0xFFFF0000);
constexpr int32_t kExhibitionSkill = static_cast<int32_t>(0xFFFF0001);
enum Leaderboard : int32_t {
    kExhibitionWeekLosses = 4,
    kExhibitionWeekWins = 5,
    kExhibitionYearWins = 7,
    kExhibitionYearLosses = 8,
    kExhibitionYearWinPercent = 9,
    kExhibitionWeekWinPercent = 10,
    kExhibitionYearDnf = 11,
    kExhibitionWeekDnf = 12,
    kTournamentYearWins4 = 13,
    kTournamentWeekWins4 = 14,
    kTournamentYearWins8 = 15,
    kTournamentWeekWins8 = 16,
    kTournamentYearLosses = 17,
    kTournamentWeekLosses = 18,
    kTournamentYearWinPercent = 19,
    kTournamentWeekWinPercent = 20,
    kTournamentYearDnf = 21,
    kTournamentWeekDnf = 22,
};

/** A column of the table. */
struct Column {
    const char* m_heading;
    int m_view;             // its place in the read of all columns; the service has a column more than the table
};
const Column kExhibitionTable[kExhibitionColumns] = {
    {"stxt_lb_TrueSkill_Short", 0},
    {"COLUMN_TOTAL_WINS", 1},
    {"COLUMN_TOTAL_LOSSES", 2},
    {"COLUMN_DNF", 4},
};
const Column kTournamentTable[kTournamentColumns] = {
    {"stxt_lb_TrueSkill_Short", 0},
    {"COLUMN_TOTAL_4P_WINS", 1},
    {"COLUMN_TOTAL_8P_WINS", 2},
    {"COLUMN_TOTAL_LOSSES", 3},
    {"COLUMN_DNF", 5},
};

/** Long names of the columns. */
const char* const kTournamentColumnNames[kTournamentColumns] = {
    "stxt_lb_Trn_TrueSkill", "stxt_lb_Trn_4P_Wins_Long", "stxt_lb_Trn_8P_Wins_Long",
    "stxt_lb_Trn_Losses_Long", "stxt_lb_Trn_DNF",
};  // @ 0x825C46C8
const char* const kExhibitionColumnNames[kExhibitionColumns] = {
    "stxt_lb_TrueSkill", "stxt_lb_TotalWins_Long", "stxt_lb_TotalLosses_Long", "stxt_lb_DNF",
};  // @ 0x825C46F0

/** The gamer who controls the menus, null without a controller. */
const pongLiveManager::Gamer* GetMenuGamer() {
    const auto controller = static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex);
    return controller < 4 ? &g_pLiveManager->m_gamers[controller] : nullptr;
}

int ReadNumber(swfCONTEXT* movie, const char* name) {
    swfVALUE* const variable = movie->FindVariable(name);
    return variable != nullptr ? variable->ToInt() : 0;
}

void ReadCommand(swfCONTEXT* movie, const char* name, int32_t& command) {
    if (swfVALUE* const variable = movie->FindVariable(name)) {
        command = variable->ToInt();
    }
}

bool HasEntry(const rlStatsView& view, int rowIndex) {
    return rowIndex < view.GetRowCount() && view.IsRowSet(rowIndex);
}

}  // namespace

// ── boards ──────────────────────────────────────────────────────────────────

struct hudLeaderboard::Description {
    bool IsExhibition() const { return m_group == EXHIBITION_WEEK || m_group == EXHIBITION_YEAR; }
    int GetColumnCount() const { return IsExhibition() ? kExhibitionColumns : kTournamentColumns; }
    const Column* GetColumns() const { return IsExhibition() ? kExhibitionTable : kTournamentTable; }

    Group m_group;
    int m_column;                           // the players are sorted by it
    const char* m_title;
    Query<1> hudLeaderboard::* m_query;     // the leaderboard of this column
    const char* m_readMessage;              // null for BOARD_NONE
};

const hudLeaderboard::Description hudLeaderboard::s_boards[BOARD_COUNT] = {
    {EXHIBITION_WEEK, 0, "stxt_lb_TrueSkill_Wk", &hudLeaderboard::m_exhibitionSkill,
     "hudLeaderboard - 1st Read - EXH TRUESKILL - found: %d"},
    {EXHIBITION_YEAR, 0, "stxt_lb_TrueSkill_Yr", &hudLeaderboard::m_exhibitionSkill,
     "hudLeaderboard - 1st Read - EXH TRUESKILL - found: %d"},
    {TOURNAMENT_WEEK, 0, "stxt_lb_TrueSkill_Trn_Wk", &hudLeaderboard::m_tournamentSkill,
     "hudLeaderboard - 1st Read - TRN TRUESKILL - found: %d"},
    {TOURNAMENT_YEAR, 0, "stxt_lb_TrueSkill_Trn_Yr", &hudLeaderboard::m_tournamentSkill,
     "hudLeaderboard - 1st Read - TRN TRUESKILL - found: %d"},
    {GROUP_COUNT, 0, "", nullptr, nullptr},
    {EXHIBITION_WEEK, 1, "LEADERBOARD_LB_EXH_TOTAL_WIN", &hudLeaderboard::m_exhibitionWeekWins,
     "hudLeaderboard - 1st Read - EXH WEEK WIN - found: %d"},
    {EXHIBITION_YEAR, 1, "LEADERBOARD_LB_EXH_TOTAL_WIN_X", &hudLeaderboard::m_exhibitionYearWins,
     "hudLeaderboard - 1st Read - EXH YEAR WIN - found: %d"},
    {TOURNAMENT_WEEK, 1, "LEADERBOARD_LB_TRN_TOTAL_4P_WIN", &hudLeaderboard::m_tournamentWeekWins4,
     "hudLeaderboard - 1st Read - TRN WEEK 4P - found: %d"},
    {TOURNAMENT_YEAR, 1, "LEADERBOARD_LB_TRN_TOTAL_4P_WIN_X", &hudLeaderboard::m_tournamentYearWins4,
     "hudLeaderboard - 1st Read - TRN YEAR 4P - found: %d"},
    {TOURNAMENT_WEEK, 2, "LEADERBOARD_LB_TRN_TOTAL_8P_WIN", &hudLeaderboard::m_tournamentWeekWins8,
     "hudLeaderboard - 1st Read - TRN WEEK 8P - found: %d"},
    {TOURNAMENT_YEAR, 2, "LEADERBOARD_LB_TRN_TOTAL_8P_WIN_X", &hudLeaderboard::m_tournamentYearWins8,
     "hudLeaderboard - 1st Read - TRN YEAR 8P - found: %d"},
    {EXHIBITION_WEEK, 2, "LEADERBOARD_LB_EXH_TOTAL_LOSS", &hudLeaderboard::m_exhibitionWeekLosses,
     "hudLeaderboard - 1st Read - EXH WEEK LOSS - found: %d"},
    {EXHIBITION_YEAR, 2, "LEADERBOARD_LB_EXH_TOTAL_LOSS_X", &hudLeaderboard::m_exhibitionYearLosses,
     "hudLeaderboard - 1st Read - EXH YEAR LOSS - found: %d"},
    {TOURNAMENT_WEEK, 3, "LEADERBOARD_LB_TRN_TOTAL_LOSS", &hudLeaderboard::m_tournamentWeekLosses,
     "hudLeaderboard - 1st Read - TRN WEEK LOSS - found: %d"},
    {TOURNAMENT_YEAR, 3, "LEADERBOARD_LB_TRN_TOTAL_LOSS_X", &hudLeaderboard::m_tournamentYearLosses,
     "hudLeaderboard - 1st Read - TRN YEAR LOSS - found: %d"},
    {EXHIBITION_WEEK, 3, "LEADERBOARD_LB_EXH_DNF", &hudLeaderboard::m_exhibitionWeekDnf,
     "hudLeaderboard - 1st Read - EXH WEEK DNF - found: %d"},
    {EXHIBITION_YEAR, 3, "LEADERBOARD_LB_EXH_DNF_X", &hudLeaderboard::m_exhibitionYearDnf,
     "hudLeaderboard - 1st Read - EXH YEAR DNF - found: %d"},
    {TOURNAMENT_WEEK, 4, "LEADERBOARD_LB_TRN_DNF", &hudLeaderboard::m_tournamentWeekDnf,
     "hudLeaderboard - 1st Read - TRN WEEK DNF - found: %d"},
    {TOURNAMENT_YEAR, 4, "LEADERBOARD_LB_TRN_DNF_X", &hudLeaderboard::m_tournamentYearDnf,
     "hudLeaderboard - 1st Read - TRN YEAR DNF - found: %d"},
};

const hudLeaderboard::Description* hudLeaderboard::FindBoard() const {
    if (m_board < 0 || m_board >= BOARD_COUNT || m_board == BOARD_NONE) {
        return nullptr;
    }
    return &s_boards[m_board];
}

struct hudLeaderboard::GroupQuery {
    rlStatsView* const* m_ppViews;
    int m_count;
    uint8_t* m_pBuffer;
    int32_t m_bufferSize;
};

hudLeaderboard::GroupQuery hudLeaderboard::GetGroupQuery(Group group) {
    const auto describe = [](auto& query) {
        return GroupQuery{query.m_pViews, static_cast<int>(std::size(query.m_pViews)), query.m_pBuffer,
                          query.m_bufferSize};
    };
    switch (group) {
        case EXHIBITION_WEEK: return describe(m_exhibitionWeek);
        case EXHIBITION_YEAR: return describe(m_exhibitionYear);
        case TOURNAMENT_WEEK: return describe(m_tournamentWeek);
        default:              return describe(m_tournamentYear);
    }
}

// ── screen ──────────────────────────────────────────────────────────────────

/** hudLeaderboard::hudLeaderboard @ 0x82329E90 | size: 0x978 */
hudLeaderboard::hudLeaderboard() {
    m_bFindUser = false;
    m_board = BOARD_EXHIBITION_SKILL_YEAR;
    m_firstRank = 0;
    m_selection = 0;
    m_rowCount = 0;
    m_firstColumn = 0;
    m_columnCount = 0;
    m_filter = FILTER_WORLD;

    SetMovie("leaderboard", 2000, 1000, 2000, 1000, 0x1400);
    m_sortKey = 1.0f;

    m_screenTitle[0] = '\0';
    m_viewGamerCard[0] = '\0';
    m_back[0] = '\0';
    m_previousPage[0] = '\0';
    m_nextPage[0] = '\0';
    m_changeFilter[0] = '\0';
    m_sortSelected[0] = '\0';
    m_reservedText[0] = '\0';
    m_notAvailable[0] = '\0';
    m_noData[0] = '\0';
    for (char* const name : m_filterNames) {
        name[0] = '\0';
    }
    ClearRows(false);

    PARAM_debugboards.Get(g_leaderboardDebugLevel);
    rage_DebugLog("hudLeaderboard: Debug Level %d", g_leaderboardDebugLevel);
}

/** hudLeaderboard::~hudLeaderboard @ 0x8232A858, deleting destructor @ 0x8232A808 | size: 0x278 */
hudLeaderboard::~hudLeaderboard() {
    const auto freeBuffer = [](auto& query) {
        delete[] query.m_pBuffer;
        query.m_pBuffer = nullptr;
    };
    freeBuffer(m_exhibitionSkill);
    freeBuffer(m_exhibitionYearWins);
    freeBuffer(m_exhibitionYearLosses);
    freeBuffer(m_exhibitionYearWinPercent);
    freeBuffer(m_exhibitionYearDnf);
    freeBuffer(m_exhibitionYear);
    freeBuffer(m_exhibitionWeekWins);
    freeBuffer(m_exhibitionWeekLosses);
    freeBuffer(m_exhibitionWeekWinPercent);
    freeBuffer(m_exhibitionWeekDnf);
    freeBuffer(m_exhibitionWeek);
    freeBuffer(m_tournamentSkill);
    freeBuffer(m_tournamentYearWins4);
    freeBuffer(m_tournamentYearWins8);
    freeBuffer(m_tournamentYearLosses);
    freeBuffer(m_tournamentYearWinPercent);
    freeBuffer(m_tournamentYearDnf);
    freeBuffer(m_tournamentYear);
    freeBuffer(m_tournamentWeekWins4);
    freeBuffer(m_tournamentWeekWins8);
    freeBuffer(m_tournamentWeekLosses);
    freeBuffer(m_tournamentWeekWinPercent);
    freeBuffer(m_tournamentWeekDnf);
    freeBuffer(m_tournamentWeek);
    delete m_pMovieInfo;
}

/** hudLeaderboard::CreateQueries @ 0x8232AAD0 | size: 0xFA8 */
void hudLeaderboard::CreateQueries() {
    m_columnCount = 6;      // SetNumColumns replaces it
    m_onStatsRead.Bind<hudLeaderboard, &hudLeaderboard::OnStatsRead>(this);    // @ 0x82336FF8
    m_reader.m_notifier.Add(&m_onStatsRead);

    const auto setView = [](rlStatsView& view, int32_t leaderboard) {
        const bool isSkill = leaderboard == kExhibitionSkill || leaderboard == kTournamentSkill;
        view.m_leaderboard = leaderboard;
        view.AddColumn(isSkill ? live::kColumnSkill : live::kColumnRating);
    };
    const auto allocateBuffer = [](auto& query) {
        uint32_t size = 0;
        for (const rlStatsView* const view : query.m_pViews) {
            size += view->GetBufferSize();
        }
        query.m_bufferSize = static_cast<int32_t>(size);
        query.m_pBuffer = new uint8_t[size];
    };
    const auto create = [&](Query<1>& query, int32_t leaderboard) {
        setView(query.m_views[0], leaderboard);
        query.m_pViews[0] = &query.m_views[0];
        allocateBuffer(query);
    };
    // A group whose skill is in another one starts with the view of that one.
    const auto createGroup = [&](auto& query, rlStatsView* skill, const auto& leaderboards) {
        rlStatsView** pointer = query.m_pViews;
        if (skill != nullptr) {
            *pointer++ = skill;
        }
        for (size_t i = 0; i < std::size(leaderboards); ++i) {
            setView(query.m_views[i], leaderboards[i]);
            *pointer++ = &query.m_views[i];
        }
        allocateBuffer(query);
    };

    create(m_exhibitionSkill, kExhibitionSkill);
    create(m_exhibitionYearWins, kExhibitionYearWins);
    create(m_exhibitionYearLosses, kExhibitionYearLosses);
    create(m_exhibitionYearWinPercent, kExhibitionYearWinPercent);
    create(m_exhibitionYearDnf, kExhibitionYearDnf);
    create(m_exhibitionWeekWins, kExhibitionWeekWins);
    create(m_exhibitionWeekLosses, kExhibitionWeekLosses);
    create(m_exhibitionWeekWinPercent, kExhibitionWeekWinPercent);
    create(m_exhibitionWeekDnf, kExhibitionWeekDnf);
    const int32_t exhibitionYear[] = {kExhibitionSkill, kExhibitionYearWins, kExhibitionYearLosses,
                                      kExhibitionYearWinPercent, kExhibitionYearDnf};
    createGroup(m_exhibitionYear, nullptr, exhibitionYear);
    const int32_t exhibitionWeek[] = {kExhibitionWeekWins, kExhibitionWeekLosses, kExhibitionWeekWinPercent,
                                      kExhibitionWeekDnf};
    createGroup(m_exhibitionWeek, &m_exhibitionYear.m_views[0], exhibitionWeek);

    create(m_tournamentSkill, kTournamentSkill);
    create(m_tournamentYearWins4, kTournamentYearWins4);
    create(m_tournamentYearWins8, kTournamentYearWins8);
    create(m_tournamentYearLosses, kTournamentYearLosses);
    create(m_tournamentYearWinPercent, kTournamentYearWinPercent);
    create(m_tournamentYearDnf, kTournamentYearDnf);
    create(m_tournamentWeekWins4, kTournamentWeekWins4);
    create(m_tournamentWeekWins8, kTournamentWeekWins8);
    create(m_tournamentWeekLosses, kTournamentWeekLosses);
    create(m_tournamentWeekWinPercent, kTournamentWeekWinPercent);
    create(m_tournamentWeekDnf, kTournamentWeekDnf);
    const int32_t tournamentYear[] = {kTournamentSkill, kTournamentYearWins4, kTournamentYearWins8,
                                      kTournamentYearLosses, kTournamentYearWinPercent, kTournamentYearDnf};
    createGroup(m_tournamentYear, nullptr, tournamentYear);
    const int32_t tournamentWeek[] = {kTournamentWeekWins4, kTournamentWeekWins8, kTournamentWeekLosses,
                                      kTournamentWeekWinPercent, kTournamentWeekDnf};
    createGroup(m_tournamentWeek, &m_tournamentYear.m_views[0], tournamentWeek);

    ClearRows(false);
}

/** hudLeaderboard::OnEnter @ 0x8232BA78 | size: 0x1D8 */
void hudLeaderboard::OnEnter() {
    Advance(g_timeManager.m_realFrameTime);
    ClearRows(false);
    {
        FlashLock lock(this);
        swfCONTEXT* const movie = GetFlashContext();
        movie->SetInt("iDone", 0);
        movie->SetInt("aspect", GetMovieAspect());
        movie->SetInt("ACTIVE_CONTROLLER", g_pInputDataMgr->m_activeIndex);
        movie->SetInt("reset", 1);
        movie->SetInt("filtered_column", ReadNumber(movie, "currentColumn"));

        m_bFindUser = false;
        m_firstColumn = 0;
        SetNumColumns();
        SetTitle();
        SetHeadings();
        m_selection = 0;
        movie->SetInt("currentSelection", 0);
    }

    m_reader.Reset();
    m_selection = 1;
    RequestPage(0);
    EnableControllers();
}

/** hudLeaderboard::Update @ 0x8232BC50 | size: 0x128 */
void hudLeaderboard::Update() {
    m_reader.Update();
    Advance(g_timeManager.m_realFrameTime);

    FlashLock lock(this);
    swfCONTEXT* const movie = GetFlashContext();
    for (const rage::ioPad& gamepad : g_ioPads) {
        if (!gamepad.m_bConnected) {
            continue;
        }
        if ((gamepad.m_buttons & rage::ioPad::LEFT_TRIGGER) != 0) {
            ShowPreviousPage();
        } else if ((gamepad.m_buttons & rage::ioPad::RIGHT_TRIGGER) != 0) {
            ShowNextPage();
        }
    }
    HandleCommand(movie);
    movie->SetInt("noData", g_leaderboardHasData ? 0 : 1);
}

/** hudLeaderboard::ReadCommands @ 0x8232E7A0 | size: 0x178 */
void hudLeaderboard::ReadCommands(swfCONTEXT* movie) {
    ReadCommand(movie, "FC_IDLE", m_idleCommand);
    ReadCommand(movie, "FC_NEXT_GAMERTAG", m_nextGamerCommand);
    ReadCommand(movie, "FC_PREV_GAMERTAG", m_previousGamerCommand);
    ReadCommand(movie, "FC_SHOW_GAMERTAG", m_showGamerCommand);
    ReadCommand(movie, "FC_NEXT_BOARD", m_nextBoardCommand);
    ReadCommand(movie, "FC_PREV_BOARD", m_previousBoardCommand);
    ReadCommand(movie, "FC_TOP_GAMERTAG", m_topGamerCommand);
    ReadCommand(movie, "FC_USERS_GAMERTAG", m_userCommand);
    ReadCommand(movie, "FC_CHANGE_FILTER", m_changeFilterCommand);
    ReadCommand(movie, "FC_SORT_SELECTEDCOLUMN", m_sortCommand);
}

/** hudLeaderboard::LoadTexts @ 0x8232E918 | size: 0x3D8 */
void hudLeaderboard::LoadTexts(swfCONTEXT* movie) {
    SetLocalizedText(movie, "t_leaderboards", "stxt_t_leaderboards", m_screenTitle);
    SetLocalizedText(movie, "t_view_gamecard", "stxt_t_view_gamecard", m_viewGamerCard);
    SetLocalizedText(movie, "t_back", "stxt_t_back", m_back);
    SetLocalizedText(movie, "t_previous_page", "stxt_lb_previous_page", m_previousPage);
    SetLocalizedText(movie, "t_next_page", "stxt_lb_next_page", m_nextPage);
    SetLocalizedText(movie, "t_change_flter", "stxt_lb_change_filter", m_changeFilter);
    SetLocalizedText(movie, "t_sort_category", "stxt_lb_sort_selected", m_sortSelected);
    CopyLocalizedText("stxt_lb_not_available", m_notAvailable, sizeof(m_notAvailable));
    SetLocalizedText(movie, "t_no_data", "stxt_lb_no_stats_in_view", m_noData);

    const swfVALUE* const titles = movie->FindVariable("dataTitleLong");
    for (int i = 0; i < kExhibitionColumns; ++i) {
        CopyLocalizedText(kExhibitionColumnNames[i], m_exhibitionColumns[i], sizeof(m_exhibitionColumns[i]));
        SetElement(*titles, i, swfVALUE(m_exhibitionColumns[i]));
    }
    for (int i = 0; i < kTournamentColumns; ++i) {
        CopyLocalizedText(kTournamentColumnNames[i], m_tournamentColumns[i], sizeof(m_tournamentColumns[i]));
    }
    CopyLocalizedText("stxt_lb_filter_world", m_filterNames[FILTER_WORLD], sizeof(m_filterNames[0]));
    CopyLocalizedText("stxt_lb_filter_friends", m_filterNames[FILTER_FRIENDS], sizeof(m_filterNames[0]));
    CopyLocalizedText("stxt_lb_filter_you", m_filterNames[FILTER_YOU], sizeof(m_filterNames[0]));
    movie->SetString("t_current_filter", m_filterNames[m_filter]);
    movie->SetString("leaderboardTitle", m_title);

    constexpr int kRowCount = kPageRows + 1;
    for (int i = 0; i < kRowCount; ++i) {
        movie->SetArrayElement("dataRank", i, swfVALUE(m_rows[i].m_rank));
    }
    for (int column = 0; column <= Row::kMaxValues; ++column) {
        char name[0x40];
        std::snprintf(name, sizeof(name), "data%d", column);
        for (int i = 0; i < kRowCount; ++i) {
            Row& row = m_rows[i];
            movie->SetArrayElement(name, i, swfVALUE(column == 0 ? row.m_gamertag : row.m_values[column - 1]));
        }
    }
}

// ── commands of the movie ───────────────────────────────────────────────────

/** hudLeaderboard::HandleCommand @ 0x8232BD78 | size: 0x1F0 */
void hudLeaderboard::HandleCommand(swfCONTEXT* movie) {
    if (m_reader.IsPending()) {
        return;
    }
    int32_t command = m_idleCommand;
    movie->ReadInt("GLOBAL_COMMAND", &command);
    if (command == m_idleCommand) {
        return;
    }

    if (command == m_showGamerCommand) {
        ShowGamerCard();
    } else if (command == m_nextGamerCommand) {
        const int32_t selection = m_selection++;
        if (m_selection <= m_rowCount) {
            movie->SetInt("currentSelection", m_selection);
        } else {
            m_selection = selection;
            ShowNextPage();
        }
    } else if (command == m_previousGamerCommand) {
        const int32_t selection = m_selection--;
        if (m_selection > 0) {
            movie->SetInt("currentSelection", m_selection);
        } else {
            m_selection = selection;
            if (m_firstRank != 1) {
                ShowPreviousPage();
            }
        }
    } else if (command == m_nextBoardCommand) {
        ShowNextBoard(movie);
    } else if (command == m_previousBoardCommand) {
        ShowPreviousBoard(movie);
    } else if (command == m_topGamerCommand) {
        RequestPage(0);
    } else if (command == m_changeFilterCommand) {
        ChangeFilter(movie);
    } else if (command == m_sortCommand) {
        SortBySelectedColumn(movie);
    }
    movie->SetInt("GLOBAL_COMMAND", m_idleCommand);
}

/** hudLeaderboard::ChangeFilter @ 0x8232BF68 | size: 0xE0 */
void hudLeaderboard::ChangeFilter(swfCONTEXT* movie) {
    ++m_filter;
    m_filter = WrapInclusive(m_filter, 0, FILTER_COUNT - 1);
    movie->SetString("t_current_filter", m_filterNames[m_filter]);
    if (m_filter == FILTER_YOU) {
        g_findLeaderboardUser = true;
    } else {
        m_selection = 1;
    }
    RequestPage(0);
    g_otherColumnsRequested = false;
}

bool hudLeaderboard::SelectBoard(Group group, int column) {
    for (int i = 0; i < BOARD_COUNT; ++i) {
        if (s_boards[i].m_group == group && s_boards[i].m_column == column) {
            const bool isOther = i != m_board;
            m_board = i;
            return isOther;
        }
    }
    return false;
}

/** hudLeaderboard::SortBySelectedColumn @ 0x8232C048 | size: 0x328 */
void hudLeaderboard::SortBySelectedColumn(swfCONTEXT* movie) {
    const int column = ReadNumber(movie, "currentColumn");
    movie->SetInt("filtered_column", column);
    const Description* const board = FindBoard();
    if (board == nullptr || !SelectBoard(board->m_group, column)) {
        return;
    }
    g_otherColumnsRequested = false;
    if (m_filter == FILTER_YOU) {
        g_findLeaderboardUser = true;
    }
    RefreshBoard(movie);
}

/** hudLeaderboard::ShowGamerCard @ 0x82335B08 | size: 0x264 */
void hudLeaderboard::ShowGamerCard() {
    const Description* const board = FindBoard();
    if (m_selection <= 0 || board == nullptr) {
        return;
    }
    netGamerId gamer;
    if ((this->*board->m_query).m_views[0].ReadGamer(m_selection - 1, &gamer)) {
        XShowGamerCardUI(static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex), gamer.m_id);
    }
}

/** Goes to the board of the next or previous group with the same column, or a similar one. */
inline void hudLeaderboard::MoveBoard(swfCONTEXT* movie, int direction) {
    int column = ReadNumber(movie, "filtered_column");
    if (const Description* const board = FindBoard()) {
        const auto group = static_cast<Group>((board->m_group + direction + GROUP_COUNT) % GROUP_COUNT);
        column = board->m_column;
        const bool toExhibition = group == EXHIBITION_WEEK || group == EXHIBITION_YEAR;
        // The tournaments have two columns for the matches won.
        if (board->IsExhibition() && !toExhibition && column > 1) {
            ++column;
        } else if (!board->IsExhibition() && toExhibition && column > 1) {
            --column;
        }
        SelectBoard(group, column);
    }
    g_otherColumnsRequested = false;
    movie->SetInt("filtered_column", column);
    if (m_filter == FILTER_YOU) {
        g_findLeaderboardUser = true;
    }
    RefreshBoard(movie);
}

/** hudLeaderboard::ShowNextBoard @ 0x82335D70 | size: 0x230 */
void hudLeaderboard::ShowNextBoard(swfCONTEXT* movie) {
    MoveBoard(movie, 1);
}

/** hudLeaderboard::ShowPreviousBoard @ 0x82335FA0 | size: 0x234 */
void hudLeaderboard::ShowPreviousBoard(swfCONTEXT* movie) {
    MoveBoard(movie, -1);
}

/** hudLeaderboard::RefreshBoard @ 0x823361D8 | size: 0x74 */
void hudLeaderboard::RefreshBoard(swfCONTEXT* movie) {
    ClearRows(false);
    m_firstColumn = 0;
    SetNumColumns();
    SetTitle();
    SetHeadings();
    ShowColumnTitles(movie);
    m_selection = 1;
    RequestPage(0);
}

/** hudLeaderboard::ShowNextPage @ 0x82336250 | size: 0x600 */
void hudLeaderboard::ShowNextPage() {
    if (m_reader.IsPending() || m_filter == FILTER_FRIENDS) {
        return;
    }
    const int rankOffset = m_firstRank - 1 + kPageRows;
    if (const Description* const board = FindBoard()) {
        const rlStatsView& view = (this->*board->m_query).m_views[0];
        if (rankOffset > view.GetTotalRowCount() || view.GetRowCount() < kPageRows) {
            return;
        }
    }
    RequestPage(rankOffset);
    m_selection = 1;
    g_otherColumnsRequested = false;
}

/** hudLeaderboard::ShowPreviousPage @ 0x82336850 | size: 0x70 */
void hudLeaderboard::ShowPreviousPage() {
    if (m_reader.IsPending() || m_filter == FILTER_FRIENDS || m_firstRank == 1) {
        return;
    }
    m_firstRank = std::max(m_firstRank - 1 - kPageRows, 0);
    m_selection = 1;
    RequestPage(m_firstRank);
    g_otherColumnsRequested = false;
}

// ── texts of the board ──────────────────────────────────────────────────────

/** hudLeaderboard::ClearRows @ 0x8232EDE8 | size: 0x60 */
void hudLeaderboard::ClearRows(bool keepHeadings) {
    if (!keepHeadings) {
        m_title[0] = '\0';
    }
    for (int i = keepHeadings ? 1 : 0; i < kPageRows + 1; ++i) {
        m_rows[i].m_rank[0] = '\0';
        m_rows[i].m_gamertag[0] = '\0';
        for (char* const value : m_rows[i].m_values) {
            value[0] = '\0';
        }
    }
}

/** hudLeaderboard::ShowColumnTitles @ 0x8232ECF0 | size: 0xF8 */
void hudLeaderboard::ShowColumnTitles(swfCONTEXT* movie) {
    const swfVALUE* const titles = movie->FindVariable("dataTitleLong");
    const Description* const board = FindBoard();
    if (board != nullptr && board->IsExhibition()) {
        for (int i = 0; i < kExhibitionColumns; ++i) {
            SetElement(*titles, i, swfVALUE(m_exhibitionColumns[i]));
        }
    } else {
        for (int i = 0; i < kTournamentColumns; ++i) {
            SetElement(*titles, i, swfVALUE(m_tournamentColumns[i]));
        }
    }
}

/** hudLeaderboard::SetNumColumns @ 0x8232EE48 | size: 0x158 */
void hudLeaderboard::SetNumColumns() {
    swfCONTEXT* const movie = GetFlashContext();
    const Description* const board = FindBoard();
    int maxColumn = 0;      // with that of the gamertags
    if (board != nullptr) {
        maxColumn = board->GetColumnCount() + 1;
    } else {
        rage_DebugLog("hudLeaderboard::SetNumColumns() - unknown leaderboard");
    }
    m_columnCount = board != nullptr && board->IsExhibition() ? kExhibitionColumns : kTournamentColumns;
    movie->SetInt("maxColumn", std::min(m_columnCount, maxColumn));
}

/** hudLeaderboard::SetTitle @ 0x8232EFA0 | size: 0x160 */
void hudLeaderboard::SetTitle() {
    const Description* const board = FindBoard();
    CopyLocalizedText(board != nullptr ? board->m_title : "", m_title, sizeof(m_title));
}

/** hudLeaderboard::SetHeadings @ 0x8232F100 | size: 0x900 */
void hudLeaderboard::SetHeadings() {
    Row& headings = m_rows[0];
    char format[Row::kTextSize];    // can have a "%s" for the "#"
    CopyLocalizedText("Rank", format, sizeof(format));
    std::snprintf(headings.m_rank, sizeof(headings.m_rank), format, "#");
    CopyLocalizedText("Gamertag", headings.m_gamertag, sizeof(headings.m_gamertag));

    const Description* const board = FindBoard();
    if (board == nullptr) {
        return;
    }
    for (int i = m_firstColumn; i < m_columnCount && i < board->GetColumnCount(); ++i) {
        CopyLocalizedText(board->GetColumns()[m_firstColumn + i].m_heading, headings.m_values[i],
                          sizeof(headings.m_values[i]));
    }
}

// ── reads ───────────────────────────────────────────────────────────────────

/** hudLeaderboard::StartRead @ 0x8232FA00 | size: 0x208 */
void hudLeaderboard::StartRead(int rankOffset, rlStatsView* const* views, uint8_t* buffer, int32_t bufferSize) {
    const pongLiveManager::Gamer* const user = GetMenuGamer();
    if (m_filter == FILTER_WORLD || user == nullptr || (m_filter == FILTER_YOU && !g_findLeaderboardUser)) {
        m_reader.ReadFromRank(rankOffset, views, 1, buffer, bufferSize);
    } else if (m_filter == FILTER_YOU) {
        m_reader.ReadAroundGamer(user->GetId(), views, 1, buffer, bufferSize);
        g_findLeaderboardUser = false;
    } else if (m_filter == FILTER_FRIENDS) {
        netGamerId gamers[kPageRows];
        int count = 0;
        for (int i = 0; i < user->m_friendCount; ++i) {
            rage::GetFriendId(user->m_friends[i], &gamers[count]);
            ++count;
            // Meant to leave out a friend who is in the list twice, but it looks at the place after the new one.
            for (int k = 0; k < count - 1; ++k) {
                if (gamers[k].m_id == gamers[count].m_id) {
                    gamers[count].m_name[0] = '\0';
                    gamers[count].m_id = 0;
                    --count;
                }
            }
        }
        g_hasNoFriends = count == 0;
        gamers[count] = user->GetId();
        m_reader.ReadGamers(gamers, count + 1, views, 1, buffer, static_cast<uint32_t>(bufferSize));
    }
}

/** hudLeaderboard::RequestPage @ 0x8232FC08 | size: 0x198 */
void hudLeaderboard::RequestPage(int rankOffset) {
    m_bFindUser = rankOffset < 0 || m_filter == FILTER_YOU;
    if (const Description* const board = FindBoard()) {
        const Query<1>& query = this->*board->m_query;
        StartRead(rankOffset, query.m_pViews, query.m_pBuffer, query.m_bufferSize);
    }
}

/** hudLeaderboard::OnStatsRead @ 0x8232C370 | size: 0x2430 */
void hudLeaderboard::OnStatsRead(rlStatsReader* reader, rlStatsReader::NotifyCode code, void* /*argument*/) {
    if (code != rlStatsReader::kStatusChanged || reader->GetStatus() != rlStatsReader::kSucceeded) {
        return;
    }
    ClearRows(true);
    if (const Description* const board = FindBoard()) {
        if (g_otherColumnsRequested) {
            ShowRows();
        } else {
            ReadOtherColumns(*board);
        }
    }

    FlashLock lock(this);
    GetFlashContext()->SetInt("currentSelection", m_selection);
}

void hudLeaderboard::ReadOtherColumns(const Description& board) {
    const rlStatsView& view = (this->*board.m_query).m_views[0];
    m_rowCount = view.GetRowCount();
    if (m_selection > m_rowCount) {
        m_selection = m_rowCount;
    }
    g_leaderboardHasData = m_rowCount > 0;
    rage_DebugLog(board.m_readMessage, view.GetRowCount());
    if (m_filter == FILTER_FRIENDS && g_hasNoFriends) {
        g_leaderboardHasData = view.IsRowSet(0);
    }
    if (!g_leaderboardHasData) {
        return;
    }

    const int firstRank = view.GetRank(0);
    if (m_rowCount > 0) {
        m_firstRank = m_filter == FILTER_FRIENDS ? 1 : firstRank;
    } else {
        m_firstColumn = 0;
        m_selection = 0;
        m_firstRank = 0;
    }

    netGamerId gamers[kPageRows];
    int count = 0;
    for (int i = 0; i < m_rowCount && i < kPageRows; ++i) {
        if (view.ReadGamer(i, &gamers[count])) {
            ++count;
        }
    }
    const GroupQuery query = GetGroupQuery(board.m_group);
    m_reader.ReadGamers(gamers, count, query.m_ppViews, query.m_count, query.m_pBuffer,
                        static_cast<uint32_t>(query.m_bufferSize));
    g_otherColumnsRequested = true;
}

// ── table ───────────────────────────────────────────────────────────────────

struct hudLeaderboard::RankedRow {
    int32_t m_row;                      // +0x00
    uint32_t m_rank;                    // +0x04

    RankedRow() : m_row(0), m_rank(0xFFFFFFFF) {}       // @ 0x82329E50
    /** @ 0x82329E68 */
    static int Compare(const void* left, const void* right);
};

/** hudLeaderboard::RankedRow::Compare @ 0x82329E68 | size: 0x28 */
int hudLeaderboard::RankedRow::Compare(const void* left, const void* right) {
    const uint32_t leftRank = static_cast<const RankedRow*>(left)->m_rank;
    const uint32_t rightRank = static_cast<const RankedRow*>(right)->m_rank;
    if (leftRank == rightRank) {
        return 0;
    }
    return leftRank < rightRank ? -1 : 1;
}

/** hudLeaderboard::SortRows @ 0x8232FDA0 | size: 0x130 */
void hudLeaderboard::SortRows(RankedRow (&rows)[kPageRows], const rlStatsView& view) const {
    for (int i = 0; i < m_rowCount && i < kPageRows; ++i) {
        if (view.IsRowSet(i)) {
            rows[i].m_rank = static_cast<uint32_t>(view.GetRank(i));
        }
        rows[i].m_row = i;
    }
    qsort(rows, kPageRows, sizeof(rows[0]), RankedRow::Compare);
}

/** hudLeaderboard::HasAnyEntry @ 0x8232FED0 | size: 0x1E0 */
bool hudLeaderboard::HasAnyEntry(const rlStatsView* skill, const rlStatsView* view1, const rlStatsView* view2,
                                 const rlStatsView* view3, const rlStatsView* view4, const rlStatsView* view5,
                                 int rowIndex) const {
    for (const rlStatsView* const view : {skill, view1, view2, view3, view4, view5}) {
        if (view != nullptr && HasEntry(*view, rowIndex)) {
            return true;
        }
    }
    return false;
}

namespace {

/** Memory for what a player has in the leaderboards of the exhibition matches. */
struct ExhibitionValues {
    /** The original starts with the column of the board if that is the wins or the losses. */
    explicit ExhibitionValues(int sortedColumn) {
        if (sortedColumn == 1) {
            live::InitRatingRow4(&m_columns[0]);
        } else if (sortedColumn == 2) {
            live::InitSecondRatingRow4(&m_columns[1]);
        }
        live::InitSkillRow(&m_skill);
        if (sortedColumn != 1) {
            live::InitRatingRow4(&m_columns[0]);
        }
        if (sortedColumn != 2) {
            live::InitSecondRatingRow4(&m_columns[1]);
        }
        live::InitFourthRatingRow4(&m_columns[2]);
    }

    live::SkillRow m_skill;
    live::ExhibitionRow m_columns[kExhibitionColumns - 1];
};

/** The same for the tournaments. */
struct TournamentValues {
    explicit TournamentValues(int /*sortedColumn*/) {
        live::InitSkillRow(&m_skill);
        live::InitRatingRow5(&m_columns[0]);
        live::InitSecondRatingRow5(&m_columns[1]);
        live::InitThirdRatingRow5(&m_columns[2]);
        live::InitFifthRatingRow5(&m_columns[3]);
    }

    live::SkillRow m_skill;
    live::TournamentRow m_columns[kTournamentColumns - 1];
};

template <int Count>
void FormatValue(char (&text)[0x40], const rlStatsView& view, int rowIndex, live::LeaderboardRow<Count>* values,
                 int valueIndex) {
    view.ReadRow(rowIndex, live::AsSchema(values));
    std::snprintf(text, sizeof(text), "%d", static_cast<int>(values->m_values[valueIndex].m_value));
}

}  // namespace

template <class Values> void hudLeaderboard::ShowRowsOf(const Description& board) {
    constexpr int kMaxViews = 6;
    const int columnCount = board.GetColumnCount();
    const Column* const columns = board.GetColumns();
    const rlStatsView& sortedView = (this->*board.m_query).m_views[0];

    const rlStatsView* views[kMaxViews] = {};
    const GroupQuery group = GetGroupQuery(board.m_group);
    for (int i = 0; i < columnCount; ++i) {
        const int view = columns[i].m_view;
        views[view] = i == board.m_column ? &sortedView : group.m_ppViews[view];
    }

    Values values(board.m_column);
    RankedRow order[kPageRows];
    if (m_filter == FILTER_FRIENDS) {
        SortRows(order, sortedView);
    }
    for (int i = 0; i < m_rowCount && i < kPageRows; ++i) {
        const int rowIndex = m_filter == FILTER_FRIENDS ? order[i].m_row : i;
        const bool hasAnyEntry =
            HasAnyEntry(views[0], views[1], views[2], views[3], views[4], views[5], rowIndex);

        char texts[kTournamentColumns][Row::kTextSize];
        for (int k = 0; k < columnCount; ++k) {
            const rlStatsView& view = *views[columns[k].m_view];
            const bool isSet = &view == &sortedView ? view.IsRowSet(rowIndex) : HasEntry(view, rowIndex);
            if (!isSet) {
                // The translated text is used as the format.
                std::snprintf(texts[k], sizeof(texts[k]), hasAnyEntry ? "0" : m_notAvailable);
            } else if (k == 0) {
                FormatValue(texts[k], view, rowIndex, &values.m_skill, 0);
            } else {
                FormatValue(texts[k], view, rowIndex, &values.m_columns[k - 1], columns[k].m_view - 1);
            }
        }

        Row& row = m_rows[i + 1];
        const bool isByRank = m_filter == FILTER_WORLD || m_filter == FILTER_YOU;
        std::snprintf(row.m_rank, sizeof(row.m_rank), "%d", isByRank ? m_firstRank + rowIndex : i + 1);
        std::snprintf(row.m_gamertag, sizeof(row.m_gamertag), "%s", sortedView.GetGamertag(rowIndex));

        netGamerId gamer;
        sortedView.ReadGamer(rowIndex, &gamer);
        const pongLiveManager::Gamer* const user = GetMenuGamer();   // the original reads address 0x70 without one
        if (user != nullptr && gamer.m_id == user->GetId().m_id) {
            m_selection = rowIndex + 1;     // not the line of the table if that is sorted here
        }
        for (int k = 0; k < m_columnCount && k < columnCount; ++k) {
            std::strcpy(row.m_values[k], texts[m_firstColumn + k]);
        }
    }
}

/** hudLeaderboard::ShowRows @ 0x823300B0 | size: 0x5A54 */
void hudLeaderboard::ShowRows() {
    const Description* const board = FindBoard();
    if (board == nullptr) {
        return;
    }
    if (m_board == BOARD_EXHIBITION_SKILL_YEAR) {
        rage_DebugLog("hudLeaderboard - EXH YEAR TRUESKILL - row counts");
        rage_DebugLog("  TrueSkill=%d", m_exhibitionSkill.m_views[0].GetRowCount());
        rage_DebugLog("  Win      =%d", m_exhibitionYear.m_views[1].GetRowCount());
        rage_DebugLog("  Loss     =%d", m_exhibitionYear.m_views[2].GetRowCount());
        rage_DebugLog("  DNF      =%d", m_exhibitionYear.m_views[4].GetRowCount());
    }
    if (board->IsExhibition()) {
        ShowRowsOf<ExhibitionValues>(*board);
    } else {
        ShowRowsOf<TournamentValues>(*board);
    }
}
