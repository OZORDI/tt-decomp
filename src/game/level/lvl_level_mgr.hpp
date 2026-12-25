/**
 * lvl_level_mgr.hpp — loads the levels and the tables
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/match/pong_context.hpp"
#include "scene/sg_node.hpp"

struct gdLevelData;
namespace rage {
class grcTextureReference;
}
using rage::grcTextureReference;
class sysParam;
struct lvlLevel;
struct lvlTable;
struct lvlTableTop;
struct pgFileLoad;

/**
 * lvlLevelMgr — a node of the scene graph [vtables @ 0x8204F2C4, 0x8204F348 (+0x10)], 100 bytes
 *
 * The level of a match and its table are read by the streamer. The level that is
 * behind the menus is the last one of the list, and stays in memory.
 */
struct lvlLevelMgr : sgNode, msgMsgSink {
    int32_t      m_currentLevel = -1;                   // +0x14  number of the level of the match, -1 = none
    float        m_levelBufferSize = 0.0f;              // +0x18  "LevelBufferSize", in MB
    void*        m_pLevelBuffer = nullptr;              // +0x1C
    float        m_frontEndBufferSize = 0.0f;           // +0x20  "FELvlBufferSize"
    void*        m_pFrontEndBuffer = nullptr;           // +0x24
    float        m_tableBufferSize = 0.0f;              // +0x28  "TableBufferSize"
    void*        m_pTableBuffer = nullptr;              // +0x2C
    pgFileLoad*  m_pLevelLoad = nullptr;                // +0x30
    pgFileLoad*  m_pTableLoad = nullptr;                // +0x34
    bool         m_isLevelLoaded = false;               // +0x38
    bool         m_isTableLoaded = false;               // +0x39
    bool         m_drawsLevel;                          // +0x3A  not with the option -noleveldraw
    bool         m_drawsTable;                          // +0x3B  not with the option -notabledraw
    bool         m_usesClothNet;                        // +0x3C  option -clothnet
    lvlLevel*    m_pLevel = nullptr;                    // +0x40
    lvlTable*    m_pTable = nullptr;                    // +0x44
    lvlTableTop* m_pTableTop = nullptr;                 // +0x48
    lvlLevel*    m_pFrontEndLevel = nullptr;            // +0x4C  behind the menus
    // Textures of the current level that shaders find by their names.
    grcTextureReference* m_pEnvironmentMap = nullptr;   // +0x50  "__envcubemap"
    grcTextureReference* m_pEnvironmentMap2 = nullptr;  // +0x54  "__envcubemap2"
    grcTextureReference* m_pGroundMap = nullptr;        // +0x58  "__groundmap"
    grcTextureReference* m_pRefractionMap = nullptr;    // +0x5C  "__refractmap"
    bool         m_isLevelRequested = false;            // +0x60  reading has begun
    bool         m_isTableRequested = false;            // +0x61

    /** Also becomes g_pLevelMgr. @ 0x8223FB70 */
    lvlLevelMgr();
    ~lvlLevelMgr() override;                                // [0]  @ 0x8223FCF0
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x8223FD78
    void AddValues() override;                         // [21] @ 0x8223FE28
    const char* GetTypeName() const override;               // [22] @ 0x8223FDB0
    void Initialize() override;                             // [23] @ 0x82240010
    void Terminate() override;                              // [24] @ 0x82240378

    void Process(const pongMessage* message) override;    // [1] of the second vtable  @ 0x8223FEB0

    /** Loads a level with its table and waits for it. @ 0x82240800 */
    void LoadLevel(int32_t level);

    void SetTextures(const lvlLevel& level);                // @ 0x822405A0

private:
    /** Removes the level that is there. Returns null, and puts it back, if it is the wanted one. @ 0x82240860 */
    const gdLevelData* BeginLoad(int32_t level);
    /** Starts to read the level or, if that was done, the table. True if both were done before. @ 0x82240930 */
    bool UpdateRequests(const gdLevelData& level);
    void RequestTable(const gdLevelData& level);            // @ 0x82240A90
    /** Waits for what is being read. True if there is nothing left to wait for. @ 0x82240BA8 */
    bool UpdateStreaming();
    void FinishLevel();                                     // @ 0x82240D48
    void FinishTable();                                     // @ 0x82240E58
    void AddLevel();                                        // @ 0x82240F40
    void AddTable();                                        // @ 0x82241030
    void LoadFrontEndLevel();                               // @ 0x82240620

    bool IsLoaded() const {
        return m_currentLevel > -1 && m_pLevel != nullptr && m_pTable != nullptr && m_isLevelLoaded && m_isTableLoaded;
    }
    void ClearTextures();                                   // @ 0x82240538
    /** Shows the pieces that the camera can see. @ 0x822404B8 */
    void UpdateVisiblePieces(bool checksCinematic);
    /** Makes a list of all edge models that can be seen. @ 0x82241110 */
    void CollectEdgeModels();
};
static_assert(sizeof(void*) != 4 || offsetof(lvlLevelMgr, m_isTableRequested) == 0x61, "lvlLevelMgr");
static_assert(sizeof(void*) != 4 || sizeof(lvlLevelMgr) == 100, "lvlLevelMgr");

enum : uint32_t { TYPE_LVL_LEVEL_MGR = 0x825C5844 };

extern lvlLevelMgr* g_pLevelMgr;        // @ 0x82606564

extern sysParam g_noLevelDrawOption;    // @ 0x825CB930
extern sysParam g_noTableDrawOption;    // @ 0x825CB944
extern sysParam g_clothNetOption;       // @ 0x825CB958
