/**
 * gd_ai_data_mgr.hpp — the settings of the computer player and its difficulty
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "gd_ai_data.hpp"
#include "rage/data/dat_base.hpp"
#include "xml_tree.hpp"

/** Nodes of one type from aidata.xml; the document owns them. */
template <typename Node>
struct gdaiNodeArray {
    Node** m_ppNodes = nullptr;     // +0x00
    uint16_t m_count = 0;           // +0x04
    uint16_t m_capacity = 0;        // +0x06

    void Free() {
        if (m_capacity != 0) {
            delete[] m_ppNodes;
        }
    }
    void Allocate(uint16_t capacity) {      // @ 0x821EDB80, only called for a capacity above zero
        m_ppNodes = capacity != 0 ? new Node*[capacity] : nullptr;
        m_capacity = capacity;
    }
    void Append(Node* node, int32_t listIndex) {
        m_ppNodes[m_count++] = node;
        node->m_listIndex = listIndex;
    }
};

/**
 * gdaiDataMgr  [vtable @ 0x820421C0] — at g_pAIDataMgr
 *
 * The difficulty is a position in the list of levels. The value of a setting
 * is interpolated between the two levels around it, in tenths.
 */
class gdaiDataMgr : public rage::datBase {
public:
    XmlTree m_tree;                                 // +0x04
    gdaiData* m_pData = nullptr;                    // +0x14
    gdaiNodeArray<gdaiDifficulty> m_difficulties;   // +0x18
    gdaiNodeArray<gdaiSkillStats> m_skillStats;     // +0x20
    gdaiNodeArray<gdaiComeBackLogic> m_comeBackLogics;  // +0x28
    int32_t m_reservedAfterComeBackLogics;          // +0x30  purpose unknown
    // Added to the settings of one kind, as the computer player learns in a match.
    float m_reservedBeforeDefPos = 0.0f;            // +0x34  only cleared, with the others
    float m_defPosLearned = 0.0f;                   // +0x38
    float m_shotSelectionLearned = 0.0f;            // +0x3C
    float m_meterLogicLearned = 0.0f;               // +0x40
    float m_reservedAfterMeterLogic = 0.0f;         // +0x44  only cleared, with the others
    float m_shotTimingLearned = 0.0f;               // +0x48
    float m_baseDifficulty = 10.0f;                 // +0x4C
    float m_difficulty = 10.0f;                     // +0x50

    ~gdaiDataMgr() override;                        // [0] @ 0x821EAA80 (deleting: 0x821EAA30); of atSingleton @ 0x821CA9C8

    void RegisterNodeTypes();                       // @ 0x821EAB08
    void Load();                                    // @ 0x821EAED0
    void CreateMissingNodes();                      // @ 0x821EB270

    /** @param setting 0 to 3, see gdaiData::GetDifficulty. @ 0x821EADE8 */
    void SetDifficulty(int gameMode, int setting, int unused);
    /** Goes back to the settings of the level. Expanded inline in the original. */
    void ForgetLearned() {
        m_reservedBeforeDefPos = m_defPosLearned = m_shotSelectionLearned = m_meterLogicLearned = 0.0f;
        m_shotTimingLearned = m_reservedAfterMeterLogic = 0.0f;
    }
    void SetDifficultyOffset(float offset);         // written out in 0x821EA4B8
    const gdaiDifficulty* GetLevel(float difficulty) const;     // @ 0x821EB1E0

    // gdaiOffPos
    float GetChooseBestPosition() const;            // @ 0x821EB7F8

    // gdaiDefPos
    float GetDefPosAwareness() const;               // @ 0x821EB8F8
    float GetDefendSlam() const;                    // @ 0x821EBA20
    float GetDefPosLearningModifier() const;        // @ 0x821EBB20

    // gdaiShotSelection
    float GetShotSelectionAwareness() const;        // @ 0x821EBC48
    float GetCharging() const;                      // @ 0x821EBD70
    float GetUseTargetCounter() const;              // @ 0x821EBE98
    float GetUseSpinCounter() const;                // @ 0x821EBFC0
    float GetAttackOpenSide() const;                // @ 0x821EC0E8
    float GetCombineSpin() const;                   // @ 0x821EC210
    float GetAttackWeakSide() const;                // @ 0x821EC338
    float GetShotSelectionLearningModifier() const; // @ 0x821EC460
    float GetAttackLong() const;                    // @ 0x821EC580
    float GetAttackShort() const;                   // @ 0x821EC6A8
    float GetAttackWide() const;                    // @ 0x821EC7D0
    float GetDefendSoftShot() const;                // @ 0x821EC8F8
    float GetAimForEdge() const;                    // @ 0x821ECA20
    float GetUseTouch() const;                      // @ 0x821ECB48
    float GetMixUpTargets() const;                  // @ 0x821ECC70
    float GetUseKillShot() const;                   // @ 0x821ECD98

    // gdaiMeterLogic
    float GetMeterLogicAwareness() const;           // @ 0x821ECEC0
    float GetChargeMeter() const;                   // @ 0x821ECFE8
    float GetDoFocusShot() const;                   // @ 0x821ED110
    float GetMeterLogicLearningModifier() const;    // @ 0x821ED238

    // gdaiSkillSet
    float GetShotTiming() const;                    // @ 0x821ED358
    float GetPositioning() const;                   // @ 0x821ED480
    float GetReactionTime() const;                  // @ 0x821ED580
    float GetDecisiveness() const;                  // @ 0x821ED680
    float GetPrecision() const;                     // @ 0x821ED780
    float GetAccuracy() const;                      // @ 0x821ED880
    float GetTopSpeed() const;                      // @ 0x821ED980
    float GetIntelligence() const;                  // @ 0x821EDA80

private:
    template <typename Group>
    float Interpolate(Group* gdaiDifficulty::*group, float Group::*field) const;
};

extern gdaiDataMgr* g_pAIDataMgr;              // @ 0x8271A330

inline void gdaiDataMgr::SetDifficultyOffset(float offset) {
    const double raised = offset + m_baseDifficulty >= 0.0f ? offset + m_baseDifficulty : 0.0;
    const float last = static_cast<float>(m_difficulties.m_count) - 1.0f;
    m_reservedBeforeDefPos = 0.0f;
    m_defPosLearned = 0.0f;
    m_shotSelectionLearned = 0.0f;
    m_meterLogicLearned = 0.0f;
    m_shotTimingLearned = 0.0f;
    m_reservedAfterMeterLogic = 0.0f;
    m_difficulty = static_cast<float>(raised - last >= 0.0 ? last : raised);
}
