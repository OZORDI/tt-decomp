/**
 * rage_cm_operator_set.cpp — creates operators by the names that machine files use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_cm_operator_set.hpp"

#include "rage_cm_block.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // debug text, compiled out

namespace rage {

/** cmOperatorSet::Register @ 0x82266558 | size: 0x64 */
void cmOperatorSet::Register(const char* pName, const cmOperatorCtorBase* pCtor) {
    m_ctors.Add(pName, pCtor);
}

/** cmOperatorSet::FinishRegistration @ 0x82266410 | size: 0x5C */
void cmOperatorSet::FinishRegistration() {
    m_ctors.Sort();
}

/** cmOperatorSet::Create @ 0x82266470 | size: 0xE8 */
cmOperator* cmOperatorSet::Create(const char* pName, cmBlock* pBlock) {
    const cmOperatorCtorBase* const* const ppCtor = m_ctors.Find(pName);
    if (ppCtor == nullptr || *ppCtor == nullptr) {
        rage_DebugLog("Couldn't create operator named %s", pName);
        return nullptr;
    }

    cmOperator* const pOperator = (*ppCtor)->Create();
    if ((*ppCtor)->HasState()) {
        (pBlock != nullptr ? pBlock->m_operators : m_operators).Append(16) = pOperator;
    }
    return pOperator;
}

/** cmOperatorSet::CreateTunable @ 0x822631D8 | size: 0xA0 */
cmTunable* cmOperatorSet::CreateTunable(int32_t index, const cmValueSet* pTuningSet) {
    cmTunable* const pTunable = new cmTunable;
    pTunable->m_index = index;
    pTunable->m_pTuningSet = pTuningSet;
    pTunable->m_outputType = pTuningSet->GetValue(index)->m_dim;
    return pTunable;
}

/**
 * cmOperatorSet::RegisterAll @ 0x82263278 | size: 0x3198
 *
 * The addresses in the list are those of the Create functions of the ctors.
 */
void cmOperatorSet::RegisterAll() {
    Add<cmEquals>("Equals");                                                                    // @ 0x82266698
    Add<cmGreaterThan>("GreaterThan");                                                          // @ 0x82266730
    Add<cmLessThan>("LessThan");                                                                // @ 0x822667C8
    Add<cmOr>("Or");                                                                            // @ 0x82266860
    Add<cmXor>("Xor");                                                                          // @ 0x822668F8
    Add<cmAnd>("And");                                                                          // @ 0x82266990
    Add<cmNot>("Not");                                                                          // @ 0x82266A28
    Add<cmAdd>("Add");                                                                          // @ 0x82266AB8
    Add<cmSubtract>("Subtract");                                                                // @ 0x82266B50
    Add<cmMultiply>("Multiply");                                                                // @ 0x82266BE8
    Add<cmDivide>("Divide");                                                                    // @ 0x82266C80
    Add<cmModulo>("Modulo");                                                                    // @ 0x82266D18
    Add<cmMax>("Max");                                                                          // @ 0x82266DB0
    Add<cmMin>("Min");                                                                          // @ 0x82266E48
    Add<cmNegate>("Negate");                                                                    // @ 0x82266EE0
    Add<cmSine>("Sine");                                                                        // @ 0x82266F70
    Add<cmArcCosine>("ArcCosine");                                                              // @ 0x82267000
    Add<cmCosine>("Cosine");                                                                    // @ 0x82267090
    Add<cmTangent>("Tangent");                                                                  // @ 0x82267120
    Add<cmArcTangent>("ArcTangent");                                                            // @ 0x822671B0
    Add<cmAbs>("Abs");                                                                          // @ 0x82267248
    Add<cmSign>("Sign");                                                                        // @ 0x822672D8
    Add<cmInverse>("Inverse");                                                                  // @ 0x82267368
    Add<cmLerp>("Lerp");                                                                        // @ 0x822673F8
    Add<cmAngleLerp>("AngleLerp");                                                              // @ 0x82267498
    Add<cmRange>("Range");                                                                      // @ 0x82267538
    Add<cmClamp>("Clamp");                                                                      // @ 0x822675D8
    Add<cmAngleDiff>("AngleDiff");                                                              // @ 0x82267678
    Add<cmAbsAngleDiff>("AbsAngleDiff");                                                        // @ 0x82267710
    Add<cmClampRange>("ClampRange");                                                            // @ 0x822677A8
    Add<cmSlowIn>("SlowIn");                                                                    // @ 0x82267848
    Add<cmSlowOut>("SlowOut");                                                                  // @ 0x822678D8
    Add<cmSlowInOut>("SlowInOut");                                                              // @ 0x82267968
    Add<cmFOV>("FOV");                                                                          // @ 0x822679F8
    Add<cmSqrt>("Sqrt");                                                                        // @ 0x82267A90
    Add<cmPow>("Pow");                                                                          // @ 0x82267B20
    Add<cmNoise>("Noise");                                                                      // @ 0x82267BB8
    Add<cmVectorNoise>("VectorNoise");                                                          // @ 0x82267C30
    Add<cmSphericalNoise>("SphericalNoise");                                                    // @ 0x82267CA8
    Add<cmGNoise>("GNoise");                                                                    // @ 0x82267D20
    Add<cmVectorGNoise>("VectorGNoise");                                                        // @ 0x82267D98
    Add<cmDifferential>("Differential");                                                        // @ 0x82267E10
    AddRefreshable<cmChanged>("Changed");                                                       // @ 0x82267EA0
    AddWorldRefreshable<cmChanged>("WorldChanged");                                             // @ 0x82267F40
    AddRefreshable<cmTurnsOn>("TurnsOn");                                                       // @ 0x82267FE0
    AddWorldRefreshable<cmTurnsOn>("WorldTurnsOn");                                             // @ 0x82268080
    AddRefreshable<cmTurnsOff>("TurnsOff");                                                     // @ 0x82268120
    AddWorldRefreshable<cmTurnsOff>("WorldTurnsOff");                                           // @ 0x822681C0
    AddRefreshable<cmDifferentiate>("Differentiate");                                           // @ 0x82268260
    AddWorldRefreshable<cmDifferentiate>("WorldDifferentiate");                                 // @ 0x822682F8
    AddRefreshable<cmIntegrate>("Integrate");                                                   // @ 0x82268398
    AddWorldRefreshable<cmIntegrate>("WorldIntegrate");                                         // @ 0x82268438
    AddRefreshable<cmIntegrate0>("Integrate0");                                                 // @ 0x822684D8
    AddWorldRefreshable<cmIntegrate0>("WorldIntegrate0");                                       // @ 0x82268570
    AddRefreshable<cmAlarmTimer>("AlarmTimer");                                                 // @ 0x82268608
    AddWorldRefreshable<cmAlarmTimer>("WorldAlarmTimer");                                       // @ 0x822686B0
    AddRefreshable<cmNormalizedTimer>("NormalizedTimer");                                       // @ 0x82268758
    AddWorldRefreshable<cmNormalizedTimer>("WorldNormalizedTimer");                             // @ 0x82268800
    AddRefreshable<cmUnwarpedAlarmTimer>("UnwarpedAlarmTimer");                                 // @ 0x822688A8
    AddWorldRefreshable<cmUnwarpedAlarmTimer>("WorldUnwarpedAlarmTimer");                       // @ 0x82268950
    AddRefreshable<cmUnwarpedNormalizedTimer>("UnwarpedNormalizedTimer");                       // @ 0x822689F8
    AddWorldRefreshable<cmUnwarpedNormalizedTimer>("WorldUnwarpedNormalizedTimer");             // @ 0x82268AA0
    AddRefreshable<cmResettableTimer>("ResettableTimer");                                       // @ 0x82268B48
    AddWorldRefreshable<cmResettableTimer>("WorldResettableTimer");                             // @ 0x82268BF0
    AddRefreshable<cmCapture>("Capture");                                                       // @ 0x82268CA0
    AddWorldRefreshable<cmCapture>("WorldCapture");                                             // @ 0x82268D30
    AddRefreshable<cmMemory>("Memory");                                                         // @ 0x82268DC8
    AddWorldRefreshable<cmMemory>("WorldMemory");                                               // @ 0x82268E68
    Add<cmLocalRestart>("LocalRestart");                                                        // @ 0x82268F08
    Add<cmIf>("If");                                                                            // @ 0x82268F80
    Add<cmCond<2>>("Cond2");                                                                    // @ 0x82269020
    Add<cmCond<3>>("Cond3");                                                                    // @ 0x822690D0
    Add<cmCond<4>>("Cond4");                                                                    // @ 0x82269190
    Add<cmCond<5>>("Cond5");                                                                    // @ 0x82269260
    Add<cmCond<6>>("Cond6");                                                                    // @ 0x82269318
    Add<cmPrint>("Print");                                                                      // @ 0x822693D0
    Add<cmSPrint>("SPrint");                                                                    // @ 0x82269460
    Add<cmDevArg>("DevArg");                                                                    // @ 0x822694F0
    Add<cmDrawVec>("DrawVec");                                                                  // @ 0x82269568
    Add<cmInfo>("Info");                                                                        // @ 0x82269608
    Add<cmLookup<2>>("StdLookup2");                                                             // @ 0x82269680
    Add<cmLookup<3>>("StdLookup3");                                                             // @ 0x82269738
    Add<cmLookup<4>>("StdLookup4");                                                             // @ 0x82269800
    Add<cmLookup<5>>("StdLookup5");                                                             // @ 0x822698D8
    Add<cmLookup<6>>("StdLookup6");                                                             // @ 0x82269990
    Add<cmSwitch<2>>("Switch2");                                                                // @ 0x82269A48
    Add<cmSwitch<3>>("Switch3");                                                                // @ 0x82269B00
    Add<cmSwitch<4>>("Switch4");                                                                // @ 0x82269BC8
    Add<cmSwitch<5>>("Switch5");                                                                // @ 0x82269CA0
    Add<cmSwitch<6>>("Switch6");                                                                // @ 0x82269D58
    Add<cmLinearRemap<2>>("LinearRemap2");                                                      // @ 0x82269E10
    Add<cmLinearRemap<3>>("LinearRemap3");                                                      // @ 0x82269EC0
    Add<cmLinearRemap<4>>("LinearRemap4");                                                      // @ 0x82269F80
    Add<cmLinearRemap<5>>("LinearRemap5");                                                      // @ 0x8226A050
    Add<cmLinearRemap<6>>("LinearRemap6");                                                      // @ 0x8226A108
    Add<cmSmoothRemap<2>>("SmoothRemap2");                                                      // @ 0x8226A1C0
    Add<cmSmoothRemap<3>>("SmoothRemap3");                                                      // @ 0x8226A270
    Add<cmSmoothRemap<4>>("SmoothRemap4");                                                      // @ 0x8226A330
    Add<cmSmoothRemap<5>>("SmoothRemap5");                                                      // @ 0x8226A400
    Add<cmSmoothRemap<6>>("SmoothRemap6");                                                      // @ 0x8226A4B8
    Add<cmGraph>("Graph");                                                                      // @ 0x8226A570
    Add<cmSelectPointerFromArray>("SelectPointerFromArray");                                    // @ 0x8226A608, allocates 0x18 bytes, ours 0x20
    Add<cmIsValid>("IsValid");                                                                  // @ 0x8226A698
    Add<cmVector>("Vector");                                                                    // @ 0x8226A728
    Add<cmVectorToBearing>("VectorToBearing");                                                  // @ 0x8226A7C8
    Add<cmVizVectorRed>("VizVectorRed");                                                        // @ 0x8226A858
    Add<cmVizVectorWhite>("VizVectorWhite");                                                    // @ 0x8226A8E8
    Add<cmVizVectorBlue>("VizVectorBlue");                                                      // @ 0x8226A978
    Add<cmVizVectorSpline>("VizVectorSpline");                                                  // @ 0x8226AA08
    Add<cmX>("X");                                                                              // @ 0x8226AAD8
    Add<cmY>("Y");                                                                              // @ 0x8226AB68
    Add<cmZ>("Z");                                                                              // @ 0x8226ABF8
    Add<cmDot>("Dot");                                                                          // @ 0x8226AC88
    Add<cmCross>("Cross");                                                                      // @ 0x8226AD20
    Add<cmAngle>("Angle");                                                                      // @ 0x8226ADB8
    Add<cmCompMult>("CompMult");                                                                // @ 0x8226AE50
    Add<cmNormal>("Normal");                                                                    // @ 0x8226AEE8
    Add<cmMag>("Mag");                                                                          // @ 0x8226AF78
    Add<cmMag2>("Mag2");                                                                        // @ 0x8226B008
    Add<cmDist>("Dist");                                                                        // @ 0x8226B098
    Add<cmDist2>("Dist2");                                                                      // @ 0x8226B130
    Add<cmRotateX>("RotateX");                                                                  // @ 0x8226B1C8
    Add<cmRotateY>("RotateY");                                                                  // @ 0x8226B260
    Add<cmRotateZ>("RotateZ");                                                                  // @ 0x8226B2F8
    Add<cmScale>("Scale");                                                                      // @ 0x8226B390
    Add<cmFlatDot>("FlatDot");                                                                  // @ 0x8226B428
    Add<cmFlatten>("Flatten");                                                                  // @ 0x8226B4C0
    Add<cmFlatDist>("FlatDist");                                                                // @ 0x8226B550
    Add<cmFlatDist2>("FlatDist2");                                                              // @ 0x8226B5E8
    Add<cmWorldToScreen>("WorldToScreen");                                                      // @ 0x8226B680
    Add<cmScreenToWorld>("ScreenToWorld");                                                      // @ 0x8226B738
    Add<cmLookAtAngles>("LookAtAngles");                                                        // @ 0x8226B7F0
    AddRefreshable<cmMinPauseApproach>("MinPauseApproach");                                     // @ 0x8226B888
    AddWorldRefreshable<cmMinPauseApproach>("WorldMinPauseApproach");                           // @ 0x8226B930
    AddRefreshable<cmMaxPauseApproach>("MaxPauseApproach");                                     // @ 0x8226B9D8
    AddWorldRefreshable<cmMaxPauseApproach>("WorldMaxPauseApproach");                           // @ 0x8226BA80
    AddRefreshable<cmExpandPauseApproach>("ExpandPauseApproach");                               // @ 0x8226BB28
    AddWorldRefreshable<cmExpandPauseApproach>("WorldExpandPauseApproach");                     // @ 0x8226BBD0
    AddRefreshable<cmApproachOperator>("LinearApproach");                                       // @ 0x8226BC78
    AddWorldRefreshable<cmApproachOperator>("WorldLinearApproach");                             // @ 0x8226BD20
    AddRefreshable<cmPowerApproach>("PowerApproach");                                           // @ 0x8226BDC8
    AddWorldRefreshable<cmPowerApproach>("WorldPowerApproach");                                 // @ 0x8226BE70
    AddRefreshable<cmAngleLinearApproach>("AngleLinearApproach");                               // @ 0x8226BF18
    AddRefreshable<cmAnglePowerApproach>("AnglePowerApproach");                                 // @ 0x8226BFC0
    Register("WorldApproach2", new cmWorldApproach2Ctor<cmApproach2, false, cmApproach2::kLinear>);  // @ 0x8226C068
    Register("WorldEIApproach2", new cmWorldApproach2Ctor<cmApproach2, false, cmApproach2::kEaseIn>);  // @ 0x8226C120
    Register("WorldEOApproach2", new cmWorldApproach2Ctor<cmApproach2, false, cmApproach2::kEaseOut>);  // @ 0x8226C1E0
    Register("WorldEIEOApproach2", new cmWorldApproach2Ctor<cmApproach2, false, cmApproach2::kEaseInOut>);  // @ 0x8226C2A0
    Register("WorldApproachAngle2", new cmWorldApproach2Ctor<cmApproach2, true, cmApproach2::kLinear>);  // @ 0x8226C358
    Register("WorldEIApproachAngle2", new cmWorldApproach2Ctor<cmApproach2, true, cmApproach2::kEaseIn>);  // @ 0x8226C418
    Register("WorldEOApproachAngle2", new cmWorldApproach2Ctor<cmApproach2, true, cmApproach2::kEaseOut>);  // @ 0x8226C4D8
    Register("WorldEIEOApproachAngle2", new cmWorldApproach2Ctor<cmApproach2, true, cmApproach2::kEaseInOut>);  // @ 0x8226C598
    Register("Approach2", new cmApproach2Ctor<cmApproach2, false, cmApproach2::kLinear>);       // @ 0x8226C658
    Register("EIApproach2", new cmApproach2Ctor<cmApproach2, false, cmApproach2::kEaseIn>);     // @ 0x8226C710
    Register("EOApproach2", new cmApproach2Ctor<cmApproach2, false, cmApproach2::kEaseOut>);    // @ 0x8226C7C8
    Register("EIEOApproach2", new cmApproach2Ctor<cmApproach2, false, cmApproach2::kEaseInOut>);  // @ 0x8226C880
    Register("ApproachAngle2", new cmApproach2Ctor<cmApproach2, true, cmApproach2::kLinear>);   // @ 0x8226C938
    Register("EIApproachAngle2", new cmApproach2Ctor<cmApproach2, true, cmApproach2::kEaseIn>);  // @ 0x8226C9F0
    Register("EOApproachAngle2", new cmApproach2Ctor<cmApproach2, true, cmApproach2::kEaseOut>);  // @ 0x8226CAA8
    Register("EIEOApproachAngle2", new cmApproach2Ctor<cmApproach2, true, cmApproach2::kEaseInOut>);  // @ 0x8226CB68
    FinishRegistration();
}

}  // namespace rage
