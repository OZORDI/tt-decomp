/**
 * cm_cam_motor_plant.cpp — the camera that a camera machine moves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_cam_motor_plant.hpp"

#include <algorithm>
#include <cmath>

#include "cm_cam_actions.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/dot_product.hpp"

void ph_BuildRotationMatrixX(void* outMatrix, float angle);              // @ 0x820C3F10, in ph_math.cpp
void ph_BuildRotationMatrixY(void* outMatrix, float angle);              // @ 0x820C3F98
void ph_BuildRotationMatrixZ(void* outMatrix, float angle);              // @ 0x820C4020
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);      // @ 0x820C3BC8, in ph_joints.cpp
void Matrix_GetEulers(const phMat44* matrix, float* outAngles);          // @ 0x820D0658

namespace rage {

namespace {

constexpr float kEighthPi = 0.3926991f;       // half the view angle of the default lens
constexpr float kMaxVertigo = 0.9999f;

typedef void RotationBuilder(void* outMatrix, float angle);

/** Adds a rotation behind those of a matrix. The translation stays. */
void Rotate(Matrix34* pMatrix, RotationBuilder* pBuild, float angle) {
    Matrix34 rotation;
    pBuild(&rotation, angle);
    Matrix_MultiplyColumns(reinterpret_cast<phMat44*>(pMatrix), reinterpret_cast<const phMat44*>(&rotation));
}

/** A point times a matrix, with the translation: vmsum4fp, one rounding for each lane. Expanded inline in the original. */
cmVec4 TransformPoint(const cmVec4& v, const Matrix34& m) {
    const cmVec4* const rows = m.m_aRows;
    const cmVec4 point = {v.x, v.y, v.z, 1.0f};
    return {rage::DotProduct4(point, cmVec4{rows[0].x, rows[1].x, rows[2].x, rows[3].x}),
            rage::DotProduct4(point, cmVec4{rows[0].y, rows[1].y, rows[2].y, rows[3].y}),
            rage::DotProduct4(point, cmVec4{rows[0].z, rows[1].z, rows[2].z, rows[3].z}), 0.0f};
}

void AddToValue(cmValueSet* pValues, int slot, float amount) {
    pValues->GetValue(slot)->m_float += amount;
}

}  // namespace

// ── State ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmSampleCamConfigurationState::cmSampleCamConfigurationState @ 0x82182A10 | size: 0xF0 */
cmSampleCamConfigurationState::cmSampleCamConfigurationState() {
    SetToDefault();
}

/** cmSampleCamConfigurationState::Reset @ 0x82182B00 | size: 0xD8 */
void cmSampleCamConfigurationState::Reset() {
    SetToDefault();
}

/** Expanded inline in the original. */
void cmSampleCamConfigurationState::SetToDefault() {
    m_camera.Identity();
    m_finalCamera.Identity();
    m_focusDistance = 1.0f;
    m_focusEdge = 2.0f * (std::tan(kEighthPi) * m_focusDistance);
}

/** cmSampleCamConfigurationState::CopyFrom @ 0x82182BD8 | size: 0x5C */
void cmSampleCamConfigurationState::CopyFrom(const cmConfigurationState& other) {
    const auto& state = static_cast<const cmSampleCamConfigurationState&>(other);
    m_focusDistance = state.m_focusDistance;
    m_focusEdge = state.m_focusEdge;
    m_camera = state.m_camera;
    m_reservedAtStart = state.m_reservedAtStart;
}

/** cmSampleCamConfigurationState::ApplyVertigo @ 0x82182C38 | size: 0x118 */
void cmSampleCamConfigurationState::ApplyVertigo() {
    m_finalCamera = m_camera;
    if (m_vertigo == 0.0f) {
        return;
    }

    float shift;
    if (m_vertigo > 0.0f) {
        shift = 1.0f / (1.0f - std::clamp(m_vertigo, 0.0f, kMaxVertigo)) - 1.0f;
        m_vertigoShift += shift;
    } else {
        shift = -m_focusDistance * std::clamp(-m_vertigo, 0.0f, kMaxVertigo);
    }
    m_focusShift += shift;
    m_focusDistance += shift;
    m_finalCamera.m_aRows[3] = m_finalCamera.m_aRows[3] + m_camera.m_aRows[2] * shift;
}

// ── Motor plant ───────────────────────────────────────────────────────────────────────────────────────────────────────

cmSampleCamMotorPlant::cmSampleCamMotorPlant(cmValue* pPosition) : cmMotorPlant(kAllSlots), m_pPosition(pPosition) {
    m_pValues = cmCreateCamValues();
}

/** cmSampleCamMotorPlant::~cmSampleCamMotorPlant @ 0x82182D50 | size: 0x98 */
cmSampleCamMotorPlant::~cmSampleCamMotorPlant() {
    delete GetState();
    delete m_pValues;
}

/** Expanded inline in the original. */
void cmSampleCamMotorPlant::SetFocusToDefault() {
    const cmSampleCamConfigurationState state;
    m_pValues->GetValue(CAM_SLOT_FOCUS_DISTANCE)->m_float = state.m_focusDistance;
    m_pValues->GetValue(CAM_SLOT_FOCUS_EDGE)->m_float = state.m_focusEdge;
}

/** cmSampleCamMotorPlant::Init @ 0x82182DE8 | size: 0xBC */
void cmSampleCamMotorPlant::Init() {
    m_pState = new cmSampleCamConfigurationState;
    SetFocusToDefault();
}

/** cmSampleCamMotorPlant::Reset @ 0x82182EA8 | size: 0xC4 */
void cmSampleCamMotorPlant::Reset() {
    m_pState->Reset();
    for (int i = 0; i < m_pValues->GetCount(); i++) {
        m_pValues->cmValueSet::GetValue(i)->Reset();    // the class is known, so no virtual call
    }
    SetFocusToDefault();
}

/** cmSampleCamMotorPlant::SetState @ 0x82182F70 | size: 0x2AC */
void cmSampleCamMotorPlant::SetState(const cmConfigurationState& other) {
    m_pState->CopyFrom(other);
    const cmSampleCamConfigurationState& state = *GetState();

    const auto setFloat = [this](int slot, float value) { m_pValues->GetValue(slot)->m_float = value; };
    setFloat(CAM_SLOT_FOCUS_DISTANCE, state.m_focusDistance);
    setFloat(CAM_SLOT_FOCUS_EDGE, state.m_focusEdge);
    setFloat(CAM_SLOT_CRANE_X, 0.0f);
    setFloat(CAM_SLOT_CRANE_Y, 0.0f);
    setFloat(CAM_SLOT_CRANE_Z, 0.0f);
    setFloat(CAM_SLOT_CRANE_BEARING, 0.0f);

    // The camera stands on its platform and looks the way that the platform faces.
    cmVec4 angles;
    Matrix_GetEulers(reinterpret_cast<const phMat44*>(&state.m_camera), &angles.x);
    setFloat(CAM_SLOT_HEAD_ROLL, angles.z);
    setFloat(CAM_SLOT_HEAD_TILT, angles.x);
    setFloat(CAM_SLOT_HEAD_BEARING, 0.0f);

    const cmVec4& position = state.m_camera.m_aRows[3];
    setFloat(CAM_SLOT_PLATFORM_X, position.x);
    setFloat(CAM_SLOT_PLATFORM_Y, position.y);
    setFloat(CAM_SLOT_PLATFORM_Z, position.z);
    m_pValues->GetValue(CAM_SLOT_DEBUG_HEAD_POSITION)->m_vector = position;
    m_pValues->GetValue(CAM_SLOT_DEBUG_HEAD_ORIENTATION)->m_vector = angles;
    setFloat(CAM_SLOT_PLATFORM_BEARING, angles.y);
}

/** cmSampleCamMotorPlant::Move @ 0x82183430 | size: 0x16C — the platform follows the movement. */
void cmSampleCamMotorPlant::Move(cmBlockUpdateData* pData, const cmBlock* /*pRoot*/) {
    using namespace cmSampleCamActions;
    if (pData->m_pMatrix == nullptr) {
        return;
    }

    pData->m_pInput->m_canWrite = true;
    pData->m_pInput->m_canRead = true;
    const cmVec4 position = TransformPoint(GetPlatformPosition(pData), *pData->m_pMatrix);
    for (cmDofState* pState : {pData->m_pInput, pData->m_pOutput}) {
        WriteSlot(pState, CAM_SLOT_PLATFORM_X, position.x);
        WriteSlot(pState, CAM_SLOT_PLATFORM_Y, position.y);
        WriteSlot(pState, CAM_SLOT_PLATFORM_Z, position.z);
    }
    pData->m_pInput->m_canRead = true;
    pData->m_pInput->m_canWrite = false;
}

/** cmSampleCamMotorPlant::Apply @ 0x821835A0 | size: 0x434 */
void cmSampleCamMotorPlant::Apply(cmBlockUpdateData* /*pData*/) {
    cmSampleCamConfigurationState* const pState = GetState();
    const auto getFloat = [this](int slot) { return m_pValues->GetValue(slot)->m_float; };

    pState->m_focusDistance = getFloat(CAM_SLOT_FOCUS_DISTANCE);
    pState->m_focusEdge = getFloat(CAM_SLOT_FOCUS_EDGE);
    pState->m_vertigo = getFloat(CAM_SLOT_FOCUS_VERTIGO_SHIFT);

    Matrix34 head;
    head.Identity3x3();
    head.m_aRows[3].z = getFloat(CAM_SLOT_CRANE_Z);
    head.m_aRows[3].y = getFloat(CAM_SLOT_CRANE_Y);
    head.m_aRows[3].x = getFloat(CAM_SLOT_CRANE_X);
    const float roll = getFloat(CAM_SLOT_HEAD_ROLL);
    const float headBearing = getFloat(CAM_SLOT_HEAD_BEARING);
    const float tilt = getFloat(CAM_SLOT_HEAD_TILT);
    const float bearing = getFloat(CAM_SLOT_CRANE_BEARING) + headBearing;
    Rotate(&head, ph_BuildRotationMatrixZ, roll);
    Rotate(&head, ph_BuildRotationMatrixX, tilt);
    Rotate(&head, ph_BuildRotationMatrixY, bearing);

    Matrix34 platform;
    platform.Identity3x3();
    platform.m_aRows[3].z = getFloat(CAM_SLOT_PLATFORM_Z);
    platform.m_aRows[3].y = getFloat(CAM_SLOT_PLATFORM_Y);
    platform.m_aRows[3].x = getFloat(CAM_SLOT_PLATFORM_X);
    Rotate(&platform, ph_BuildRotationMatrixY, getFloat(CAM_SLOT_PLATFORM_BEARING));

    Matrix34 camera;
    Matrix_Multiply(&camera, &head, &platform);
    pState->m_camera = camera;
    if (m_pPosition != nullptr) {
        m_pPosition->m_vector = camera.m_aRows[3];
    }

    Matrix34 debugHead;
    debugHead.Identity3x3();
    const cmVec4 angles = m_pValues->GetValue(CAM_SLOT_DEBUG_HEAD_ORIENTATION)->m_vector;
    Rotate(&debugHead, ph_BuildRotationMatrixZ, angles.z);
    Rotate(&debugHead, ph_BuildRotationMatrixX, angles.x);
    Rotate(&debugHead, ph_BuildRotationMatrixY, angles.y);
    debugHead.m_aRows[3] = m_pValues->GetValue(CAM_SLOT_DEBUG_HEAD_POSITION)->m_vector;
    pState->m_debugHead = debugHead;
}

/** cmSampleCamMotorPlant::ShiftOrigin @ 0x821839D8 | size: 0x174 */
void cmSampleCamMotorPlant::ShiftOrigin(const cmVec4& position, cmValueSet* pValues) {
    AddToValue(m_pValues, CAM_SLOT_PLATFORM_X, -position.x);
    AddToValue(m_pValues, CAM_SLOT_PLATFORM_Y, -position.y);
    AddToValue(m_pValues, CAM_SLOT_PLATFORM_Z, -position.z);
    cmVec4& translation = GetState()->m_camera.m_aRows[3];
    translation = translation - position;

    AddToValue(pValues, CAM_SLOT_PLATFORM_X, -position.x);
    AddToValue(pValues, CAM_SLOT_PLATFORM_Y, -position.y);
    AddToValue(pValues, CAM_SLOT_PLATFORM_Z, -position.z);
}

/** cmCreateCamValues @ 0x82185EE8 | size: 0x2B8 */
cmValueSet* cmCreateCamValues() {
    cmValueSet* const pValues = new cmNamedValueSet(CAM_SLOT_COUNT);
    pValues->AddFloat(CAM_SLOT_FOCUS_DISTANCE, "FocusDistance");
    pValues->AddFloat(CAM_SLOT_FOCUS_EDGE, "FocusEdge");
    pValues->AddFloat(CAM_SLOT_FOCUS_VERTIGO_SHIFT, "FocusVertigoShift");
    pValues->AddFloat(CAM_SLOT_HEAD_BEARING, "HeadBearing");
    pValues->AddFloat(CAM_SLOT_HEAD_TILT, "HeadTilt");
    pValues->AddFloat(CAM_SLOT_HEAD_ROLL, "HeadRoll");
    pValues->AddFloat(CAM_SLOT_CRANE_X, "CranePositionX");
    pValues->AddFloat(CAM_SLOT_CRANE_Y, "CranePositionY");
    pValues->AddFloat(CAM_SLOT_CRANE_Z, "CranePositionZ");
    pValues->AddFloat(CAM_SLOT_CRANE_BEARING, "CraneBearing");
    pValues->AddFloat(CAM_SLOT_PLATFORM_X, "PlatformPositionX");
    pValues->AddFloat(CAM_SLOT_PLATFORM_Y, "PlatformPositionY");
    pValues->AddFloat(CAM_SLOT_PLATFORM_Z, "PlatformPositionZ");
    pValues->AddFloat(CAM_SLOT_PLATFORM_BEARING, "PlatformBearing");
    pValues->AddVector(CAM_SLOT_DEBUG_HEAD_POSITION, "DebugHeadPosition");
    pValues->AddVector(CAM_SLOT_DEBUG_HEAD_ORIENTATION, "DebugHeadOrientation");
    pValues->FinishAdding();
    return pValues;
}

}  // namespace rage
