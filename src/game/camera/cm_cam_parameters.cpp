/**
 * cm_cam_parameters.cpp — the values that the game gives to the camera machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_cam_parameters.hpp"

/** cmCreateCamParameters @ 0x82175248 | size: 0xAD8 */
rage::cmValueSet* cmCreateCamParameters() {
    rage::cmValueSet* const pValues = new rage::cmNamedValueSet(CAM_PARAM_COUNT);
    pValues->AddInt(CAM_PARAM_CAM_TYPE, "CamType");
    pValues->AddBool(CAM_PARAM_CAM_ASPECT_RATIO_ENABLE, "CamAspectRatioEnable");
    pValues->AddBool(CAM_PARAM_CAM_VERTIGO_SHIFT_ENABLE, "CamVertigoShiftEnable");
    pValues->AddBool(CAM_PARAM_CAMERA_POS_Z, "CameraPosZ");
    pValues->AddBool(CAM_PARAM_MAIN_CAM_POS_Z, "MainCamPosZ");
    pValues->AddBool(CAM_PARAM_CAMERA_RESET, "CameraReset");
    pValues->AddBool(CAM_PARAM_CINE_CAM_ONESHOT, "CineCamOneshot");
    pValues->AddFloat(CAM_PARAM_TIMEWARP, "Timewarp");
    pValues->AddFloat(CAM_PARAM_REPLAY_BUFFER_TIME_REMAINING, "ReplayBufferTimeRemaining");
    pValues->AddBool(CAM_PARAM_TOSSING, "Tossing");
    pValues->AddBool(CAM_PARAM_PLAYER_N_TOSSING, "PlayerN_Tossing");
    pValues->AddInt(CAM_PARAM_PLAYER_N_MOVE_MODE, "PlayerN_MoveMode");
    pValues->AddFloat(CAM_PARAM_PLAYER_N_HEIGHT, "PlayerN_Height");
    pValues->AddInt(CAM_PARAM_PLAYER_F_MOVE_MODE, "PlayerF_MoveMode");
    pValues->AddFloat(CAM_PARAM_PLAYER_F_HEIGHT, "PlayerF_Height");
    pValues->AddFloat(CAM_PARAM_SWING_CAM_TILT, "SwingCam_Tilt");
    pValues->AddBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_ENABLE, "SwingCam_SideShiftEnable");
    pValues->AddBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_STATE, "SwingCam_SideShiftState");
    pValues->AddBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_SERVE, "SwingCam_SideShiftServe");
    pValues->AddVector(CAM_PARAM_SERVICE_CHANGE_POS, "ServiceChange_Pos");
    pValues->AddBool(CAM_PARAM_INLINE_BACKHAND, "Inline_Backhand");
    pValues->AddBool(CAM_PARAM_INLINE_NEAR, "Inline_Near");
    pValues->AddBool(CAM_PARAM_INLINE_DONE, "Inline_Done");
    pValues->AddVector(CAM_PARAM_INLINE_POSITION, "Inline_Position");
    pValues->AddInt(CAM_PARAM_INLINE_TYPE, "Inline_Type");
    pValues->AddBool(CAM_PARAM_INLINE_ACTIVE, "Inline_Active");
    pValues->AddBool(CAM_PARAM_INLINE_TRANS_OUT, "Inline_TransOut");
    pValues->AddVector(CAM_PARAM_INLINE_LOOK_AT, "Inline_LookAt");
    pValues->AddBool(CAM_PARAM_INLINE_FLIP, "Inline_Flip");
    pValues->AddInt(CAM_PARAM_RALLY_COUNT, "Rally_Count");
    pValues->AddBool(CAM_PARAM_BALL_IN_PLAY, "Ball_InPlay");
    pValues->AddVector(CAM_PARAM_BALL_POS, "BallPos");
    pValues->AddVector(CAM_PARAM_PLAYER_POS_Z_POS, "PlayerPosZPos");
    pValues->AddVector(CAM_PARAM_PLAYER_POS_Z_POS_END_OF_SHOT, "PlayerPosZPosEndOfShot");
    pValues->AddVector(CAM_PARAM_PLAYER_POS_Z_FACING_DIR, "PlayerPosZFacingDir");
    pValues->AddVector(CAM_PARAM_PLAYER_PADDLE_POS_Z_POS_END_OF_SHOT, "PlayerPaddlePosZPosEndOfShot");
    pValues->AddFloat(CAM_PARAM_PLAYER_POS_Z_HEAD_HEIGHT, "PlayerPosZHeadHeight");
    pValues->AddVector(CAM_PARAM_PLAYER_NEG_Z_POS, "PlayerNegZPos");
    pValues->AddVector(CAM_PARAM_PLAYER_NEG_Z_POS_END_OF_SHOT, "PlayerNegZPosEndOfShot");
    pValues->AddVector(CAM_PARAM_PLAYER_NEG_Z_FACING_DIR, "PlayerNegZFacingDir");
    pValues->AddVector(CAM_PARAM_PLAYER_PADDLE_NEG_Z_POS_END_OF_SHOT, "PlayerPaddleNegZPosEndOfShot");
    pValues->AddFloat(CAM_PARAM_PLAYER_NEG_Z_HEAD_HEIGHT, "PlayerNegZHeadHeight");
    pValues->AddFloat(CAM_PARAM_PLAYER_POS_Z_X_NORM, "PlayerPosZ_X_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_POS_Z_Z_NORM, "PlayerPosZ_Z_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_NEG_Z_X_NORM, "PlayerNegZ_X_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_NEG_Z_Z_NORM, "PlayerNegZ_Z_Norm");
    pValues->AddVector(CAM_PARAM_PLAYER_N_POS, "PlayerNPos");
    pValues->AddVector(CAM_PARAM_PLAYER_F_POS, "PlayerFPos");
    pValues->AddFloat(CAM_PARAM_PLAYER_N_X_NORM, "PlayerN_X_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_N_Z_NORM, "PlayerN_Z_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_F_X_NORM, "PlayerF_X_Norm");
    pValues->AddFloat(CAM_PARAM_PLAYER_F_Z_NORM, "PlayerF_Z_Norm");
    pValues->AddVector(CAM_PARAM_PADDLE_POS_Z_POS, "PaddlePosZPos");
    pValues->AddVector(CAM_PARAM_PADDLE_NEG_Z_POS, "PaddleNegZPos");
    pValues->AddFloat(CAM_PARAM_MOVESTICK_X, "MovestickX");
    pValues->AddFloat(CAM_PARAM_MOVESTICK_Y, "MovestickY");
    pValues->AddFloat(CAM_PARAM_LOOKSTICK_X, "LookstickX");
    pValues->AddFloat(CAM_PARAM_LOOKSTICK_Y, "LookstickY");
    pValues->AddVector(CAM_PARAM_DESIRED_CAMERA_POS, "DesiredCameraPos");
    pValues->AddVector(CAM_PARAM_CAMERA_RIGHT, "CameraRight");
    pValues->AddVector(CAM_PARAM_CAMERA_UP, "CameraUp");
    pValues->AddVector(CAM_PARAM_CAMERA_FORWARD, "CameraForward");
    pValues->AddVector(CAM_PARAM_CAMERA_POS, "CameraPos");
    pValues->AddVector(CAM_PARAM_CAMERA_LOOK_AT, "CameraLookAt");
    pValues->AddInt(CAM_PARAM_DEBUG_PAD_STATE, "DebugPadState");
    pValues->AddInt(CAM_PARAM_DEBUG_PAD3_STATE, "DebugPad3State");
    pValues->AddVector(CAM_PARAM_DEBUG_PAD3_MOVESTICK, "DebugPad3Movestick");
    pValues->AddVector(CAM_PARAM_DEBUG_PAD3_LOOKSTICK, "DebugPad3Lookstick");
    pValues->AddPointer(CAM_PARAM_ANIM_ARRAY, "AnimArray");
    pValues->AddInt(CAM_PARAM_ANIM_TYPE, "AnimType");
    pValues->AddBool(CAM_PARAM_ANIM_SIDE_NEG_Z, "AnimSideNegZ");
    pValues->AddVector(CAM_PARAM_ANIM_BASE_VECTOR, "AnimBaseVector");
    pValues->AddVector(CAM_PARAM_ANIM_BALLPATH_FOR_ORIGIN, "AnimBallpathFOROrigin");
    pValues->AddFloat(CAM_PARAM_ANIM_BALLPATH_FOR_BEARING, "AnimBallpathFORBearing");
    pValues->AddInt(CAM_PARAM_TRACKING_TYPE, "TrackingType");
    pValues->AddVector(CAM_PARAM_TRACKING_POI_CENTROID, "TrackingPOICentroid");
    pValues->AddBool(CAM_PARAM_LINE_PARITY_NEG_X, "LineParityNegX");
    pValues->AddBool(CAM_PARAM_SPECTATOR, "Spectator");
    pValues->AddVector(CAM_PARAM_IDEAL_TARGET_POS, "IdealTargetPos");
    pValues->AddBool(CAM_PARAM_SERVE_LOCKED_IN, "ServeLockedIn");
    pValues->AddFloat(CAM_PARAM_ANIM_TIME_OFFSET, "AnimTimeOffset");
    pValues->FinishAdding();
    return pValues;
}
