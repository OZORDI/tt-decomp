/**
 * cutscene_manager.hpp — the cut scenes of the game and the one that plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../data/xml_tree.hpp"
#include "../match/pong_context.hpp"
#include "game/gd_cutscene.hpp"
#include "pong_cutscene.hpp"

/** What the cut scenes read of a level. */
struct CutSceneLevel {
    uint8_t     m_unk00[0x14];
    const char* m_pName;                    // +0x14
    uint8_t     m_unk18[8];
    bool        m_isNonArena;               // +0x20  what scripts call "NonArena"
};

/** The levels in the game data, object at *0x8271A310. */
struct CutSceneLevels {
    uint8_t m_unk00[0x14];
    int32_t m_levelCount;                   // +0x14
    uint8_t m_unk18[8];
    int32_t m_unk20;                        // +0x20  see GetActiveLevel
};

const CutSceneLevels* GetLevels();
const CutSceneLevel* GetLevel(int index);   // null if there is no such level

/**
 * The level that is loaded, or null. Expanded inline in the original. Which of
 * two numbers it is depends on a flag of the main loop, not worked out.
 */
const CutSceneLevel* GetActiveLevel();

/**
 * The cut scene that plays, object at *0x8271A340. The class derives from
 * rage::atSingleton<>; its own name is not in the image. Vtable @ 0x82059208.
 */
class cutScenePlayer : public pongMessageSink {
public:
    void OnMessage(const pongMessage* message) override;    // [1] @ 0x82346F48
    void Update();                                          // @ 0x82346E28

    pongCutScene* m_pScene = nullptr;       // +0x04
    bool          m_isPlaying = false;      // +0x08
    int32_t       m_animatedPlayer = -1;    // +0x0C  the player the camera shows an animation of
};

extern cutScenePlayer* g_pCutScenePlayer;   // @ 0x8271A340

/** pongCutSceneManager — vtable @ 0x82065420, 0x24 bytes. Starts cut scenes when a message asks for them. */
class pongCutSceneManager : public pongMessageSink {
public:
    pongCutSceneManager();
    ~pongCutSceneManager() override;                        // [0] @ 0x823479A8, body 0x823479F8
    void OnMessage(const pongMessage* message) override;    // [1] @ 0x82347E90

    void Load();                                            // @ 0x82347A70
    void Unload();                                          // @ 0x82348018

    XmlTree        m_names;                 // +0x04  the list of scripts
    pongCutScene** m_ppScenes = nullptr;    // +0x14
    uint16_t       m_sceneCount = 0;        // +0x18
    uint16_t       m_sceneCapacity = 0;     // +0x1A
    XmlTree**      m_ppScripts = nullptr;   // +0x1C  one for each scene
    uint16_t       m_scriptCount = 0;       // +0x20
    uint16_t       m_scriptCapacity = 0;    // +0x22

private:
    static void AddActionTypes(XmlTree& script);            // @ 0x82348168
};
