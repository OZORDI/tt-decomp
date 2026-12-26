/**
 * hud_boot_movie.hpp — the two screens that run on the render thread while the game loads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/match/render_thread.hpp"
#include "hud.hpp"

/** What hudBoot and hudLegals have in common, for RunBootMovieFrame. */
struct BootMovie {
    rage::swfCONTEXT* m_pContext;
    bool* m_pIsStopping;
    void* m_hStopEvent;
    void* m_hStoppedEvent;
    const char* m_stoppedLog;
    const char* m_stoppingLog;
};

/** Ends the movie if that was asked for, moves it on and draws it. */
void RunBootMovieFrame(hudFlashBase* screen, const BootMovie& movie);

void StartBootScreen(pongShell* loop);       // @ 0x822BE040
void StartLegalsScreen(pongShell* loop);     // @ 0x822BE180
