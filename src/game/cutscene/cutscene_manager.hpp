/**
 * cutscene_manager.hpp — the cut scenes of the game and the one that plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "../data/xml_node_types.hpp"
#include "../data/xml_tree.hpp"
#include "../match/pong_context.hpp"
#include "game/gd_cutscene.hpp"
#include "pong_cutscene.hpp"

struct gdLevelData;

/**
 * The level that is shown, that of the front end or that of the match, or null.
 * Expanded inline in the original.
 */
const gdLevelData* GetActiveLevel();

/**
 * The cut scene that plays, object at *0x8271A340. The original makes a
 * rage::atSingleton<pongCutScenePlayer>, vtable @ 0x8205920C.
 */
class pongCutScenePlayer : public msgMsgSink {
public:
    void Process(const pongMessage* message) override;    // [1] @ 0x82346F48
    void Update();                                          // @ 0x82346E28

    pongCutScene* m_pScene = nullptr;       // +0x04
    bool          m_isPlaying = false;      // +0x08
    int32_t       m_animatedPlayer = -1;    // +0x0C  the player the camera shows an animation of
};

extern pongCutScenePlayer* g_pCutScenePlayer;  // @ 0x8271A340

/** pongCutSceneManager — vtable @ 0x82065420, 0x24 bytes. Starts cut scenes when a message asks for them. */
class pongCutSceneManager : public msgMsgSink {
public:
    pongCutSceneManager();
    ~pongCutSceneManager() override;                        // [0] @ 0x823479A8, body 0x823479F8
    void Process(const pongMessage* message) override;    // [1] @ 0x82347E90

    void Load();                                            // @ 0x82347A70
    void Unload();                                          // @ 0x82348018

    XmlTree                 m_names;    // +0x04  the list of scripts
    xmlArray<pongCutScene*> m_scenes;   // +0x14
    xmlArray<XmlTree*>      m_scripts;  // +0x1C  one for each scene

private:
    void AddActionTypes(XmlTree& script);                   // @ 0x82348168
};

extern pongCutSceneManager* g_pCutSceneManager;  // @ 0x8271A824
