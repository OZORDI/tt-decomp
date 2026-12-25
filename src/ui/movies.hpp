/**
 * movies.hpp — the videos behind the menus
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * "$/tune/movies/movies.xml" lists the files. One movie at a time is open. The
 * game says what to play and with the next frame the manager opens the file.
 * With a render thread, that thread does so.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "game/data/xml_enum_types.hpp"
#include "hud.hpp"
#include "rage/at_map.hpp"
#include "rage/data/at_string.hpp"

struct cameraViewport;
struct fiStream;

/** The names are those of movies.xml. */
enum pongMovieType : int32_t {
    MOVIE_NONE = -1,
    MOVIE_LOGO = 0,             // "LOGO"
    MOVIE_ATTRACT = 1,          // "ATTRACT"
    MOVIE_FE_A = 2,        // "FE_A"
    MOVIE_FIRST_LEVEL = 3,      // "SWEDEN_ARENA"; the other levels follow
    MOVIE_RANDOM_LEVEL = 22,    // "RANDOM_LEVEL"
    MOVIE_COUNT = 23,
};

/** A line of movies.xml.  [vtable @ 0x82075FB4] 0x24 bytes */
struct gdMovieData : public rage::xmlNodeStruct {
    class xmlNodeStructMovieType;

    int32_t m_type = MOVIE_NONE;            // +0x10  "Type"
    bool m_hasWideScreen = false;           // +0x14  "HasWideScreen"  there is another file for wide screens
    bool m_hasPal = false;                  // +0x15  "HasPal"  there is another file for 50 pictures per second
    bool m_allowCrop = false;               // +0x16  "AllowCrop"
    bool m_overrideUserMusic = false;       // +0x17  "OverrideUserMusic"
    float m_volume = 1.0f;                  // +0x18  "Volume", 0 to 1
    char* m_pFile = nullptr;                // +0x1C  "File", without folder and extension
    char* m_pName = nullptr;                // +0x20  "Name", for pongMovieMgr::Play

    ~gdMovieData() override;                        // [0]  @ 0x8240AFF0
    void PostLoadProperties() override;             // [2]  @ 0x8240B168
    bool IsType(uint32_t typeId) const override;    // [20] @ 0x8240AFA8
    void AddValues() override;                 // [21] @ 0x8240B058
    const char* GetTypeName() const override;       // [22] @ 0x82305A78
};
XML_ENUM_FIELD_TYPE(gdMovieData::xmlNodeStructMovieType, g_movieTypeFieldType, 23);  // @ 0x825D1C38, vtable @ 0x82076018

/** A video.  [vtable @ 0x82060A8C] */
class pongMovie : public pongRenderable {
public:
    pongMovie() {                           //      inlined in the original
        m_sortKey = 0.0f;
        m_lod = 0;
        m_lightGroup = -1;
    }
    void Render(int pass) override;           // [0]  @ 0x82316E80
    virtual ~pongMovie() {}                 // [2]  @ 0x82316FA0
    /** Selects the file for this console and fits the picture to the screen. */
    virtual void SetFile(const char* name, bool hasWideScreen, bool hasPal, bool allowCrop);    // [3] @ 0x82316CD8
    virtual void Load() = 0;                // [4]
    virtual void Unload() = 0;              // [5]
    virtual void Play() = 0;                // [6]
    virtual void Stop() = 0;                // [7]
    /** Stops the movie if a player presses a button. */
    virtual void Update() = 0;              // [8]
    virtual bool IsLoaded() const = 0;      // [9]
    virtual bool IsPlaying() const = 0;     // [10]
    virtual void SetLooping(bool isLooping) = 0;        // [11]
    virtual void SetSkippable(bool isSkippable) = 0;    // [12]
    virtual void SetPosition(float x, float y) = 0;     // [13]
    virtual void SetWidth(float width) = 0;             // [14]
    virtual void SetHeight(float height) = 0;           // [15]
    virtual void SetSize(float width, float height) = 0;    // [16]
    virtual void SetTexturePosition(float u, float v) = 0;      // [17]
    virtual void SetTextureSize(float width, float height) = 0; // [18]
    virtual void SetOverrideUserMusic(bool isOverriding) = 0;   // [19]
    virtual void SetVolume(float volume) = 0;           // [20]
    virtual void QueueDraw() = 0;           // [21]
    virtual void DrawFrame() = 0;           // [22]

    char m_fileName[0x100];                 // +0x010
};

struct CCalMoviePlayer;

/** A movie that the console's library plays, only with the option "xmv".  [vtable @ 0x82060AF4] 0x140 bytes */
class pongXMVMovie : public pongMovie {
public:
    void Load() override;                   // [4]  @ 0x82316FE8
    void Unload() override;                 // [5]  @ 0x82317168
    void Play() override;                   // [6]  @ 0x82317258
    void Stop() override;                   // [7]  @ 0x823172A8
    void Update() override;                 // [8]  @ 0x823172F8
    bool IsLoaded() const override;         // [9]  @ 0x823173B0
    bool IsPlaying() const override;        // [10] @ 0x823173D0
    void SetLooping(bool isLooping) override;           // [11] @ 0x823173D8
    void SetSkippable(bool isSkippable) override;       // [12] @ 0x823173E0
    void SetPosition(float x, float y) override;        // [13] @ 0x823173E8
    void SetWidth(float width) override;                // [14] @ 0x823173F8
    void SetHeight(float height) override;              // [15] @ 0x82317410
    void SetSize(float width, float height) override;   // [16] @ 0x82317428
    void SetTexturePosition(float /*u*/, float /*v*/) override {}           // [17]
    void SetTextureSize(float /*width*/, float /*height*/) override {}      // [18]
    void SetOverrideUserMusic(bool isOverriding) override;  // [19] @ 0x82317438
    void SetVolume(float volume) override;              // [20] @ 0x82317440
    void QueueDraw() override;              // [21] @ 0x823174C8
    void DrawFrame() override;              // [22] @ 0x82317530

private:
    void UpdateRectangle();                 // @ 0x82317448

    bool m_isPlaying = false;               // +0x110
    bool m_isLooping = false;               // +0x111
    bool m_isSkippable = true;              // +0x112
    bool m_isOverridingUserMusic = false;   // +0x113
    float m_aspect = 1.0f;                  // +0x114  width divided by height
    float m_volume = 1.0f;                  // +0x118  not used
    float m_x;                              // +0x11C  in pixels
    float m_y;                              // +0x120
    float m_width;                          // +0x124
    float m_height;                         // +0x128
    int32_t m_videoWidth;                   // +0x12C
    int32_t m_videoHeight;                  // +0x130
    int32_t m_reservedAfterVideoSize = 0;   // +0x134  purpose unknown
    int32_t m_reservedBeforePlayer = 0;     // +0x138  purpose unknown
    CCalMoviePlayer* m_pPlayer = nullptr;   // +0x13C
};

/** A movie in the format of the Bink library.  [vtable @ 0x82060B94] 0x140 bytes */
class pongBinkMovie : public pongMovie {
public:
    pongBinkMovie();                        //      @ 0x82317640
    ~pongBinkMovie() override;              // [2]  @ 0x82317750 (body 0x823177A0)
    void Load() override;                   // [4]  @ 0x82317838
    void Unload() override;                 // [5]  @ 0x823179A0
    void Play() override {}                 // [6]
    void Stop() override;                   // [7]  @ 0x82317A10
    void Update() override;                 // [8]  @ 0x82317A70
    bool IsLoaded() const override { return true; }     // [9]
    bool IsPlaying() const override;        // [10] @ 0x82317B28
    void SetLooping(bool isLooping) override;           // [11] @ 0x82317B48
    void SetSkippable(bool isSkippable) override;       // [12] @ 0x82317B68
    void SetPosition(float x, float y) override;        // [13] @ 0x82317B70
    void SetWidth(float width) override;                // [14] @ 0x82317B80
    void SetHeight(float height) override;              // [15] @ 0x82317B88
    void SetSize(float width, float height) override;   // [16] @ 0x82317B90
    void SetTexturePosition(float u, float v) override; // [17] @ 0x82317BB0
    void SetTextureSize(float width, float height) override;    // [18] @ 0x82317BA0
    void SetOverrideUserMusic(bool isOverriding) override;  // [19] @ 0x82317BC0
    void SetVolume(float volume) override;              // [20] @ 0x82317BC8
    void QueueDraw() override;              // [21] @ 0x82317D20
    void DrawFrame() override;              // [22] @ 0x82317DD0

private:
    void UpdateCorners();                   // @ 0x82317BD0
    void UpdateTextureCorners();            // @ 0x82317C78

    fiStream* m_pFile = nullptr;         // +0x110
    cameraViewport* m_pViewport;            // +0x114
    bool m_isLooping = false;               // +0x118
    bool m_isSkippable = true;              // +0x119
    bool m_isOverridingUserMusic = false;   // +0x11A
    float m_volume;                         // +0x11C  not set by the constructor
    float m_x = 0.0f;                       // +0x120  the screen is 1 wide and 1 high
    float m_y = 0.0f;                       // +0x124
    float m_width = 1.0f;                   // +0x128
    float m_height = 1.0f;                  // +0x12C
    float m_u = 0.0f;                       // +0x130
    float m_v = 0.0f;                       // +0x134
    float m_textureWidth = 1.0f;            // +0x138
    float m_textureHeight = 1.0f;           // +0x13C
};

/**
 * All movies, object at *0x8271A81C. The original name is not known. 0x7C bytes.
 * Every method does nothing with the option "nomovies".
 */
class pongMovieMgr {
public:
    ~pongMovieMgr();                        // @ 0x82305B30

    void Load();                            // @ 0x82305B90
    /** Opens the movie that Play asked for. The thread that draws calls this for every frame. @ 0x82305D50 */
    void SwitchMovie();
    void Update();                          // @ 0x82305E78
    void Draw();                            // @ 0x82306000
    /** Also true while the movie is not yet open. @ 0x823060D8 */
    bool IsPlaying() const;
    /**
     * Plays a movie from its start, or MOVIE_NONE. A movie that is already open just goes on. Nobody
     * asks for a skippable movie, so the original has false in place of that argument.
     * `blur` is 0 for the plain picture, up to 3. @ 0x823061E8
     */
    void Play(int movie, bool isLooping, bool isSkippable, float blur);
    /** Plays the movie with this name in movies.xml. @ 0x823062F0 */
    void Play(const char* name, bool isLooping, float blur);
    /** While this is off, nothing is drawn and Play is ignored. @ 0x82306518 */
    void SetEnabled(bool isEnabled);

    rage::atMap<atString, int32_t> m_names; // +0x00
    pongMovie* m_pMovies[MOVIE_COUNT] = {}; // +0x08
    pongMovie* m_pMovie = nullptr;          // +0x64  the open one
    pongMovie* m_pNextMovie = nullptr;      // +0x68
    bool m_isLooping = false;               // +0x6C
    bool m_isSkippable = false;             // +0x6D
    bool m_isSwitching = false;             // +0x6E  m_pNextMovie is to be opened
    uint8_t m_reservedFlag;                 // +0x6F  purpose unknown
    bool m_isEnabled = true;                // +0x70
    bool m_runsWhenFrozen = false;          // +0x71  also while the picture is frozen, unless a dialog is open
    float m_blur[2] = {};               // +0x74  for each of the frames that are drawn in parallel

private:
    void AddMovie(const gdMovieData* data); // @ 0x82306358
};

extern pongMovieMgr* g_pMovieMgr;           // @ 0x8271A81C
