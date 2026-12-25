/**
 * help_tips.hpp — decides when the tips of a match are shown
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * helptips.xml lists the tips (see training_tips.hpp). After each hit and each
 * point the statistics of the match tell whether one of them is due.
 */
#pragma once

#include <cstdint>

#include "game/data/xml_node_types.hpp"
#include "game/data/gd_stats.hpp"
#include "game/match/pong_context.hpp"
#include "rage/data/dat_base.hpp"
#include "training_tips.hpp"

/** rage::atSingleton<helpTipsManager>, object at *0x8271A338  [vtable @ 0x82059234, sink @ 0x82059240], 0x20 bytes */
class helpTipsManager : public rage::datBase, public pongMessageSink {
public:
    helpTipsManager() {}         // expanded inline
    ~helpTipsManager() override;                         // [0] @ 0x822C0240 (body 0x82116420)

    static void Create();                               // @ 0x822BFCC8
    void Init();                                        // @ 0x82116490
    void Load();                                        // @ 0x82116A78

    void Process(const pongMessage* message) override;    // sink [1] @ 0x82116EB0

    /** Opens the dialog of the tips. @ 0x82117208 */
    void EnterDialogState() __asm__("_dialogManager_ShowDialogs");
    /** Takes the waiting tips of a controller back. -1 stands for all of them. @ 0x82117290 */
    void Retract(int controller);

    /**
     * The first tip of the pause menu's list in steps of `step` from `index`, without `index` itself;
     * -1 if there is none. With `wrap` the search starts at the other end when it leaves the list. @ 0x82118128
     */
    int FindReviewable(int index, int step, bool wrap) const;

    /** Whether a tip waits in the list of the dialogs. @ 0x821180C8 */
    static bool IsAnyWaiting();

    // the sink base is at +0x04
    XmlTree m_tree;                     // +0x08
    xmlArray<tipDataBase*> m_tips;      // +0x18

private:
    void OnPointEnded(int player);                                      // @ 0x82117490

    static bool CanShow();                                              // @ 0x82117FA8
    /** False if the player does not play with a controller or another tip waits. @ 0x82117068 */
    bool Show(int player, int dialogId);
    void OnClosed() __asm__("_pg_7420_w");                              // @ 0x82117420

    /** Whether one hit is what the tip is about. @ 0x82117A68 */
    bool MatchesHitTip(const hitTipData& tip, const gdStatsGame::Hit& hit) const;
    void CheckHitTip(int player, hitTipData& tip);                      // @ 0x82117910
    void CheckServeTip(int player, serveTipData& tip);                  // @ 0x82117BB0
    void CheckFocusMeterTip(int player, focusMeterTipData& tip);        // @ 0x82117D28
    void CheckNoSoftShotsTip(int player, noSoftShotsTipData& tip);      // @ 0x82117E10
    void CheckBadSoftShotTip(int player, badSoftShotTipData& tip);      // @ 0x82117EF0
    void CheckFirstServeTip(int player, firstServeTipData& tip);        // @ 0x821177B8
};

extern helpTipsManager* g_pHelpTipsManager;      // @ 0x8271A338
