/**
 * rage_cm_animation.hpp — operators that read an animation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The first port of each is a pointer to the animation (crAnimation). Without one they give zero, or a usual value.
 */
#pragma once

#include "rage_cm_operator_set.hpp"

namespace rage {

/** cmAnimCamPosition — position of the camera; ports: animation, time. vtable @ 0x8203816C */
class cmAnimCamPosition : public cmNaryOperator<2> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // [2]  @ 0x82184FB0
    void RegisterPorts() override;                          // [16] @ 0x82184C50
};

/** cmAnimCamOrientation — angles of the camera; ports: animation, time. vtable @ 0x820381C4 */
class cmAnimCamOrientation : public cmNaryOperator<2> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // [2]  @ 0x82185058
    void RegisterPorts() override;                          // [16] @ 0x82184C50
};

/** cmAnimCamFov — vertical field of view in radians; ports: animation, time. vtable @ 0x8203821C */
class cmAnimCamFov : public cmNaryOperator<2> {
public:
    void EvaluateFloat(float* pOut) override;               // [4]  @ 0x82185140
    void RegisterPorts() override;                          // [16] @ 0x82184C98
};

/** cmAnimCamFStop — aperture of the camera; ports: animation, time. vtable @ 0x82038274 */
class cmAnimCamFStop : public cmNaryOperator<2> {
public:
    void EvaluateFloat(float* pOut) override;               // [4]  @ 0x82185218
    void RegisterPorts() override;                          // [16] @ 0x82184C98
};

/** cmAnimDuration — length of the animation in seconds. vtable @ 0x820382CC */
class cmAnimDuration : public cmNaryOperator<1> {
public:
    void EvaluateFloat(float* pOut) override;               // [4]  @ 0x821852C8
    void RegisterPorts() override;                          // [16] @ 0x82184CD8
};

/** cmAnimBonePosition — position of a bone; ports: animation, bone id, time. vtable @ 0x82038324 */
class cmAnimBonePosition : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // [2]  @ 0x82185320
    void RegisterPorts() override;                          // [16] @ 0x82184D18
};

/** cmAnimBoneOrientation — angles of a bone; ports: animation, bone id, time. vtable @ 0x8203837C */
class cmAnimBoneOrientation : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // [2]  @ 0x821853D8
    void RegisterPorts() override;                          // [16] @ 0x82184D18
};

/** Adds the operators above to a set. @ 0x82184D60 */
void cmRegisterAnimationOperators(cmOperatorSet* pSet);

}  // namespace rage
