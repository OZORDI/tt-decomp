/**
 * cm_cam_machine_bank.cpp — a camera machine that is built in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_cam_machine_bank.hpp"

#include <cmath>

#include "cm_cam_actions.hpp"
#include "rage/misc/rage_cm_action.hpp"
#include "rage/misc/rage_cm_operator_set.hpp"

namespace rage {

namespace {

/**
 * The parameters that this machine reads; all are vectors. The numbers are not those of the game's own list
 * (cmCamParameter), where they stand for values of other types.
 */
enum SampleParameter {
    SAMPLE_PARAM_HEIGHT_REFERENCE = 4,  // position; its distance from the subject sets the height of the camera
    SAMPLE_PARAM_MOVEMENT  = 6,     // x and y tell whether the subject is moving
    SAMPLE_PARAM_TURN      = 7,     // x turns the platform
    SAMPLE_PARAM_SUBJECT   = 15,    // position; what the camera looks at
};

constexpr uint32_t kFocusSlots = CamSlotBit(CAM_SLOT_FOCUS_DISTANCE) | CamSlotBit(CAM_SLOT_FOCUS_EDGE) |
                                 CamSlotBit(CAM_SLOT_FOCUS_VERTIGO_SHIFT);
constexpr uint32_t kHeadSlots = CamSlotBit(CAM_SLOT_HEAD_BEARING) | CamSlotBit(CAM_SLOT_HEAD_TILT) |
                                CamSlotBit(CAM_SLOT_HEAD_ROLL);
constexpr uint32_t kCraneSlots = CamSlotBit(CAM_SLOT_CRANE_X) | CamSlotBit(CAM_SLOT_CRANE_Y) |
                                 CamSlotBit(CAM_SLOT_CRANE_Z) | CamSlotBit(CAM_SLOT_CRANE_BEARING);
constexpr uint32_t kPlatformSlots = CamSlotBit(CAM_SLOT_PLATFORM_X) | CamSlotBit(CAM_SLOT_PLATFORM_Y) |
                                    CamSlotBit(CAM_SLOT_PLATFORM_Z) | CamSlotBit(CAM_SLOT_PLATFORM_BEARING);
constexpr uint32_t kDebugSlots = CamSlotBit(CAM_SLOT_DEBUG_HEAD_POSITION) |
                                 CamSlotBit(CAM_SLOT_DEBUG_HEAD_ORIENTATION);
constexpr uint32_t kPlaceSlots = kCraneSlots | kPlatformSlots;
constexpr uint32_t kCameraSlots = kFocusSlots | kHeadSlots | kPlaceSlots;

// The three operators are classes inside of the functions that use them in the referenceal.

/** movePushed — whether the movement is more than a little. vtable @ 0x82037EDC */
class movePushed : public cmNaryOperator<1> {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x82184978
    void RegisterPorts() override { m_outputType = CM_DIM_BOOL; }       // @ 0x82262278
};

/** offsetHead — the head of somebody who stands at a place. vtable @ 0x82037F34 */
class offsetHead : public cmNaryOperator<1> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x821849F8
    void RegisterPorts() override { m_outputType = CM_DIM_VECTOR; }     // @ 0x82262288
};

/** nullZone — a turning speed, against the direction of the input. vtable @ 0x82037E84 */
class nullZone : public cmNaryOperator<1> {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82184550
    void RegisterPorts() override { m_outputType = CM_DIM_FLOAT; }      // @ 0x82262298
};

/** movePushed::EvaluateBool @ 0x82184978 | size: 0x80 */
void movePushed::EvaluateBool(bool* pOut) {
    constexpr float kDeadZone = 0.2f;
    const cmVec4 movement = m_aPorts[0].GetVector();
    *pOut = std::fabs(movement.x) > kDeadZone || std::fabs(movement.y) > kDeadZone;
}

/** offsetHead::EvaluateVector @ 0x821849F8 | size: 0x58 */
void offsetHead::EvaluateVector(cmVec4* pOut) {
    *pOut = m_aPorts[0].GetVector();
    pOut->y += 1.5f;
}

/** nullZone::EvaluateFloat @ 0x82184550 | size: 0x98 */
void nullZone::EvaluateFloat(float* pOut) {
    constexpr float kDeadZone = 0.35f;
    const float input = m_aPorts[0].GetFloat();
    const float maxSpeed = input > 0.0f ? -4.0f : 4.0f;
    float amount = (std::fabs(input) - kDeadZone) * 1.53846157f;    // 1 / (1 - kDeadZone)
    amount = amount >= 0.0f ? amount : 0.0f;
    amount = amount - 1.0f >= 0.0f ? 1.0f : amount;
    *pOut = amount * maxSpeed;
}

/** Gives a value to the block of a state. Expanded inline in the referenceal. */
void AddPort(cmStateMachine* pStateMachine, int32_t state, const cmNodePort& port) {
    pStateMachine->m_states[state]->m_ports.Append(16) = port;
}

/** Goes to another state at the end of the block. Expanded inline in the referenceal. */
void SetNextState(cmStateMachine* pStateMachine, int32_t state, int32_t next) {
    cmTransition* const pTransition = pStateMachine->AddTransition(state, next);
    pStateMachine->m_states[state]->m_pNext = pTransition;
}

/** Adds an operator to those that a block evaluates once per frame, and returns its index. */
int32_t AddCachedOperator(cmBlock* pBlock, cmOperator* pOperator) {
    pBlock->m_cachedOperators.Add(cmNodePort(pOperator));
    return pBlock->m_cachedOperators.m_operators.GetCount() - 1;
}

}  // namespace

/** cmSampleCamMachineBank::CreateMoveRoam @ 0x82183C08 | size: 0x4F0 */
cmBlock* cmSampleCamMachineBank::CreateMoveRoam(cmActionFactory& actions, cmOperatorSet& operators,
                                                const cmValueSet& parameters, cmConstValueSet& constants,
                                                cmTuningSet& /*tuning*/, cmValueSet& values) {
    cmGang* const pMachine = CreateMachine("MoveRoam", "", CM_BLOCK_NEVER_ENDS, kPlaceSlots);

    // The height follows the distance between the subject and another position.
    cmOperator* const pTargetHeight = operators.Create("SmoothRemap2", nullptr);
    const cmNodePort subject(parameters.GetValue(SAMPLE_PARAM_SUBJECT));
    const cmNodePort reference(parameters.GetValue(SAMPLE_PARAM_HEIGHT_REFERENCE));
    cmOperator* const pDistance = operators.Create("FlatDist", nullptr);
    pDistance->SetPort(0, &reference);
    pDistance->SetPort(1, &subject);
    cmFinishOperator(pDistance);

    const cmNodePort distance(pDistance);
    pTargetHeight->SetPort(0, &distance);
    const cmNodePort minDistance(constants.GetFloat(1.5f));
    pTargetHeight->SetPort(1, &minDistance);
    const cmNodePort maxDistance(constants.GetFloat(2.25f));
    pTargetHeight->SetPort(2, &maxDistance);
    const cmNodePort minHeight(constants.GetFloat(2.25f));
    pTargetHeight->SetPort(3, &minHeight);
    const cmNodePort maxHeight(constants.GetFloat(3.5f));
    pTargetHeight->SetPort(4, &maxHeight);
    cmFinishOperator(pTargetHeight);

    const cmNodePort approachPort2(constants.GetFloat(3.0f));
    const cmNodePort approachPort0(constants.GetFloat(1.5f));
    cmOperator* const pHeight = cmConnectOperator(operators.Create("PowerApproach", pMachine), approachPort0,
                                                  cmNodePort(pTargetHeight), approachPort2);
    const int32_t height = AddCachedOperator(pMachine, pHeight);

    pMachine->m_buildState = CM_BUILDING;
    cmStateMachine* const pCrane = pMachine->AddStateMachine(kCraneSlots);
    const int32_t set = pCrane->AddState(actions.GetAction("C_Set"));
    const cmNodePort craneZ(values.GetValue(CAM_SLOT_CRANE_Z));
    const cmNodePort craneY(pMachine->m_cachedOperators.m_operators[height]);
    const cmNodePort craneX(values.GetValue(CAM_SLOT_CRANE_X));
    cmOperator* const pPosition = cmConnectOperator(operators.Create("Vector", nullptr), craneX, craneY, craneZ);
    AddPort(pCrane, set, cmNodePort(pPosition));
    AddPort(pCrane, set, cmNodePort(constants.GetFloat(0.0f)));

    cmStateMachine* const pPlatform = pMachine->AddStateMachine(kPlatformSlots);
    const int32_t follow = pPlatform->AddState(actions.GetAction("P_FollowSimple"));
    AddPort(pPlatform, follow, cmNodePort(constants.GetFloat(2.0f)));
    AddPort(pPlatform, follow, cmNodePort(parameters.GetValue(SAMPLE_PARAM_SUBJECT)));

    pMachine->FinishBuilding();
    return pMachine;
}

/** cmSampleCamMachineBank::CreateStandRoam @ 0x821840F8 | size: 0x458 */
cmBlock* cmSampleCamMachineBank::CreateStandRoam(cmActionFactory& actions, cmOperatorSet& operators,
                                                 const cmValueSet& parameters, cmConstValueSet& constants,
                                                 cmTuningSet& /*tuning*/, cmValueSet& values) {
    cmGang* const pMachine = CreateMachine("StandRoam", "", CM_BLOCK_NEVER_ENDS, kPlaceSlots);
    pMachine->m_buildState = CM_BUILDING;

    // The crane stays where it is and loses its bearing.
    cmStateMachine* const pCrane = pMachine->AddStateMachine(kCraneSlots);
    const int32_t craneCut = pCrane->AddState(actions.GetAction("C_SwingCut"));
    const int32_t craneSet = pCrane->AddState(actions.GetAction("C_Set"));
    const cmNodePort craneZ(values.GetValue(CAM_SLOT_CRANE_Z));
    const cmNodePort craneY(values.GetValue(CAM_SLOT_CRANE_Y));
    const cmNodePort craneX(values.GetValue(CAM_SLOT_CRANE_X));
    cmOperator* const pPosition = cmConnectOperator(operators.Create("Vector", nullptr), craneX, craneY, craneZ);
    AddPort(pCrane, craneSet, cmNodePort(pPosition));
    const cmNodePort approachPort2(constants.GetFloat(1.5f));
    const cmNodePort approachPort1(constants.GetFloat(0.0f));
    const cmNodePort craneBearing(values.GetValue(CAM_SLOT_CRANE_BEARING));
    cmOperator* const pBearing = cmConnectOperator(operators.Create("EOApproach2", pMachine), craneBearing,
                                                   approachPort1, approachPort2);
    AddPort(pCrane, craneSet, cmNodePort(pBearing));
    SetNextState(pCrane, craneCut, craneSet);

    // The platform turns about the subject.
    cmStateMachine* const pPlatform = pMachine->AddStateMachine(kPlatformSlots);
    const int32_t platformCut = pPlatform->AddState(actions.GetAction("P_SwingCut"));
    const int32_t pivot = pPlatform->AddState(actions.GetAction("P_Pivot"));
    AddPort(pPlatform, pivot, cmNodePort(constants.GetFloat(0.33f)));
    AddPort(pPlatform, pivot, cmNodePort(parameters.GetValue(SAMPLE_PARAM_SUBJECT)));
    const cmNodePort turn(parameters.GetValue(SAMPLE_PARAM_TURN));
    const cmNodePort turnX(cmConnectOperator(operators.Create("X", nullptr), turn));
    const cmNodePort speed(cmConnectOperator(new nullZone, turnX));
    cmOperator* const pStep = cmConnectOperator(operators.Create("Differential", nullptr), speed);
    AddPort(pPlatform, pivot, cmNodePort(pStep));
    SetNextState(pPlatform, platformCut, pivot);

    pMachine->FinishBuilding();
    return pMachine;
}

/** cmSampleCamMachineBank::CreateRoamCamera @ 0x821845E8 | size: 0x390 */
cmBlock* cmSampleCamMachineBank::CreateRoamCamera(cmActionFactory& actions, cmOperatorSet& operators,
                                                  const cmValueSet& parameters, cmConstValueSet& constants,
                                                  cmTuningSet& tuning, cmValueSet& values) {
    cmGang* const pMachine = CreateMachine("RoamCamera", "", CM_BLOCK_NEVER_ENDS, kCameraSlots);
    pMachine->m_buildState = CM_BUILDING;

    const cmNodePort movement(parameters.GetValue(SAMPLE_PARAM_MOVEMENT));
    const int32_t isMoving = AddCachedOperator(pMachine, cmConnectOperator(new movePushed, movement));

    cmStateMachine* const pHead = pMachine->AddStateMachine(kHeadSlots);
    const int32_t lookAt = pHead->AddState(actions.GetAction("H_SmoothLookAt"));
    AddPort(pHead, lookAt, cmNodePort(constants.GetFloat(1.0f)));
    const cmNodePort subject(parameters.GetValue(SAMPLE_PARAM_SUBJECT));
    AddPort(pHead, lookAt, cmNodePort(cmConnectOperator(new offsetHead, subject)));

    cmStateMachine* const pPlace = pMachine->AddStateMachine(kPlaceSlots);
    const int32_t move = pPlace->AddState(CreateMoveRoam(actions, operators, parameters, constants, tuning, values));
    const int32_t stand = pPlace->AddState(CreateStandRoam(actions, operators, parameters, constants, tuning, values));
    const cmNodePort moving(pMachine->m_cachedOperators.m_operators[isMoving]);
    const cmNodePort standing(cmConnectOperator(operators.Create("Not", nullptr), moving));
    pPlace->AddTransition(move, stand)->m_condition = standing;
    pPlace->AddTransition(stand, move)->m_condition = moving;

    cmStateMachine* const pFocus = pMachine->AddStateMachine(kFocusSlots);
    pFocus->AddState(actions.GetAction("F_DoNothing"));

    pMachine->FinishBuilding();
    return pMachine;
}

/** cmSampleCamMachineBank::Begin @ 0x82184A50 | size: 0x108 */
void cmSampleCamMachineBank::Begin(cmMachineRunner* pRunner) {
    cmGang* const pRoot = CreateMachine("cameraroot", "", CM_BLOCK_NEVER_ENDS, kCameraSlots | kDebugSlots);
    pRoot->m_buildState = CM_BUILDING;

    cmStateMachine* const pCamera = pRoot->AddStateMachine(kCameraSlots);
    pCamera->AddState(CreateRoamCamera(*pRunner->m_pActions, *pRunner->m_pOperators, *pRunner->m_pParameters,
                                       *pRunner->m_pConstants, *pRunner->m_data.m_pTuning, *pRunner->m_pValues));
    cmStateMachine* const pDebug = pRoot->AddStateMachine(kDebugSlots);
    pDebug->AddState(pRunner->m_pActions->GetAction("D_DoNothing"));

    pRoot->FinishBuilding();
}

}  // namespace rage
