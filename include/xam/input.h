/**
 * input.h - Xbox 360 controller and user imports, implemented for the host
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS                0
#endif
#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED          50
#endif
#ifndef ERROR_INVALID_PARAMETER
#define ERROR_INVALID_PARAMETER      87
#endif
#define ERROR_DEVICE_NOT_CONNECTED   1167
#define ERROR_NOT_LOGGED_ON          1245
#define ERROR_NO_SUCH_USER           1317
#define ERROR_FUNCTION_FAILED        1627

/* ── Controllers ─────────────────────────────────────────────────────────── */

#define XINPUT_GAMEPAD_DPAD_UP          0x0001
#define XINPUT_GAMEPAD_DPAD_DOWN        0x0002
#define XINPUT_GAMEPAD_DPAD_LEFT        0x0004
#define XINPUT_GAMEPAD_DPAD_RIGHT       0x0008
#define XINPUT_GAMEPAD_START            0x0010
#define XINPUT_GAMEPAD_BACK             0x0020
#define XINPUT_GAMEPAD_LEFT_THUMB       0x0040
#define XINPUT_GAMEPAD_RIGHT_THUMB      0x0080
#define XINPUT_GAMEPAD_LEFT_SHOULDER    0x0100
#define XINPUT_GAMEPAD_RIGHT_SHOULDER   0x0200
#define XINPUT_GAMEPAD_A                0x1000
#define XINPUT_GAMEPAD_B                0x2000
#define XINPUT_GAMEPAD_X                0x4000
#define XINPUT_GAMEPAD_Y                0x8000

/**
 * XINPUT_GAMEPAD - Controller state
 * Size: 12 bytes
 */
typedef struct _XINPUT_GAMEPAD {
    uint16_t wButtons;        // Button bitmask
    uint8_t  bLeftTrigger;    // 0-255
    uint8_t  bRightTrigger;   // 0-255
    int16_t  sThumbLX;        // -32768 to 32767
    int16_t  sThumbLY;
    int16_t  sThumbRX;
    int16_t  sThumbRY;
} XINPUT_GAMEPAD;

/**
 * XINPUT_STATE - Complete controller state with packet number
 * Size: 16 bytes
 */
typedef struct _XINPUT_STATE {
    uint32_t       dwPacketNumber;  // Increments when state changes
    XINPUT_GAMEPAD Gamepad;
} XINPUT_STATE;

/**
 * XINPUT_VIBRATION - Rumble motor speeds
 * Size: 4 bytes
 */
typedef struct _XINPUT_VIBRATION {
    uint16_t wLeftMotorSpeed;   // 0-65535 (low frequency, large motor)
    uint16_t wRightMotorSpeed;  // 0-65535 (high frequency, small motor)
} XINPUT_VIBRATION;

uint32_t XamInputGetState(uint32_t dwUserIndex, uint32_t dwFlags, XINPUT_STATE* pState); /* @ 0x825860FC */
/** The game passes 0 for everything but the user and the motors. @ 0x8258610C */
uint32_t XamInputSetState(uint32_t dwUserIndex, uint32_t dwFlags,
                          const XINPUT_VIBRATION* pVibration, uint32_t dwReserved1, uint32_t dwReserved2,
                          uint32_t dwReserved3);

/* ── System ──────────────────────────────────────────────────────────────── */

/** Major version in the top 4 bits, minor in the next 4, then 16 bits of build
 * number and 8 of a fix number. @ 0x825860CC */
uint32_t XamGetSystemVersion(void);
/** A bit of `qwAreas` stands for a group of notifications. NtClose ends it. @ 0x8258611C */
void* XamNotifyCreateListener(uint64_t qwAreas, uint32_t dwMaxVersion);
void* XNotifyCreateListener(uint64_t qwAreas);                                     /* @ 0x825670A8 */
/** Returns 0 if there is no notification. The host has XN_SYS_UI and XN_SYS_SIGNINCHANGED. @ 0x82585F1C */
int32_t XNotifyGetNext(void* hListener, uint32_t dwMsgFilter, uint32_t* pdwId, uint32_t* pParam);

/** Opens the screen of the host's game service. @ 0x8258612C */
uint32_t XamShowSigninUI(uint32_t cPanes, uint32_t dwFlags);
/* The console's other screens. The host has none: all of these fail. */
uint32_t XamShowFriendsUI(uint32_t dwUserIndex);                                   /* @ 0x8258613C */
uint32_t XamShowGamerCardUIForXUID(uint32_t dwUserIndex, uint64_t xuid);           /* @ 0x8258614C */
/** Opens the card of another gamer. The original passes a third argument, 0. */
uint32_t XShowGamerCardUI(uint32_t userIndex, uint64_t xuid);                      /* @ 0x825670C0 */
uint32_t XShowFriendsUI(uint32_t userIndex);                                       /* @ 0x825670B8 */
uint32_t XShowAchievementsUI(uint32_t userIndex);                                  /* @ 0x825670C8 */
uint32_t XShowPlayerReviewUI(uint32_t userIndex, uint64_t xuid);                   /* @ 0x825670D0 */
uint32_t XamShowAchievementsUI(uint32_t dwUserIndex);                              /* @ 0x8258615C */
uint32_t XamShowPlayerReviewUI(uint32_t dwUserIndex, uint64_t xuid);               /* @ 0x8258616C */
uint32_t XamShowDirtyDiscErrorUI(uint32_t dwUserIndex);                            /* @ 0x8258618C */

/* ── Users ───────────────────────────────────────────────────────────────── */

/* User 0 is always signed in: as the player of the host's game service, which counts as Xbox Live, or as the local
 * player "Player 1". Nobody else is. See src/xam/user.c. */

typedef enum _XUSER_SIGNIN_STATE {
    eXUserSigninState_NotSignedIn = 0,
    eXUserSigninState_SignedInLocally = 1,
    eXUserSigninState_SignedInToLive = 2
} XUSER_SIGNIN_STATE;

/** The game asks for the types 3 or 7. The host ignores that. @ 0x8258686C */
uint32_t XamUserGetXUID(uint32_t dwUserIndex, uint32_t dwTypes, uint64_t* pXuid);
uint32_t XamUserGetSigninState(uint32_t dwUserIndex);                              /* @ 0x825867CC */
/** `cchName` counts the terminator. @ 0x8258682C, through 0x8257B198 */
uint32_t XamUserGetName(uint32_t dwUserIndex, char* pchName, uint32_t cchName);
/** Only a player of the game service can have the privileges for matches and talk. @ 0x825867AC */
uint32_t XamUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, int32_t* pfResult);

#ifdef __cplusplus
}
#endif
