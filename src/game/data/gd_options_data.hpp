/**
 * gd_options_data.hpp — options of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../match/pong_context.hpp"
#include "../save/mc_file_segment.hpp"

/** What the options screens change, saved once for the console.  [vtable @ 0x8204A588], 0x40 bytes */
struct gdOptionsValues {
    enum Volume {
        VOLUME_MUSIC,
        VOLUME_SFX,
        VOLUME_SPEECH,
        VOLUME_ANNOUNCER,
        VOLUME_CROWD,
        VOLUME_COUNT,
    };
    enum Language : int32_t {
        LANGUAGE_ENGLISH = 0,
        LANGUAGE_SPANISH = 1,
        LANGUAGE_FRENCH = 2,
        LANGUAGE_GERMAN = 3,
        LANGUAGE_ITALIAN = 4,
        LANGUAGE_JAPANESE = 6,
    };

    virtual rage::parStructure* GetStructure() const;   // [0] @ 0x82211770
    static void RegisterStructure();                    //     @ 0x82211780

    int32_t m_difficulty = 1;           // +0x04  "Difficulty": 0 easy .. 3 all-star
    int32_t m_pointsPerGame = 2;        // +0x08  "PointsPerGame", an index
    int32_t m_gamesPerMatch = 1;        // +0x0C  "GamesPerMatch", an index
    int32_t m_pointsPerServe = 0;       // +0x10  "PointsPerServe", an index
    int32_t m_speakers = 0;             // +0x14  "Speakers"
    int32_t m_volumes[VOLUME_COUNT] = {10, 10, 10, 10, 10};     // +0x18  "MusicVol" and so on, 0 to 10
    int32_t m_language = LANGUAGE_ENGLISH;  // +0x2C  not saved
    int32_t m_brightness = 5;           // +0x30  "Brightness", 0 to 10
    bool m_bHelpTips = true;            // +0x34  "ShowTips"
    bool m_bInlineCamera = true;        // +0x35  "EnableInlineCamera"
    int32_t m_singlePlayerCamera = 0;   // +0x38  "SinglePlayerCamera"
    int32_t m_multiPlayerCamera = 1;    // +0x3C  "MultiPlayerCamera"
};

/** Options of one gamer.  [vtable @ 0x8204A57C], 0xC bytes */
struct gdProfileOptionsValues {
    virtual rage::parStructure* GetStructure() const;   // [0] @ 0x82211760
    static void RegisterStructure();                    //     @ 0x82211978

    int32_t m_controllerConfig = 0;     // +0x04  "ControllerConfig", use of the buttons
    bool m_bVibration = true;           // +0x08  not saved here: the console knows it
    bool m_bAutoFocus = true;           // +0x09  "AutoFocus"
};

/** rage::atSingleton<gdOptionsData>, object at *0x8271A364  [vtable @ 0x8204A594, sink @ 0x8204A5AC], 0x78 bytes */
class gdOptionsData : public mcFileSegment, public msgMsgSink {
public:
    enum { kProfileCount = 4 };

    gdOptionsData();                                    //     @ 0x82211AF0
    ~gdOptionsData() override {}                        // [0] @ 0x821CACD8, shared code; of atSingleton @ 0x821CA8F8; second base @ 0x821CAD40; second base @ 0x821CAD58

    /** `controller` 4 stands for the options of the console. */
    int AddProfileTo(rage::parRTStructure* list, int controller) override;     // [3] @ 0x82211F58
    void Process(const pongMessage* message) override;    // sink [1] @ 0x82211DE0

    gdOptionsValues m_values;                           // +0x08
    gdProfileOptionsValues m_profiles[kProfileCount];   // +0x48
};

extern gdOptionsData* g_pOptionsData;  // @ 0x8271A364  options; +0x34 is the language
