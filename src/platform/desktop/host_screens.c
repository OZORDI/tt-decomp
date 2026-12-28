/**
 * host_screens.c - a host without screens for the online service
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The player signs in with sign_in.txt or with TT_SERVER, TT_GAMERTAG and
 * TT_PASSWORD; see docs/ONLINE.md. He answers invitations on the page of the server.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_screens.h"

#include <SDL2/SDL.h>
#include <stdio.h>

bool hostScreens_ShowSignIn(const hostSignInForm* form, void (*answer)(hostSignInChoice choice, const hostSignInForm* form))
{
    (void)answer;
    if (form->m_message[0] != '\0') {
        fprintf(stderr, "[live] %s\n", form->m_message);
    }
    return false;
}

void hostScreens_ShowInvite(const char* gamertag, void (*answer)(bool isAccepted))
{
    (void)answer;
    fprintf(stderr, "[live] %s invites you to a match: accept it on the page of the server\n", gamertag);
}

bool hostScreens_OpenPage(const char* url)
{
    return SDL_OpenURL(url) == 0;
}

#endif
