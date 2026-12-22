/**
 * ph_soft_body.hpp — cloth, rope, morph and spring declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {

// ── rage::clothController  [vtable @ 0x82071C40] ─────────────────────────────
struct clothController {
    void**      vtable;           // +0x00

    virtual ~clothController();   // [0] @ 0x823D86C0
};

// ── rage::environmentCloth  [vtable @ 0x82071C34] ────────────────────────────
struct environmentCloth {
    void**      vtable;           // +0x00

    virtual ~environmentCloth();  // [0] @ 0x823D7CE0
};

// ── rage::phClothVerletBehavior  [vtable @ 0x82079010] ───────────────────────
struct phClothVerletBehavior {
    void**      vtable;           // +0x00

    virtual ~phClothVerletBehavior();             // [0] @ 0x82421F20
    virtual void ScalarDtor(int flags);           // [1] @ 0x823D7C50
    virtual void vfn_5();                         // [5] @ 0x82421FD8
    virtual void vfn_6();                         // [6] @ 0x82422160
};

// ── rage::phClothVerletInst  [vtable @ 0x82071BAC] ───────────────────────────
struct phClothVerletInst {
    void**      vtable;           // +0x00

    virtual ~phClothVerletInst(); // [0] @ 0x823D7C90
};

// ── rage::phMorphGeometry  [vtable @ 0x820650F4] ─────────────────────────────
struct phMorphGeometry {
    void**      vtable;           // +0x00

    virtual ~phMorphGeometry();   // [0] @ 0x82345A48
    virtual void vfn_36();        // [36] @ 0x82345D90
};

// ── rage::phRope  [vtable @ 0x820650B0] ──────────────────────────────────────
struct phRope {
    void**      vtable;           // +0x00

    virtual ~phRope();                            // [0] @ 0x82342A38
    virtual void ScalarDtor(int flags);           // [1] @ 0x823433A0
    virtual void vfn_3();                         // [3] @ 0x82342060
    virtual void vfn_5();                         // [5] @ 0x823435D8
    virtual void vfn_6();                         // [6] @ 0x823454A0
    virtual void vfn_8();                         // [8] @ 0x82344AF8
};

// ── rage::phSpringAninmatedAttachment  [vtable @ 0x8206AD20] ─────────────────
// Note: name preserved from RTTI (typo: "Aninmated" is original)
struct phSpringAninmatedAttachment {
    void**      vtable;           // +0x00

    virtual void ScalarDtor(int flags);  // [1] @ 0x82382548
    virtual void vfn_5();                // [5] @ 0x82421B98
};

} // namespace rage
