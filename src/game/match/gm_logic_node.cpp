/**
 * gm_logic_node.cpp — gmLogicNode, the owner of the rules of all kinds of match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gm_logic_node.hpp"

#include "pong_message_ids.hpp"
#include "singles_match.hpp"
#include "spectator_match.hpp"
#include "swing_practice.hpp"

extern int32_t g_gameLogicType;                 // @ 0x825C9A2C  a gameLogicType, that of the running logic

static gmLogic* GetRunningLogic() {
    return static_cast<gmLogic*>(g_pGameLogic);
}

/** gmLogicNode::CreateObject @ 0x82101E48 | size: 0xA0 */
xmlNode* gmLogicNode::CreateObject() {
    return new gmLogicNode;
}

/** gmLogicNode::IsType @ 0x82101E00 | size: 0x38 */
bool gmLogicNode::IsType(uint32_t typeId) const {
    return typeId == 0x825C9A30 || typeId == 0x825C93D0;
}

/** gmLogicNode::Initialize @ 0x821017D0 | size: 0x27C */
void gmLogicNode::Initialize() {
    if (g_gameLogicType == GAME_LOGIC_NONE) {
        g_gameLogicType = GAME_LOGIC_MATCH;
    }
    RegisterMessageSink(this, 0x4B7);

    m_pLogics[GAME_LOGIC_MATCH] = new gmLogicSinglesMatch;
    m_pLogics[GAME_LOGIC_MATCH]->Start(nullptr);
    m_pLogics[GAME_LOGIC_TRAINING] = new gmLogicSwingPractice;
    m_pLogics[GAME_LOGIC_TRAINING]->Start(nullptr);
    m_pLogics[GAME_LOGIC_SPECTATOR] = new gmLogicSpectator;
    m_pLogics[GAME_LOGIC_SPECTATOR]->Start(nullptr);
    g_pGameLogic = m_pLogics[g_gameLogicType];
}

/** gmLogicNode::Terminate @ 0x82101A50 | size: 0x7C */
void gmLogicNode::Terminate() {
    for (gmLogic*& pLogic : m_pLogics) {
        if (pLogic != nullptr) {
            pLogic->Stop();
            delete pLogic;
            pLogic = nullptr;
        }
    }
    g_pGameLogic = nullptr;
}

/** gmLogicNode::Reset @ 0x82101AD0 | size: 0x18 */
void gmLogicNode::Reset() {
    GetRunningLogic()->Reset();
}

/** gmLogicNode::Update @ 0x82101AE8 | size: 0x18 */
void gmLogicNode::Update() {
    GetRunningLogic()->Update();
}

/** gmLogicNode::Abort @ 0x82101B00 | size: 0x18 */
void gmLogicNode::Abort() {
    GetRunningLogic()->Abort();
}

/** gmLogicNode::Draw @ 0x82101B18 | size: 0x18 */
void gmLogicNode::Draw() {
    GetRunningLogic()->Draw();
}

/** gmLogicNode::DrawDebug @ 0x82101B30 | size: 0x18 */
void gmLogicNode::DrawDebug() {
    GetRunningLogic()->DrawDebug();
}

/** gmLogicNode::OnMessage @ 0x82101B48 | size: 0xD0 */
void gmLogicNode::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kSetGameLogicType) {
        int32_t type = GAME_LOGIC_NONE;
        Message_ReadArguments(message, "i", &type);
        g_gameLogicType = type;
        g_pGameLogic = m_pLogics[type];
        GetRunningLogic()->Reset();
    } else if (g_pGameLogic != nullptr) {
        GetRunningLogic()->OnMessage(message);
    }
}
