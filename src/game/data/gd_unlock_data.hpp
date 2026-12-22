/**
 * gd_unlock_data.hpp — game data classes: unlockable content and its conditions
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Generated skeletons unless a class says otherwise: vtable slots and
 * addresses are from the image, names of the slots are not. Included by
 * gd_data.hpp.
 */
#pragma once

#include <stdint.h>

// ── gdUnlockConditionAce  [vtable @ 0x8204B584] ──────────────────────────
struct gdUnlockConditionAce {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221a9b0
    virtual void Validate();  // [21] @ 0x8221aa78
    virtual void PostLoadChildren();  // [22] @ 0x82214130
    virtual void vfn_23();  // [23] @ 0x8221a9f8
};

// ── gdUnlockConditionBeatAllTourneys  [vtable @ 0x8204B6BC] ──────────────────────────
struct gdUnlockConditionBeatAllTourneys {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221acf0
    virtual void Validate();  // [21] @ 0x8221ae00
    virtual void PostLoadChildren();  // [22] @ 0x822142f0
    virtual void vfn_23();  // [23] @ 0x8221ad38
};

// ── gdUnlockConditionBeatTraining  [vtable @ 0x8204B654] ──────────────────────────
struct gdUnlockConditionBeatTraining {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221abd8
    virtual void Validate();  // [21] @ 0x8221acd0
    virtual void PostLoadChildren();  // [22] @ 0x82214260
    virtual void vfn_23();  // [23] @ 0x8221ac20
};

// ── gdUnlockConditionCPUMatchWinsData  [vtable @ 0x8204B03C] ──────────────────────────
struct gdUnlockConditionCPUMatchWinsData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x822198e0
    virtual void PostLoadProperties();  // [20] @ 0x822197f0
    virtual void Validate();  // [21] @ 0x8221abb8
    virtual void PostLoadChildren();  // [22] @ 0x82213988
    virtual void vfn_23();  // [23] @ 0x82219838
};

// ── gdUnlockConditionChar  [vtable @ 0x8204B4B4] ──────────────────────────
struct gdUnlockConditionChar {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8221a760
    virtual void PostLoadProperties();  // [20] @ 0x8221a698
    virtual void PostLoadChildren();  // [22] @ 0x82214008
    virtual void vfn_23();  // [23] @ 0x8221a6e0
};

// ── gdUnlockConditionCharMatchCountData  [vtable @ 0x8204B0A4] ──────────────────────────
struct gdUnlockConditionCharMatchCountData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x82219a48
    virtual void PostLoadProperties();  // [20] @ 0x82219928
    virtual void PostLoadChildren();  // [22] @ 0x82213a20
    virtual void vfn_23();  // [23] @ 0x82219970
};

// ── gdUnlockConditionFinalHitData  [vtable @ 0x8204B1DC] ──────────────────────────
struct gdUnlockConditionFinalHitData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x82219f88
    virtual void PostLoadProperties();  // [20] @ 0x82219cf0
    virtual void Validate();  // [21] @ 0x82219eb8
    virtual void PostLoadChildren();  // [22] @ 0x82213be8
    virtual void vfn_23();  // [23] @ 0x82219d38
};

namespace gdUnlockConditionFinalHitDataInner {

// ── gdUnlockConditionFinalHitData::xmlNodeStructHitType  [vtable @ 0x8204CB0C] ──────────────────────────
struct xmlNodeStructHitType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219490
};

// ── gdUnlockConditionFinalHitData::xmlNodeStructSpinType  [vtable @ 0x8204CAE4] ──────────────────────────
struct xmlNodeStructSpinType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219480
};

// ── gdUnlockConditionFinalHitData::xmlNodeStructSwingType  [vtable @ 0x8204CB34] ──────────────────────────
struct xmlNodeStructSwingType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x821d6948
};

} // namespace gdUnlockConditionFinalHitDataInner

// ── gdUnlockConditionGameDeficit  [vtable @ 0x8204B37C] ──────────────────────────
struct gdUnlockConditionGameDeficit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8221a3e8
    virtual void PostLoadProperties();  // [20] @ 0x8221a318
    virtual void Validate();  // [21] @ 0x8221a3c8
    virtual void PostLoadChildren();  // [22] @ 0x82213e48
    virtual void vfn_23();  // [23] @ 0x8221a360
};

// ── gdUnlockConditionHighestSkill  [vtable @ 0x8204B9FC] ──────────────────────────
struct gdUnlockConditionHighestSkill {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b410
    virtual void PostLoadChildren();  // [22] @ 0x822147d8
    virtual void vfn_23();  // [23] @ 0x8221b458
};

// ── gdUnlockConditionLevel  [vtable @ 0x8204B44C] ──────────────────────────
struct gdUnlockConditionLevel {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8221a650
    virtual void PostLoadProperties();  // [20] @ 0x8221a558
    virtual void PostLoadChildren();  // [22] @ 0x82213f78
    virtual void vfn_23();  // [23] @ 0x8221a5a0
};

// ── gdUnlockConditionMatchTimeData  [vtable @ 0x8204B10C] ──────────────────────────
struct gdUnlockConditionMatchTimeData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x82219a90
    virtual void Validate();  // [21] @ 0x82219b70
    virtual void PostLoadChildren();  // [22] @ 0x82213ab8
    virtual void vfn_23();  // [23] @ 0x82219ad8
};

// ── gdUnlockConditionMultiBounce  [vtable @ 0x8204B244] ──────────────────────────
struct gdUnlockConditionMultiBounce {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221a170
    virtual void PostLoadChildren();  // [22] @ 0x82213c98
    virtual void vfn_23();  // [23] @ 0x8221a1b8
};

// ── gdUnlockConditionNetHit  [vtable @ 0x8204B2AC] ──────────────────────────
struct gdUnlockConditionNetHit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221a1f0
    virtual void PostLoadChildren();  // [22] @ 0x82213d28
    virtual void vfn_23();  // [23] @ 0x8221a238
};

// ── gdUnlockConditionOnlineMatches  [vtable @ 0x8204B92C] ──────────────────────────
struct gdUnlockConditionOnlineMatches {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b4e0
    virtual void Validate();  // [21] @ 0x8221b610
    virtual void PostLoadChildren();  // [22] @ 0x822146b0
    virtual void vfn_23();  // [23] @ 0x8221b528
};

// ── gdUnlockConditionPlayTime  [vtable @ 0x8204B724] ──────────────────────────
struct gdUnlockConditionPlayTime {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221ae20
    virtual void Validate();  // [21] @ 0x8221af58
    virtual void PostLoadChildren();  // [22] @ 0x82214380
    virtual void vfn_23();  // [23] @ 0x8221ae68
};

// ── gdUnlockConditionPointDeficit  [vtable @ 0x8204B3E4] ──────────────────────────
struct gdUnlockConditionPointDeficit {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8221a508
    virtual void PostLoadProperties();  // [20] @ 0x8221a438
    virtual void Validate();  // [21] @ 0x8221a4e8
    virtual void PostLoadChildren();  // [22] @ 0x82213ee0
    virtual void vfn_23();  // [23] @ 0x8221a480
};

// ── gdUnlockConditionRallyCount  [vtable @ 0x8204B5EC] ──────────────────────────
struct gdUnlockConditionRallyCount {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221aae0
    virtual void PostLoadChildren();  // [22] @ 0x822141c8
    virtual void vfn_23();  // [23] @ 0x8221ab28
};

// ── gdUnlockConditionRankedSkunks  [vtable @ 0x8204B7F4] ──────────────────────────
struct gdUnlockConditionRankedSkunks {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b0a0
    virtual void PostLoadChildren();  // [22] @ 0x822144b0
    virtual void vfn_23();  // [23] @ 0x8221b0e8
};

// ── gdUnlockConditionRankedTourneyWins  [vtable @ 0x8204B85C] ──────────────────────────
struct gdUnlockConditionRankedTourneyWins {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b1a8
    virtual void Validate();  // [21] @ 0x8221b4c0
    virtual void PostLoadChildren();  // [22] @ 0x82214540
    virtual void vfn_23();  // [23] @ 0x8221b1f0
};

// ── gdUnlockConditionRankedWinStreak  [vtable @ 0x8204B8C4] ──────────────────────────
struct gdUnlockConditionRankedWinStreak {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b290
    virtual void PostLoadChildren();  // [22] @ 0x82214620
    virtual void vfn_23();  // [23] @ 0x8221b2d8
};

// ── gdUnlockConditionSettingsData  [vtable @ 0x8204AFD4] ──────────────────────────
struct gdUnlockConditionSettingsData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x82219630
    virtual void Validate();  // [21] @ 0x82219728
    virtual void PostLoadChildren();  // [22] @ 0x822138e0
    virtual void vfn_23();  // [23] @ 0x82219678
};

namespace gdUnlockConditionSettingsDataInner {

// ── gdUnlockConditionSettingsData::xmlNodeStructDifficulty  [vtable @ 0x8204CA44] ──────────────────────────
struct xmlNodeStructDifficulty {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219440
};

// ── gdUnlockConditionSettingsData::xmlNodeStructGameType  [vtable @ 0x8204CA6C] ──────────────────────────
struct xmlNodeStructGameType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219450
};

// ── gdUnlockConditionSettingsData::xmlNodeStructGamesPerMatch  [vtable @ 0x8204CABC] ──────────────────────────
struct xmlNodeStructGamesPerMatch {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219470
};

// ── gdUnlockConditionSettingsData::xmlNodeStructPointsPerGame  [vtable @ 0x8204CA94] ──────────────────────────
struct xmlNodeStructPointsPerGame {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x82219460
};

} // namespace gdUnlockConditionSettingsDataInner

// ── gdUnlockConditionSkunk  [vtable @ 0x8204B314] ──────────────────────────
struct gdUnlockConditionSkunk {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221a268
    virtual void Validate();  // [21] @ 0x8221b188
    virtual void PostLoadChildren();  // [22] @ 0x82213db8
    virtual void vfn_23();  // [23] @ 0x8221a2b0
};

// ── gdUnlockConditionSpectatedMatch  [vtable @ 0x8204B994] ──────────────────────────
struct gdUnlockConditionSpectatedMatch {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221b378
    virtual void PostLoadChildren();  // [22] @ 0x82214748
    virtual void vfn_23();  // [23] @ 0x8221b3c0
};

// ── gdUnlockConditionTourneyTimeData  [vtable @ 0x8204B174] ──────────────────────────
struct gdUnlockConditionTourneyTimeData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x82219be0
    virtual void PostLoadChildren();  // [22] @ 0x82213b50
    virtual void vfn_23();  // [23] @ 0x82219c28
};

// ── gdUnlockConditionUnlockedGroup  [vtable @ 0x8204B78C] ──────────────────────────
struct gdUnlockConditionUnlockedGroup {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x8221afc0
    virtual void Validate();  // [21] @ 0x8221b080
    virtual void PostLoadChildren();  // [22] @ 0x82214420
    virtual void vfn_23();  // [23] @ 0x8221b008
};

// ── gdUnlockConditionVersus  [vtable @ 0x8204B51C] ──────────────────────────
struct gdUnlockConditionVersus {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockConditionVersus();                  // [0] @ 0x8240e948
    virtual void vfn_2();  // [2] @ 0x8221a950
    virtual void PostLoadProperties();  // [20] @ 0x8221a7d0
    virtual void Validate();  // [21] @ 0x8221a8e8
    virtual void PostLoadChildren();  // [22] @ 0x82214098
    virtual void vfn_23();  // [23] @ 0x8221a818
};

// ── gdUnlockConditionWinMatchData  [vtable @ 0x8204AF6C] ──────────────────────────
struct gdUnlockConditionWinMatchData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x82219580
    virtual void PostLoadChildren();  // [22] @ 0x82213850
    virtual void vfn_23();  // [23] @ 0x822195c8
};

// ── gdUnlockConditionWinTournamentData  [vtable @ 0x8204AF04] ──────────────────────────
struct gdUnlockConditionWinTournamentData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void PostLoadProperties();  // [20] @ 0x822194b0
    virtual void PostLoadChildren();  // [22] @ 0x822137c0
    virtual void vfn_23();  // [23] @ 0x822194f8
};

// ── gdUnlockDataMgr  [vtable @ 0x8204AE90] ──────────────────────────
struct gdUnlockDataMgr {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockDataMgr();                  // [0] @ 0x822149b0
};

namespace gdUnlockGroupDataInner {

// ── gdUnlockGroupData::xmlNodeStructGroupType  [vtable @ 0x8204CCFC] ──────────────────────────
struct xmlNodeStructGroupType {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_5();  // [5] @ 0x821f2148
};

} // namespace gdUnlockGroupDataInner

// ── gdUnlockItemData  [vtable @ 0x8204ADC4] ──────────────────────────
struct gdUnlockItemData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockItemData();                  // [0] @ 0x82213610
    virtual void vfn_2();  // [2] @ 0x8221c600
    virtual void vfn_3();  // [3] @ 0x8221c4c8
    virtual void PostLoadProperties();  // [20] @ 0x8221c380
    virtual void Validate();  // [21] @ 0x8221c3c8
    virtual void PostLoadChildren();  // [22] @ 0x82213598
};

// ── gdUnlockItemRuleData  [vtable @ 0x8204AE9C] ──────────────────────────
struct gdUnlockItemRuleData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_2();  // [2] @ 0x8221c308
    virtual void PostLoadProperties();  // [20] @ 0x8221c258
    virtual void Validate();  // [21] @ 0x8221c2a0
    virtual void PostLoadChildren();  // [22] @ 0x82213460
};

// ── gdUnlockMgr  [2 vtables — template/MI] ──────────────────────────
struct gdUnlockMgr {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockMgr();                  // [0] @ 0x821ee338
};

// ── gdUnlockProfile  [vtable @ 0x8203CE2C] ──────────────────────────
struct gdUnlockProfile {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockProfile();                  // [0] @ 0x821c7798
};

// ── gdUnlockProfileItem  [vtable @ 0x8204234C] ──────────────────────────
struct gdUnlockProfileItem {
    void**      vtable;           // +0x00
};

// ── gdUnlockProfileRule  [vtable @ 0x82042340] ──────────────────────────
struct gdUnlockProfileRule {
    void**      vtable;           // +0x00
};

// ── gdUnlockRuleData  [vtable @ 0x8204AD5C] ──────────────────────────
struct gdUnlockRuleData {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~gdUnlockRuleData();                  // [0] @ 0x82214938
    virtual void vfn_2();  // [2] @ 0x8221b7a8
    virtual void vfn_3();  // [3] @ 0x8221b858
    virtual void PostLoadProperties();  // [20] @ 0x8221b698
    virtual void Validate();  // [21] @ 0x8221b6e0
    virtual void PostLoadChildren();  // [22] @ 0x82214868
};
