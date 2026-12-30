/**
 * host_window.cpp — Window and OpenGL context of the PC build
 *
 * Not part of the original game: there the console's Direct3D owns the screen.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_window.hpp"
#include "platform/host_ball_test.hpp"
#include "platform/host_sound_test.hpp"

#include "platform/opengl/gl_objects.hpp"

#include <cstdlib>
#include <mutex>

#include <SDL.h>
#include <stdio.h>

/* ── SDL2 / OpenGL window state (module-local) ────────────────────────────── */
static SDL_Window*   s_pWindow    = NULL;
static SDL_GLContext  s_glContext  = NULL;
static std::once_flag s_wasInited;

/** hostWindow_Init — one-shot SDL2 + OpenGL 4.5 context creation. The context is left to the thread that draws. */
static void hostWindow_Init()
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    s_pWindow = SDL_CreateWindow(
        "Rockstar Table Tennis",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 720,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);

    if (!s_pWindow) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return;
    }

    s_glContext = SDL_GL_CreateContext(s_pWindow);
    if (!s_glContext) {
        fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        return;
    }

    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK && err != GLEW_ERROR_NO_GLX_DISPLAY) {   /* the second one: Wayland, without GLX */
        fprintf(stderr, "glewInit failed: %s\n", glewGetErrorString(err));
        SDL_GL_DeleteContext(s_glContext);
        s_glContext = NULL;
        return;
    }

    SDL_GL_SetSwapInterval(1);  /* vsync */
    SDL_GL_MakeCurrent(s_pWindow, NULL);
}

bool opengl::MakeCurrent() {
    std::call_once(s_wasInited, hostWindow_Init);
    return s_glContext != NULL && SDL_GL_MakeCurrent(s_pWindow, s_glContext) == 0;
}

void opengl::ReleaseCurrent() {
    SDL_GL_MakeCurrent(s_pWindow, NULL);
}

void opengl::GetWindowSize(int& width, int& height) {
    SDL_GL_GetDrawableSize(s_pWindow, &width, &height);
}

void opengl::SwapWindow() {
    SDL_GL_SwapWindow(s_pWindow);
}

double opengl::GetRefreshRate() {
    constexpr int kUsualRate = 60;
    SDL_DisplayMode mode;
    if (s_pWindow == NULL || SDL_GetWindowDisplayMode(s_pWindow, &mode) != 0 || mode.refresh_rate == 0) {
        return kUsualRate;
    }
    return mode.refresh_rate;
}

/** hostWindow_Update — creates the window and handles its events. The main thread calls this: macOS allows events only there. */
void hostWindow_Update() {
    hostBallTest_Update();
    hostSoundTest_Update();
    std::call_once(s_wasInited, hostWindow_Init);
    if (!s_pWindow) return;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            exit(0);
        }
    }
}

/** hostWindow_FinishFrame — any thread. The log tells of the frames 1, 10, 100 and so on. */
void hostWindow_FinishFrame() {
    static uint32_t s_frameCount = 0;
    static uint32_t s_nextReport = 1;
    if (++s_frameCount == s_nextReport) {
        fprintf(stderr, "[host] frame %u finished after %u ms\n", s_frameCount, SDL_GetTicks());
        s_nextReport *= 10;
    }
}

/** hostWindow_Clear — the renderer clears the picture itself. */
void hostWindow_Clear() {}

#endif
