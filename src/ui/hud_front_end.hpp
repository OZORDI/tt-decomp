/**
 * hud_front_end.hpp — the movie of the main menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The menu itself is a script in the movie. This class gives it the texts, the characters and the levels, and carries
 * out what it asks for by its variables. What concerns the rest of the game is done by pongFrontendContext.
 */
#pragma once

#include "hud.hpp"
#include "hud_front_end_texts.hpp"
#include "rage/at_array.hpp"

/** [vtables @ 0x82064470 and 0x82064498] 0x2580 bytes */
class hudFrontEnd : public hudFlashBase {
public:
    static constexpr int kPlayerCount = 2;

    /** Pages of the movie, its variable UI_STATE. Only those are listed that the game knows, and not all by name. */
    enum Page : int32_t {
        PAGE_NONE = -3,
        PAGE_START = 1,                 // nobody has pressed Start yet
        PAGE_MAIN_MENU = 3,
        PAGE_TOURNAMENT = 5,            // with 6 and 90
        PAGE_TOURNAMENT_6 = 6,
        PAGE_OPTIONS = 0x12,            // the movie gets the options
        PAGE_GAME_OPTIONS = 0x15,
        PAGE_AUDIO_OPTIONS = 0x18,
        PAGE_LEVELS = 0x1E,
        PAGE_CONTROLLER = 0x4F,
        PAGE_TOURNAMENT_90 = 0x5A,
    };

    hudFrontEnd();                                      //     @ 0x82323238
    ~hudFrontEnd() override;                            // [0] @ 0x823233C8
    void Update() override;                             // [2] @ 0x823240A0
    void OnEnter() override;                            // [5] @ 0x823254B0

    /** Called by the movie before the picture is drawn: keeps what is behind it. @ 0x82323448 */
    static void KeepBackground(void* screen, void* event);

    /** Shows this many characters, and stops the loading of the others. @ 0x823234B0 */
    void SetPlayerCount(int count);
    /** True once the menu has been left alone for long enough. @ 0x82323BA0 */
    bool IsAttractModeDue();
    /** Whether the movie asks for something with a variable, which is cleared. @ 0x823246E8 */
    bool TakeCommand(const char* variable);
    /** Gives the movie the vibration option of a controller. @ 0x82324778 */
    void ShowVibration(int controller);
    /** Gives the movie the use of the buttons and the automatic focus of a controller. @ 0x82324828 */
    void ShowControllerOptions(int controller);
    /** Gives the movie the options that are the same for all controllers. @ 0x823248F0 */
    void ShowOptions();
    /** Tells the movie which outfits of a character there are and which one is worn. @ 0x823252F8 */
    void ShowVariations(int player, int variation);
    /** Takes a character by chance if the entry "random" is chosen. The entry stays. @ 0x82325948 */
    void ResolveRandomCharacter(int player);
    /** The same for the level, which is given to the match in any case. @ 0x82325A38 */
    void ResolveRandomLevel();
    /** Tells the movie the controllers of the human players. @ 0x82325B10 */
    void ShowPlayerControllers();
    /** The difficulty chosen in the movie. @ 0x82325C08 */
    int32_t GetDifficulty(bool isExhibition);
    /** Lets a character appear once he stands still. @ 0x82329AC0 */
    void ShowCharacter(int player, bool isImmediate);

    /** Lets a character disappear. Expanded inline in the original. */
    void HideCharacter(int player) {
        m_fades[player].m_bShown = false;
        m_fades[player].m_bHidden = true;
    }

    bool HasPageChanged() const { return m_page != m_previousPage; }

    /** A character or level that can be chosen. The last entry of a list is "random". */
    struct Entry {
        int32_t m_index;                // +0x00  in gdCharDataMgr or gdLevelDataManager
        bool m_bLocked;                 // +0x04
    };
    /** Appearance of a character. The values go to the post effects, see hudFlashBase. */
    struct Fade {
        bool m_bShown;                  // +0x00  the first value rises
        float m_alpha;                  // +0x04
        bool m_bHidden;                 // +0x08  the second value rises
        float m_hiddenAmount;           // +0x0C
    };

    enum { kGameOptionCount = 11, kAudioOptionCount = 6 };
    int32_t m_gameOptions[kGameOptionCount];        // +0x60  as the movie has got them, by GameOption
    int32_t m_audioOptions[kAudioOptionCount];      // +0x8C  the same: five volumes and the speakers
    int32_t m_controllerConfig;                     // +0xA4  the same
    int32_t m_gameType = 0;                         // +0xA8  GLOBAL_GAME_TYPE
    int32_t m_movie = -1;                           // +0xAC  MOVIE_INDEX: the movie in the background
    bool m_bFirstEnter = true;                      // +0xB0
    float m_idleTime = 0.0f;                        // +0xB4  seconds
    float m_reservedAfterIdleTime = 0.0f;           // +0xB8  purpose unknown
    uint8_t m_reservedFlag;                         // +0xBC  purpose unknown
    bool m_bExhibitionDifficultySet = false;        // +0xBD  the movie has got the default
    bool m_bTournamentDifficultySet = false;        // +0xBE
    bool m_bUnlocksChanged = false;                 // +0xBF  the lists have to be made again
    int32_t m_levelEntry = -1;                      // +0xC0  position in m_levels
    int32_t m_playerCount = 0;                      // +0xC4  whose characters are shown
    int32_t m_characterEntries[kPlayerCount];       // +0xC8  positions in m_characters
    float m_loadDelays[kPlayerCount];               // +0xD0  time since a character was chosen, -1: is or gets loaded
    int32_t m_controllers[kPlayerCount];            // +0xD8  GLOBAL_CONTROLLER
    float m_positions[kPlayerCount][4];             // +0xE0  where the characters stand
    int32_t m_reservedBeforeFades = 0;              // +0x100  purpose unknown
    Fade m_fades[kPlayerCount];                     // +0x104
    atArray<Entry> m_characters;                    // +0x124
    atArray<Entry> m_levels;                        // +0x12C
    char m_characterNames[kPlayerCount][0x20];      // +0x134
    FrontEndTexts m_texts;                          // +0x174
    int32_t m_page = PAGE_NONE;                     // +0x2574
    int32_t m_previousPage = PAGE_NONE;             // +0x2578  in the frame before

private:
    enum GameOption {
        OPTION_GAMES_PER_MATCH = 0,
        OPTION_VIBRATION = 2,
        OPTION_BRIGHTNESS = 3,
        OPTION_POINTS_PER_GAME = 4,
        OPTION_HELP_TIPS = 5,
        OPTION_SINGLE_PLAYER_CAMERA = 6,
        OPTION_MULTI_PLAYER_CAMERA = 7,
        OPTION_INLINE_CAMERA = 8,
        OPTION_POINTS_PER_SERVE = 9,
        OPTION_AUTO_FOCUS = 10,
    };

    void LoadTexts();                                   // @ 0x82325C88
    template <uint32_t kSize>
    void SetText(const char* variable, const char* stringId, char (&buffer)[kSize]);
    void ShowCharacterChoice(int player, bool isNew);      // @ 0x823235A0
    void ChangeVariation(int player, int choice);       // @ 0x823239A0
    void ShowLevelChoice();                             // @ 0x82323B08
    void UpdateCharacterChoice();                       // @ 0x82323CD0
    void UpdateLevelChoice();                           // @ 0x82323FC8
    void UpdateOptions();                               // @ 0x82324AA0
    void LoadChosenCharacters();                        // @ 0x823251A8
    void UpdateLists();                                 // @ 0x823291F8
    void MakeCharacterList();                           // @ 0x823293D0
    void AddCharacters(bool locked);                    // @ 0x823296E0
    void MakeLevelList();                               // @ 0x823297E0
    void AddLevels(bool locked);                        // @ 0x823299D0
    bool ChooseCharacter(int player, int32_t character);    // @ 0x82329B28
    bool ChooseLevel(int32_t level);                    // @ 0x82329BC8
    void ChooseVariation(int player, int choice);       // @ 0x82329C58
    bool IsLocked(int group, const char* name) const;   // @ 0x82329D08

    bool HasSavedOptionsChanged() const;                // expanded inline
    void SaveOptions(int controller);                   // expanded inline
    void ReadGameOptions(int controller);               // expanded inline
    void ReadAudioOptions();                            // expanded inline
    void SetVibration(int controller, bool isOn);       // expanded inline
    void UpdateFades(int player, float step);           // expanded inline
    int32_t GetDefaultTournamentDifficulty();           // expanded inline
};

/** The difficulty in the console's settings of a gamer: 0 to 2, 1 if it is not known. @ 0x82329118 */
int32_t GetPreferredDifficulty(int controller);
