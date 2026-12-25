/**
 * metal_backend.hpp — native macOS Metal rendering backend for the host build
 * Rockstar Presents Table Tennis
 *
 * Replaces the legacy SDL2/OpenGL window and stubbed D3D9 presentation path.
 */
#pragma once

#include <cstdint>

void metalBackend_Init();
void metalBackend_Shutdown();
void metalBackend_Update();          // main thread only: events + CAMetalLayer present
void metalBackend_FinishFrame();     // any thread: signals a frame is ready to present
void metalBackend_MarkFrameReady();  // any thread: signals swap without double-counting
void metalBackend_RequestClear();    // any thread: requests clear on next present
void metalBackend_SetClearColor(float r, float g, float b, float a);
void metalBackend_SetClearDepthStencil(float depth, uint32_t stencil);
void metalBackend_SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height, float minZ, float maxZ);
bool metalBackend_IsInitialized();
uint32_t metalBackend_GetFrameCount();
