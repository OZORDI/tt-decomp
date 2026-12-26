/**
 * pong_blend_shape_controller.hpp - weights of the blend shapes of a face
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

struct AnimSkeleton;
struct gdBTgtBoneName;
namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;

/**
 * The class name is from the messages. Neither function reads the object; it is
 * at pongCreature + 0x100.
 */
struct pongBlendShapeController {
    /**
     * Works out the weight of every blend shape from the pose, then all bone
     * matrices of the skeleton. The weights are dropped: whatever handed them
     * to the model is not in the shipped game. @ 0x820C9340
     */
    void UpdateBlendShape(int playerIndex, AnimSkeleton* skeleton, const rmcDrawable* drawable) const;

    /** How far a bone is turned within its limits, 0 to 1, averaged over the axes. @ 0x820C96A0 */
    float CalcBoneValue(const gdBTgtBoneName* bone, const AnimSkeleton* skeleton) const;
};
