/**
 * replay_bar.hpp — a bar that shows the course of a replay, for the developers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/**
 * The parts that are shown are green, a mark stands at the present time. The first argument is hudHUD::m_pReplayBar,
 * an object without members. @ 0x82312700
 */
void DrawReplayBar(void* pReplayBar);
