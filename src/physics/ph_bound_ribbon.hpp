/**
 * ph_bound_ribbon.hpp — helpers of the ribbon bound: a strip ("road") between two curves.
 * Private to src/physics.
 *
 * Height is measured along a normal of the surface, depth is the opposite.
 */
#pragma once

#include "ph_bound.hpp"
#include "ph_impact_list.hpp"
#include "rage/curve/cv_curve.hpp"

/** Position of node `index` of `level` in the arrays of the box tree. Its children are 2 * index and 2 * index + 1. */
inline int phRibbonNode_Index(int level, int index) {
    return (1 << level) - 2 + index;
}

/** 0 before the start of the edge, 1 past its end, 2 beside it. */
int phLine_SideOfEdge(const phVec4* point, const phVec4* edgeStart, const phVec4* edgeEnd, float* outAlong,
                      float* outLengthSq);  // @ 0x8229F160
