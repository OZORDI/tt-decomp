/**
 * pong_cm_camera.hpp — the camera machine of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "cm_cam_motor_plant.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_runner.hpp"

/** pongCMCamera — vtable @ 0x82036508, 0x138 bytes. Owns the parts of its machine. */
class pongCMCamera : public rage::datBase {
public:
    ~pongCMCamera() override;                             // [0] @ 0x8216DD08, body @ 0x8216DD58

    /** Creates the machine and loads its files. @ 0x8216DF88 */
    void Init();
    /** Starts the machine afresh with the usual lens. @ 0x8216E5D8 */
    void Start();

    /** Whether the movement of the camera has an end. @ 0x8216E6C0 */
    bool HasFinish() const;
    /** Whether it is there. @ 0x8216E710 */
    bool IsFinished() const;

    rage::cmMachineRunner*       m_pMachine = nullptr;    // +0x04
    rage::cmSampleCamMotorPlant* m_pPlant = nullptr;      // +0x08
    rage::cmActionFactory*       m_pActions = nullptr;    // +0x0C
    rage::cmMachineBank*         m_pMachines = nullptr;   // +0x10
    rage::cmDiffTuningSet*       m_pTuning = nullptr;     // +0x14  the tunables of all shots
    rage::cmValueSet*            m_pParameters = nullptr; // +0x18  see cmCamParameter
    rage::cmConstValueSet*       m_pConstants;            // +0x1C  set by Init
    rage::cmOperatorSet*         m_pOperators = nullptr;  // +0x20
    atArray<rage::cmProbe>*      m_pProbes;               // +0x24  set by Init
    rage::cmCachedOperatorList*  m_pCachedOperators = nullptr;  // +0x28
    bool                         m_reservedFlag = false;  // +0x2C  only cleared, purpose unknown
    uint8_t                      m_paddingAfterFlag[0xFF];  // +0x2D
    const char*                  m_pFolder = nullptr;     // +0x12C  of the files
    int32_t                      m_camType = 0;           // +0x130  of the shot, see gdCamData
    rage::cmTuningDiff*          m_pShotTuning;           // +0x134  written by CMtoCSAdapter::SetShot, read by nobody

private:
    /** Loads the machines, or takes those that are built in. @ 0x8216E760 */
    void LoadMachines(const char* pFileName, int unused);
};
