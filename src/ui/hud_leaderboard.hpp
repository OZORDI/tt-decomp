/**
 * hud_leaderboard.hpp — the leaderboards of Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "hud.hpp"
#include "rage/network/rl_stats_reader.hpp"

/**
 * hudLeaderboard — vtables @ 0x82064F0C and 0x82064F34, 0x2880 bytes
 *
 * Shows a page of a leaderboard. The players can be sorted by each of the columns, and the service has a
 * leaderboard for every column. So a page takes two reads: the first one gets the players of the page from the
 * leaderboard of the sorted column, the second one gets the other columns of these players.
 */
class hudLeaderboard : public hudFlashBase {
public:
    /** Players in a page. */
    static constexpr int kPageRows = 11;

    enum Filter : int32_t {
        FILTER_WORLD = 0,
        FILTER_FRIENDS = 1,
        FILTER_YOU = 2,         // the page with the player
        FILTER_COUNT
    };

    /**
     * What the players are sorted by, in the exhibition matches or in the tournaments of this week or
     * this year.
     */
    enum Board : int32_t {
        BOARD_EXHIBITION_SKILL_WEEK = 0,
        BOARD_EXHIBITION_SKILL_YEAR = 1,
        BOARD_TOURNAMENT_SKILL_WEEK = 2,
        BOARD_TOURNAMENT_SKILL_YEAR = 3,
        BOARD_NONE = 4,
        BOARD_EXHIBITION_WINS_WEEK = 5,
        BOARD_EXHIBITION_WINS_YEAR = 6,
        BOARD_TOURNAMENT_WINS4_WEEK = 7,        // tournaments of four players
        BOARD_TOURNAMENT_WINS4_YEAR = 8,
        BOARD_TOURNAMENT_WINS8_WEEK = 9,        // tournaments of eight players
        BOARD_TOURNAMENT_WINS8_YEAR = 10,
        BOARD_EXHIBITION_LOSSES_WEEK = 11,
        BOARD_EXHIBITION_LOSSES_YEAR = 12,
        BOARD_TOURNAMENT_LOSSES_WEEK = 13,
        BOARD_TOURNAMENT_LOSSES_YEAR = 14,
        BOARD_EXHIBITION_DNF_WEEK = 15,         // matches that the player did not finish
        BOARD_EXHIBITION_DNF_YEAR = 16,
        BOARD_TOURNAMENT_DNF_WEEK = 17,
        BOARD_TOURNAMENT_DNF_YEAR = 18,
        BOARD_COUNT
    };

    /** Matches that a board counts. They follow each other in this order. */
    enum Group { EXHIBITION_WEEK, EXHIBITION_YEAR, TOURNAMENT_WEEK, TOURNAMENT_YEAR, GROUP_COUNT };

    hudLeaderboard();                   //     @ 0x82329E90
    ~hudLeaderboard() override;         // [0] @ 0x8232A808 (body 0x8232A858)
    void Update() override;             // [2] @ 0x8232BC50
    void OnEnter() override;            // [5] @ 0x8232BA78

    /** Tells the reader which leaderboards there are. @ 0x8232AAD0 */
    void CreateQueries();
    /** Asks the movie for the numbers of its commands. @ 0x8232E7A0 */
    void ReadCommands(rage::swfCONTEXT* movie);
    void LoadTexts(rage::swfCONTEXT* movie);                // @ 0x8232E918

    /** A read of one or more leaderboards, with the memory for the results. */
    template <int Views, int Pointers = Views> struct Query {
        rage::rlConcreteStatsView<kPageRows, 1> m_views[Views];
        rage::rlStatsView* m_pViews[Pointers];              // may start with a view of another query
        uint8_t* m_pBuffer = nullptr;
        int32_t m_bufferSize = -1;
    };

    /** A line of the table. The first one has the names of the columns. */
    struct Row {
        enum { kTextSize = 0x40, kMaxValues = 5 };

        char m_rank[kTextSize];
        char m_gamertag[kTextSize];
        char m_values[kMaxValues][kTextSize];
    };

private:
    struct RankedRow;
    struct Description;
    struct GroupQuery;
    static const Description s_boards[BOARD_COUNT];

    /** Null for BOARD_NONE. */
    const Description* FindBoard() const;
    /** The columns of a group, all in one read. */
    GroupQuery GetGroupQuery(Group group);
    /** Shows the board of the group that is sorted by this column. False if there is no other one. */
    bool SelectBoard(Group group, int column);

    /** @ 0x8232BD78 */
    void HandleCommand(rage::swfCONTEXT* movie);
    void ChangeFilter(rage::swfCONTEXT* movie);             // @ 0x8232BF68
    /** Sorts by the column that is selected in the movie. @ 0x8232C048 */
    void SortBySelectedColumn(rage::swfCONTEXT* movie);
    void ShowGamerCard();                                   // @ 0x82335B08
    void ShowNextBoard(rage::swfCONTEXT* movie);            // @ 0x82335D70
    void ShowPreviousBoard(rage::swfCONTEXT* movie);        // @ 0x82335FA0
    void MoveBoard(rage::swfCONTEXT* movie, int direction);
    /** Shows the headings of a new board and reads its first page. @ 0x823361D8 */
    void RefreshBoard(rage::swfCONTEXT* movie);
    void ShowNextPage();                                    // @ 0x82336250
    void ShowPreviousPage();                                // @ 0x82336850

    /** Clears the table. @ 0x8232EDE8 */
    void ClearRows(bool keepHeadings);
    void ShowColumnTitles(rage::swfCONTEXT* movie);         // @ 0x8232ECF0
    void SetNumColumns();                                   // @ 0x8232EE48 (was SetColumnCount)
    void SetTitle();                                        // @ 0x8232EFA0
    void SetHeadings();                                     // @ 0x8232F100

    /** Reads the page after the first `rankOffset` players. @ 0x8232FC08 */
    void RequestPage(int rankOffset);
    /** Reads the page of the filter from one leaderboard. @ 0x8232FA00 */
    void StartRead(int rankOffset, rage::rlStatsView* const* views, uint8_t* buffer, int32_t bufferSize);
    /** Follows the first read with the second one, and that with the update of the table. @ 0x8232C370 */
    void OnStatsRead(rage::rlStatsReader* reader, rage::rlStatsReader::NotifyCode code, void* argument);
    void ReadOtherColumns(const Description& board);

    /** The rows of the page by rank; those without one come last. @ 0x8232FDA0 */
    void SortRows(RankedRow (&rows)[kPageRows], const rage::rlStatsView& view) const;
    /** True if a player has an entry in one of these leaderboards; they may be null. @ 0x8232FED0 */
    bool HasAnyEntry(const rage::rlStatsView* skill, const rage::rlStatsView* view1, const rage::rlStatsView* view2,
                     const rage::rlStatsView* view3, const rage::rlStatsView* view4, const rage::rlStatsView* view5,
                     int rowIndex) const;
    /** Writes the results of the two reads into the table. @ 0x823300B0 */
    void ShowRows();
    template <class Values> void ShowRowsOf(const Description& board);

    int32_t m_board;                    // +0x060  see Board
    bool m_bFindUser;                   // +0x064  written only
    int32_t m_reservedBeforeRank;       // +0x068  purpose unknown
    int32_t m_firstRank;                // +0x06C  of the page
    int32_t m_selection;                // +0x070  1 is the first player of the page
    int32_t m_rowCount;                 // +0x074  players in the page
    int32_t m_firstColumn;              // +0x078  always 0
    int32_t m_columnCount;              // +0x07C  columns that are shown
    int32_t m_filter;                   // +0x080  see Filter
    rage::rlStatsReader m_reader;       // +0x088
    rage::rlStatsReader::Notifier::NotifyHandler m_onStatsRead;     // +0x6D8

    // One leaderboard, for the sorted column, or several, for the other columns of the same players.
    // The skill has the same leaderboard for the week and the year.
    Query<1> m_exhibitionSkill;         // +0x6F0
    Query<1> m_exhibitionYearWins;      // +0x71C
    Query<1> m_exhibitionYearLosses;    // +0x748
    Query<1> m_exhibitionYearWinPercent;  // +0x774  not used
    Query<1> m_exhibitionYearDnf;       // +0x7A0
    Query<5> m_exhibitionYear;          // +0x7CC
    Query<1> m_exhibitionWeekWins;      // +0x888
    Query<1> m_exhibitionWeekLosses;    // +0x8B4
    Query<1> m_exhibitionWeekWinPercent;  // +0x8E0  not used
    Query<1> m_exhibitionWeekDnf;       // +0x90C
    Query<4, 5> m_exhibitionWeek;       // +0x938
    Query<1> m_tournamentSkill;         // +0x9D4
    Query<1> m_tournamentYearWins4;     // +0xA00
    Query<1> m_tournamentYearWins8;     // +0xA2C
    Query<1> m_tournamentYearLosses;    // +0xA58
    Query<1> m_tournamentYearWinPercent;  // +0xA84  not used
    Query<1> m_tournamentYearDnf;       // +0xAB0
    Query<6> m_tournamentYear;          // +0xADC
    Query<1> m_tournamentWeekWins4;     // +0xBBC
    Query<1> m_tournamentWeekWins8;     // +0xBE8
    Query<1> m_tournamentWeekLosses;    // +0xC14
    Query<1> m_tournamentWeekWinPercent;  // +0xC40  not used
    Query<1> m_tournamentWeekDnf;       // +0xC6C
    Query<5, 6> m_tournamentWeek;       // +0xC98

    // Commands of the movie, 0 before it has told their numbers
    int32_t m_idleCommand = 0;          // +0xD58
    int32_t m_nextGamerCommand = 0;     // +0xD5C
    int32_t m_previousGamerCommand = 0; // +0xD60
    int32_t m_showGamerCommand = 0;     // +0xD64
    int32_t m_nextBoardCommand = 0;     // +0xD68
    int32_t m_previousBoardCommand = 0; // +0xD6C
    int32_t m_topGamerCommand = 0;      // +0xD70
    int32_t m_userCommand = 0;          // +0xD74  not used
    int32_t m_changeFilterCommand = 0;  // +0xD78
    int32_t m_sortCommand = 0;          // +0xD7C

    // Texts that the movie keeps pointers to
    char m_screenTitle[0x40];           // +0x0D80
    char m_viewGamerCard[0x40];         // +0x0DC0
    char m_back[0x40];                  // +0x0E00
    char m_previousPage[0x40];          // +0x0E40
    char m_nextPage[0x40];              // +0x0E80
    char m_changeFilter[0x40];          // +0x0EC0
    char m_sortSelected[0x40];          // +0x0F00
    char m_reservedText[0x40];          // +0x0F40  always ""; purpose unknown
    char m_notAvailable[0x40];          // +0x0F80
    char m_noData[0x80];                // +0x0FC0
    char m_filterNames[FILTER_COUNT][0x40];     // +0x1040
    char m_exhibitionColumns[4][0x40];  // +0x1100
    char m_tournamentColumns[5][0x40];  // +0x1200
    char m_title[0x40];                 // +0x1340
    Row m_rows[kPageRows + 1];          // +0x1380
};
