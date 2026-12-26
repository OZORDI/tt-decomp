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

#include <atomic>
#include <cstdlib>

#include <SDL.h>
#include <GL/glew.h>
#include <SDL_opengl.h>
#include <stdio.h>

/* ── SDL2 / OpenGL window state (module-local) ────────────────────────────── */
static SDL_Window*   s_pWindow    = NULL;
static SDL_GLContext  s_glContext  = NULL;
static int            s_bSDLInited = 0;
static std::atomic<bool> s_isFrameFinished{false};
static std::atomic<bool> s_mustClear{false};

/** hostWindow_Init — one-shot SDL2 + OpenGL 3.3 context creation. */
static void hostWindow_Init()
{
    if (s_bSDLInited) return;
    s_bSDLInited = 1;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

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
    if (err != GLEW_OK) {
        fprintf(stderr, "glewInit failed: %s\n", glewGetErrorString(err));
        return;
    }

    SDL_GL_SetSwapInterval(1);  /* vsync */
    glViewport(0, 0, 1280, 720);
    fprintf(stdout, "[grc] SDL2 window + OpenGL 3.3 context created (1280x720)\n");
}

/**
 * hostWindow_Update — creates the window, handles its events and shows a finished frame. The main thread calls this:
 * macOS allows events only there, and the OpenGL context is current there.
 */
void hostWindow_Update() {
    hostBallTest_Update();
    hostSoundTest_Update();
    hostWindow_Init();
    if (!s_pWindow) return;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            SDL_DestroyWindow(s_pWindow);
            s_pWindow = NULL;
            SDL_Quit();
            exit(0);
        }
    }

    if (s_isFrameFinished.exchange(false)) {
        if (s_mustClear.exchange(false)) {
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        }
        SDL_GL_SwapWindow(s_pWindow);
    }
}

/**
 * hostWindow_FinishFrame — any thread: the next hostWindow_Update shows the frame. The log tells of the frames 1, 10,
 * 100 and so on.
 */
void hostWindow_FinishFrame() {
    static uint32_t s_frameCount = 0;
    static uint32_t s_nextReport = 1;
    if (++s_frameCount == s_nextReport) {
        fprintf(stderr, "[host] frame %u finished after %u ms\n", s_frameCount, SDL_GetTicks());
        s_nextReport *= 10;
    }
    s_isFrameFinished = true;
}

/** hostWindow_Clear — any thread: the frame that is being made is black. Nothing else draws yet. */
void hostWindow_Clear() {
    s_mustClear = true;
}

#endif
