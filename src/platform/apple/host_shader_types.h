/**
 * host_shader_types.h — constants that host_shaders.metal and the renderer share
 * Rockstar Presents Table Tennis
 */
#pragma once

/** For the copies from a render target. */
struct HostCopy {
    int m_offsetX, m_offsetY;    // from a pixel of the destination to the source
    int m_unused[2];
    int m_channels[4];           // for each channel of the destination the part of the colour, or -1
};
