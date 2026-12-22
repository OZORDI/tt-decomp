/**
 * grc_draw.hpp — Lines and simple shapes, drawn with grcBegin and grcEnd
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/misc/rage_cm_types.hpp"

/** Vertex with the current normal, colour and texture coordinates. @ 0x8214AC78 */
void grcVertex3f(float x, float y, float z);

/** Line between two points. @ 0x82152568 */
void grcDrawLine(const rage::cmVec4& start, const rage::cmVec4& end, uint32_t color);

/** Circle of eleven lines in the plane of two axes. @ 0x82152788 */
void grcDrawCircle(float radius, const rage::cmVec4& center, const rage::cmVec4& axisX, const rage::cmVec4& axisY);

/** Edges of a box around the origin of a matrix, which becomes the world matrix. @ 0x821525F8 */
void grcDrawBox(const rage::cmVec4& size, const rage::cmMatrix34& matrix, uint32_t color);
