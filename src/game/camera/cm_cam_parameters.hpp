/**
 * cm_cam_parameters.hpp — the values that the game gives to the camera machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/misc/rage_cm_value_set.hpp"

/**
 * The names are those that the camera files use. PosZ and NegZ are the two sides of the table, N and F the sides near
 * to and far from the camera.
 */
enum cmCamParameter {
    CAM_PARAM_CAM_TYPE = 0x00,                     // int
    CAM_PARAM_CAM_ASPECT_RATIO_ENABLE = 0x01,      // bool
    CAM_PARAM_CAM_VERTIGO_SHIFT_ENABLE = 0x02,     // bool
    CAM_PARAM_CAMERA_POS_Z = 0x03,                 // bool
    CAM_PARAM_MAIN_CAM_POS_Z = 0x04,               // bool
    CAM_PARAM_CAMERA_RESET = 0x05,                 // bool
    CAM_PARAM_CINE_CAM_ONESHOT = 0x06,             // bool
    CAM_PARAM_TIMEWARP = 0x07,                     // float
    CAM_PARAM_REPLAY_BUFFER_TIME_REMAINING = 0x08, // float
    CAM_PARAM_TOSSING = 0x09,                      // bool
    CAM_PARAM_PLAYER_N_TOSSING = 0x0A,             // bool
    CAM_PARAM_PLAYER_N_MOVE_MODE = 0x0B,           // int
    CAM_PARAM_PLAYER_N_HEIGHT = 0x0C,              // float
    CAM_PARAM_PLAYER_F_MOVE_MODE = 0x0D,           // int
    CAM_PARAM_PLAYER_F_HEIGHT = 0x0E,              // float
    CAM_PARAM_SWING_CAM_TILT = 0x0F,               // float
    CAM_PARAM_SWING_CAM_SIDE_SHIFT_ENABLE = 0x10,  // bool
    CAM_PARAM_SWING_CAM_SIDE_SHIFT_STATE = 0x11,   // bool
    CAM_PARAM_SWING_CAM_SIDE_SHIFT_SERVE = 0x12,   // bool
    CAM_PARAM_SERVICE_CHANGE_POS = 0x13,           // vector
    CAM_PARAM_INLINE_BACKHAND = 0x14,              // bool
    CAM_PARAM_INLINE_NEAR = 0x15,                  // bool
    CAM_PARAM_INLINE_DONE = 0x16,                  // bool
    CAM_PARAM_INLINE_POSITION = 0x17,              // vector
    CAM_PARAM_INLINE_TYPE = 0x18,                  // int
    CAM_PARAM_INLINE_ACTIVE = 0x19,                // bool
    CAM_PARAM_INLINE_TRANS_OUT = 0x1A,             // bool
    CAM_PARAM_INLINE_LOOK_AT = 0x1B,               // vector
    CAM_PARAM_INLINE_FLIP = 0x1C,                  // bool
    CAM_PARAM_RALLY_COUNT = 0x1D,                  // int
    CAM_PARAM_BALL_IN_PLAY = 0x1E,                 // bool
    CAM_PARAM_BALL_POS = 0x1F,                     // vector
    CAM_PARAM_PLAYER_POS_Z_POS = 0x20,             // vector
    CAM_PARAM_PLAYER_POS_Z_POS_END_OF_SHOT = 0x21, // vector
    CAM_PARAM_PLAYER_POS_Z_FACING_DIR = 0x22,      // vector
    CAM_PARAM_PLAYER_PADDLE_POS_Z_POS_END_OF_SHOT = 0x23, // vector
    CAM_PARAM_PLAYER_POS_Z_HEAD_HEIGHT = 0x24,     // float
    CAM_PARAM_PLAYER_NEG_Z_POS = 0x25,             // vector
    CAM_PARAM_PLAYER_NEG_Z_POS_END_OF_SHOT = 0x26, // vector
    CAM_PARAM_PLAYER_NEG_Z_FACING_DIR = 0x27,      // vector
    CAM_PARAM_PLAYER_PADDLE_NEG_Z_POS_END_OF_SHOT = 0x28, // vector
    CAM_PARAM_PLAYER_NEG_Z_HEAD_HEIGHT = 0x29,     // float
    CAM_PARAM_PLAYER_POS_Z_X_NORM = 0x2A,          // float
    CAM_PARAM_PLAYER_POS_Z_Z_NORM = 0x2B,          // float
    CAM_PARAM_PLAYER_NEG_Z_X_NORM = 0x2C,          // float
    CAM_PARAM_PLAYER_NEG_Z_Z_NORM = 0x2D,          // float
    CAM_PARAM_PLAYER_N_POS = 0x2E,                 // vector
    CAM_PARAM_PLAYER_F_POS = 0x2F,                 // vector
    CAM_PARAM_PLAYER_N_X_NORM = 0x30,              // float
    CAM_PARAM_PLAYER_N_Z_NORM = 0x31,              // float
    CAM_PARAM_PLAYER_F_X_NORM = 0x32,              // float
    CAM_PARAM_PLAYER_F_Z_NORM = 0x33,              // float
    CAM_PARAM_PADDLE_POS_Z_POS = 0x34,             // vector
    CAM_PARAM_PADDLE_NEG_Z_POS = 0x35,             // vector
    CAM_PARAM_MOVESTICK_X = 0x36,                  // float
    CAM_PARAM_MOVESTICK_Y = 0x37,                  // float
    CAM_PARAM_LOOKSTICK_X = 0x38,                  // float
    CAM_PARAM_LOOKSTICK_Y = 0x39,                  // float
    CAM_PARAM_DESIRED_CAMERA_POS = 0x3A,           // vector
    CAM_PARAM_CAMERA_RIGHT = 0x3B,                 // vector
    CAM_PARAM_CAMERA_UP = 0x3C,                    // vector
    CAM_PARAM_CAMERA_FORWARD = 0x3D,               // vector
    CAM_PARAM_CAMERA_POS = 0x3E,                   // vector
    CAM_PARAM_CAMERA_LOOK_AT = 0x3F,               // vector
    CAM_PARAM_DEBUG_PAD_STATE = 0x40,              // int
    CAM_PARAM_DEBUG_PAD3_STATE = 0x41,             // int
    CAM_PARAM_DEBUG_PAD3_MOVESTICK = 0x42,         // vector
    CAM_PARAM_DEBUG_PAD3_LOOKSTICK = 0x43,         // vector
    CAM_PARAM_ANIM_ARRAY = 0x44,                   // pointer
    CAM_PARAM_ANIM_TYPE = 0x45,                    // int
    CAM_PARAM_ANIM_SIDE_NEG_Z = 0x46,              // bool
    CAM_PARAM_ANIM_BASE_VECTOR = 0x47,             // vector
    CAM_PARAM_ANIM_BALLPATH_FOR_ORIGIN = 0x48,     // vector
    CAM_PARAM_ANIM_BALLPATH_FOR_BEARING = 0x49,    // float
    CAM_PARAM_TRACKING_TYPE = 0x4A,                // int
    CAM_PARAM_TRACKING_POI_CENTROID = 0x4B,        // vector
    CAM_PARAM_LINE_PARITY_NEG_X = 0x4C,            // bool
    CAM_PARAM_SPECTATOR = 0x4D,                    // bool
    CAM_PARAM_IDEAL_TARGET_POS = 0x4E,             // vector
    CAM_PARAM_SERVE_LOCKED_IN = 0x4F,              // bool
    CAM_PARAM_ANIM_TIME_OFFSET = 0x50,             // float

    CAM_PARAM_COUNT
};

/** @ 0x82175248 */
rage::cmValueSet* cmCreateCamParameters();
