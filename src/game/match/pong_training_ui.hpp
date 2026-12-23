/**
 * pong_training_ui.hpp — the menu between the drills of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "pong_context.hpp"

class hudTrainingPopUp;
class pongTrainingUIState;

/** [vtable @ 0x8205E6D4, message sink 0x8205E73C] 0x24 bytes */
class pongTrainingUIContext : public pongContextBase, public pongMessageSink {
public:
    explicit pongTrainingUIContext(pongTrainingUIState* state) : m_pState(state) {}     // expanded inline
    ~pongTrainingUIContext() override;              // [0]  @ 0x82307080; second base @ 0x823078A0

    bool OnActivate() override;                     // [11] @ 0x82307120
    bool OnDeactivate() override;                   // [12] @ 0x82307180
    void OnUpdate() override;                       // [16] @ 0x823071B8
    void OnDraw() override;                         // [18] @ 0x823072E0
    virtual void LoadMovie();                       // [23] @ 0x82307420

    void OnMessage(const pongMessage* message) override;    // @ 0x82307320, vtable of the sink

    pongTrainingUIState* m_pState;                  // +0x18
    hudTrainingPopUp* m_pHud = nullptr;             // +0x1C
    bool m_isSaveRequested = false;                 // +0x20  a drill went better than before
    bool m_isSaving = false;                        // +0x21
};

/** [vtable @ 0x8205E68C] 0x0C bytes */
class pongTrainingUIState : public pongStateBase {
public:
    ~pongTrainingUIState() override { delete m_pContext; }      // [0]  @ 0x82307520
    void onCreate(void* argument) override;         // [7]  @ 0x823057E8, shared code
    void onDestroy() override;                      // [8]  @ 0x823075A8
    void onEnterState(int previousState) override;  // [11] @ 0x82307628
    void onExitState(int nextState) override;       // [12] @ 0x82307728
    const char* GetName() const override;           // [13] @ 0x82307070
    void Init() override;                           // [14] @ 0x823077E0

    pongTrainingUIContext* m_pContext = nullptr;    // +0x08
};
