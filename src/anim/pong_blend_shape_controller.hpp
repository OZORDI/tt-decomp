/**
 * pong_blend_shape_controller.hpp - weights of the blend shapes of a face
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

struct AnimSkeleton;
struct gdBTgtBoneName;

/** What the controller needs to know of a part of the model with blend shapes. */
struct BlendShapeGeometry {
    unsigned char  m_skippedBeforeTargetNames[0x44];  // +0x00  not described here
    const char**   m_targetNames;  // +0x44
    unsigned short m_targetCount;  // +0x48
};

struct BlendShapeModel {
    unsigned char        m_skippedBeforeGeometries[0x88];  // +0x00  not described here
    BlendShapeGeometry** m_geometries;     // +0x88
    unsigned short       m_geometryCount;  // +0x8C
};

/** The drawable of a creature, as far as it is about blend shapes. */
struct BlendShapeDrawable {
    unsigned char     m_skippedBeforeModels[0x80];  // +0x00  not described here
    BlendShapeModel** m_models;       // +0x80
    unsigned short    m_modelCount;   // +0x84
};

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
    void UpdateBlendShape(int playerIndex, AnimSkeleton* skeleton, const BlendShapeDrawable* drawable) const;

    /** How far a bone is turned within its limits, 0 to 1, averaged over the axes. @ 0x820C96A0 */
    float CalcBoneValue(const gdBTgtBoneName* bone, const AnimSkeleton* skeleton) const;
};
