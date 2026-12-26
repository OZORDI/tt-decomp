/**
 * host_screens.h - screens of the system that belong to the online service
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. They stand for the guide of the console. The client for the online service (src/xam/live)
 * is the only user. All functions may be called from any thread and return at once; the answers come in another one.
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hostSignInForm {
    char m_server[256];
    char m_gamertag[16];
    char m_password[128];
    char m_message[256];                /* why the player is asked again; or empty */
    bool m_isSignedIn;                  /* only asks what to do with the account */
} hostSignInForm;

typedef enum hostSignInChoice {
    HOST_SIGN_IN_CANCEL,
    HOST_SIGN_IN,
    HOST_SIGN_IN_CREATE,                /* a new account */
    HOST_SIGN_IN_SIGN_OUT,
    HOST_SIGN_IN_OPEN_PAGE              /* friends and leaderboards */
} hostSignInChoice;

/** False if this host has no such screen or no window yet; then `answer` is not called. */
bool hostScreens_ShowSignIn(const hostSignInForm* form, void (*answer)(hostSignInChoice choice, const hostSignInForm* form));

/** Asks for a while whether the player wants to join, without stopping the game. A new question replaces the old one. */
void hostScreens_ShowInvite(const char* gamertag, void (*answer)(bool isAccepted));

/** Opens a page in the browser. */
bool hostScreens_OpenPage(const char* url);

#ifdef __cplusplus
}
#endif
