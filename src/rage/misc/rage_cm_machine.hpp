/**
 * rage_cm_machine.hpp — vtable sketches of the rage::cm* classes that hold or run operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * None of these classes has been decompiled. The sketches only record which vtable slots a class overrides and where
 * the functions are. They were generated, so they are not valid native layouts: slot [1] is not a destructor, and the
 * explicit vtable field duplicates the compiler's own.
 */
#pragma once

#include <cstdint>

namespace rage {

// ── rage::cmAction  [vtable @ 0x82052224] ──────────────────────────
struct cmAction {
    void**      vtable;           // +0x00
};

// ── rage::cmActionFactory  [vtable @ 0x820522B4] ──────────────────────────
struct cmActionFactory {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmActionFactory();                  // [0] @ 0x82261308
    virtual void ScalarDtor(int flags); // [1] @ 0x822776c8
    virtual void vfn_3();  // [3] @ 0x82277728
};

// ── rage::cmAnimBoneOrientation  [vtable @ 0x8203837C] ──────────────────────────
struct cmAnimBoneOrientation {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateVector();  // [2] @ 0x821853d8 (was vfn_2)
};

// ── rage::cmAnimBonePosition  [vtable @ 0x82038324] ──────────────────────────
struct cmAnimBonePosition {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateVector();  // [2] @ 0x82185320 (was vfn_2)
    virtual void vfn_16();  // [16] @ 0x82184d18
    virtual void vfn_18();  // [18] @ 0x82185ea8
};

// ── rage::cmAnimCamFStop  [vtable @ 0x82038274] ──────────────────────────
struct cmAnimCamFStop {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateFloat();  // [4] @ 0x82185218 (was vfn_4)
};

// ── rage::cmAnimCamFov  [vtable @ 0x8203821C] ──────────────────────────
struct cmAnimCamFov {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateFloat();  // [4] @ 0x82185140 (was vfn_4)
    virtual void vfn_16();  // [16] @ 0x82184c98
};

// ── rage::cmAnimCamOrientation  [vtable @ 0x820381C4] ──────────────────────────
struct cmAnimCamOrientation {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateVector();  // [2] @ 0x82185058 (was vfn_2)
};

// ── rage::cmAnimCamPosition  [vtable @ 0x8203816C] ──────────────────────────
struct cmAnimCamPosition {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmAnimCamPosition();                  // [0] @ 0x8227cba0
    virtual void EvaluateVector();  // [2] @ 0x82184fb0 (was vfn_2)
    virtual void vfn_3();  // [3] @ 0x82184978
    virtual void vfn_4();  // [4] @ 0x82184550
    virtual void vfn_6();  // [6] @ 0x82270f40
    virtual void vfn_7();  // [7] @ 0x82270f58
    virtual void vfn_8();  // [8] @ 0x82270ec0
    virtual void vfn_11();  // [11] @ 0x82270f88
    virtual void vfn_12();  // [12] @ 0x82183bf0
    virtual void vfn_13();  // [13] @ 0x82270fb8
    virtual void vfn_15();  // [15] @ 0x82270b70
    virtual void vfn_16();  // [16] @ 0x82184c50
    virtual void vfn_18();  // [18] @ 0x82185e68
};

// ── rage::cmAnimDuration  [vtable @ 0x820382CC] ──────────────────────────
struct cmAnimDuration {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void EvaluateFloat();  // [4] @ 0x821852c8 (was vfn_4)
    virtual void vfn_16();  // [16] @ 0x82184cd8
    virtual void vfn_18();  // [18] @ 0x82184b58
};

// ── rage::cmBlock  [vtable @ 0x8205678C] ──────────────────────────
struct cmBlock {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmBlock();                  // [0] @ 0x82277190
    virtual void vfn_3();  // [3] @ 0x82277280
};

// ── rage::cmBlockBank  [vtable @ 0x820567C0] ──────────────────────────
struct cmBlockBank {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmBlockBank();                  // [0] @ 0x82277548
};

// ── rage::cmCachedOperator  [vtable @ 0x8205627C] ──────────────────────────
struct cmCachedOperator {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmCachedOperator();                  // [0] @ 0x82271778
    virtual void EvaluatePointer(int flags); // [1] @ 0x82271898 (was ScalarDtor)
    virtual void EvaluateVector();  // [2] @ 0x822718a8 (was vfn_2)
    virtual void EvaluateBool();  // [3] @ 0x82271890 (was vfn_3)
    virtual void EvaluateFloat();  // [4] @ 0x822718a0 (was vfn_4)
};

// ── rage::cmCompiledMachineBank  [vtable @ 0x82037DBC] ──────────────────────────
struct cmCompiledMachineBank {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmCompiledMachineBank();                  // [0] @ 0x8217f208
    virtual void ScalarDtor(int flags); // [1] @ 0x8217f270
};

// ── rage::cmDiffTuningSet  [2 vtables — template/MI] ──────────────────────────
struct cmDiffTuningSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmDiffTuningSet();                  // [0] @ 0x821792d0
    virtual void ScalarDtor(int flags); // [1] @ 0x821792b8
    virtual void vfn_2();  // [2] @ 0x821792b0
};

// ── rage::cmGang  [vtable @ 0x82056338] ──────────────────────────
struct cmGang {
    void**      vtable;           // +0x00
};

// ── rage::cmMachine  [vtable @ 0x82056304] ──────────────────────────
struct cmMachine {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmMachine();                  // [0] @ 0x82272728
};

// ── rage::cmMachineBank  [vtable @ 0x8205636C] ──────────────────────────
struct cmMachineBank {
    void**      vtable;           // +0x00
};

// ── rage::cmMetafileTuningSet  [2 vtables — template/MI] ──────────────────────────
struct cmMetafileTuningSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmMetafileTuningSet();                  // [0] @ 0x821792c8
    virtual void ScalarDtor(int flags); // [1] @ 0x82276090
    virtual void vfn_3();  // [3] @ 0x82276c20
    virtual void vfn_4();  // [4] @ 0x82275770
    virtual void vfn_5();  // [5] @ 0x82275800
    virtual void vfn_6();  // [6] @ 0x82275890
    virtual void vfn_7();  // [7] @ 0x82275920
    virtual void vfn_8();  // [8] @ 0x822759b0
    virtual void vfn_10();  // [10] @ 0x82276a78
};

// ── rage::cmMotorPlant  [vtable @ 0x82056AB4] ──────────────────────────
struct cmMotorPlant {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmMotorPlant();                  // [0] @ 0x82279d40
    virtual void ScalarDtor(int flags); // [1] @ 0x82279db0
    virtual void vfn_3();  // [3] @ 0x82279d98
};

// ── rage::cmOperatorSet  [vtable @ 0x82053060] ──────────────────────────
struct cmOperatorSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmOperatorSet();                  // [0] @ 0x82263098
};

// ── rage::cmReporter  [vtable @ 0x8205640C] ──────────────────────────
struct cmReporter {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmReporter();                  // [0] @ 0x82273990
    virtual void ScalarDtor(int flags); // [1] @ 0x82273a08
    virtual void vfn_2();  // [2] @ 0x82273e68
};

// ── rage::cmSampleCamActions::H_SmoothLookAt_LimitedTilt  [vtable @ 0x820378B4] ──────────────────────────
struct H_SmoothLookAt_LimitedTilt {
    void**      vtable;           // +0x00
};

// ── rage::cmSampleCamActions::P_VelocityFollow  [vtable @ 0x8203786C] ──────────────────────────
struct P_VelocityFollow {
    void**      vtable;           // +0x00
};

} // namespace rage::cmSampleCamActions

namespace rage {

// ── rage::cmSampleCamConfigurationState  [vtable @ 0x82037DD4] ──────────────────────────
struct cmSampleCamConfigurationState {
    void**      vtable;           // +0x00
};

// ── rage::cmSampleCamMachineBank  [vtable @ 0x82036514] ──────────────────────────
struct cmSampleCamMachineBank {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmSampleCamMachineBank();                  // [0] @ 0x8216dcb8
    virtual void ScalarDtor(int flags); // [1] @ 0x82184a50
    virtual void vfn_3();  // [3] @ 0x82273788
};

// ── rage::cmSampleCamMotorPlant  [vtable @ 0x82037DE4] ──────────────────────────
struct cmSampleCamMotorPlant {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmSampleCamMotorPlant();                  // [0] @ 0x82182d50
    virtual void ScalarDtor(int flags); // [1] @ 0x82182f70
    virtual void vfn_2();  // [2] @ 0x82182de8
    virtual void vfn_3();  // [3] @ 0x82182ea8
    virtual void vfn_4();  // [4] @ 0x82183430
    virtual void vfn_5();  // [5] @ 0x821835a0
    virtual void vfn_6();  // [6] @ 0x821839d8
};

// ── rage::cmSimple  [vtable @ 0x820562D0] ──────────────────────────
struct cmSimple {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmSimple();                  // [0] @ 0x82273578
    virtual void vfn_3();  // [3] @ 0x822731d8
    virtual void vfn_4();  // [4] @ 0x822772a0
    virtual void vfn_5();  // [5] @ 0x82273238
    virtual void vfn_6();  // [6] @ 0x822732d8
    virtual void vfn_7();  // [7] @ 0x82273350
    virtual void vfn_9();  // [9] @ 0x822733a8
    virtual void vfn_10();  // [10] @ 0x82273448
};

// ── rage::cmSimpleAction  [vtable @ 0x8205226C] ──────────────────────────
struct cmSimpleAction {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual void vfn_3();  // [3] @ 0x822612a8
    virtual void vfn_5();  // [5] @ 0x822612f0
    virtual void vfn_6();  // [6] @ 0x82261290
};

// ── rage::cmTuningSet  [vtable @ 0x82056758] ──────────────────────────
struct cmTuningSet {
    void**      vtable;           // +0x00

    // ── virtual methods ──
    virtual ~cmTuningSet();                  // [0] @ 0x82276030
};

}  // namespace rage
