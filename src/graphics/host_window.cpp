/**
 * host_window.cpp — Window and Metal presentation surface of the macOS build
 *
 * Not part of the original game: there the console's Direct3D owns the screen.
 */

#include "graphics/host_window.hpp"
#include "platform/host_ball_test.hpp"
#include "platform/metal_backend.hpp"

/**
 * hostWindow_Update — creates the Metal window, handles SDL2 events and presents
 * a finished frame. The main thread calls this because macOS allows window/event
 * operations only on the main thread.
 */
void hostWindow_Update() {
    hostBallTest_Update();
    metalBackend_Update();
}

/**
 * hostWindow_FinishFrame — any thread: marks the current frame finished so the
 * next hostWindow_Update presents it through Metal.
 */
void hostWindow_FinishFrame() {
    metalBackend_FinishFrame();
}

/** hostWindow_Clear — any thread: clears the next presented frame to black. */
void hostWindow_Clear() {
    metalBackend_SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    metalBackend_RequestClear();
}
