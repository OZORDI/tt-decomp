/**
 * ph_joints.cpp — rage::phJoint and its one- and three-axis subclasses.
 *
 * Joints are guest objects read through the partial layouts below. The class
 * declarations in ph_constraints.hpp disagree with the code about several
 * field types and argument lists, so only GetMotorData is a member here.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

/** A vector pair passed between the joint solver methods. */
struct phVectorPair {
    phVec4 m_vector[2];
};

/** The parts of a connected body that a joint reads. */
struct phJointBodyLayout {
    uint8_t m_unk00[0x90];
    phVec4  m_rotation[3];   // +0x90   the body's axes are the columns
    phVec4  m_position;      // +0xC0
    uint8_t m_unkD0[0x240];
    phVec4  m_unk310[3];     // +0x310
    uint8_t m_unk340[0x10];
    phVec4  m_unk350[3];     // +0x350
};
PH_CHECK_OFFSET(phJointBodyLayout, m_unk310, 0x310);
PH_CHECK_OFFSET(phJointBodyLayout, m_unk350, 0x350);

struct phJointLayout {
    uint32_t m_pVtable;       // +0x00
    uint8_t  m_unk04[0x0C];
    float    m_unk10;         // +0x10
    uint32_t m_unk14;         // +0x14
    uint32_t m_pBodyA;        // +0x18
    uint32_t m_pBodyB;        // +0x1C
    uint8_t  m_type;          // +0x20   0: one axis, 1: three axes. Not set by the base constructor
    uint8_t  m_unk21[0x0F];
    uint8_t  m_unk30[0x200];  // +0x30   cleared by the base constructor
};
PH_CHECK_OFFSET(phJointLayout, m_unk30, 0x30);

struct phJoint1DofLayout {
    phJointLayout m_base;
    uint8_t m_motorData[0xA0];  // +0x230
    float   m_minLimit0;        // +0x2D0
    float   m_maxLimit0;        // +0x2D4
    float   m_minLimit1;        // +0x2D8
    float   m_maxLimit1;        // +0x2DC
    uint8_t m_unk2E0[0x30];
    float   m_unk310;           // +0x310
    float   m_unk314;           // +0x314
    float   m_unk318;           // +0x318
    float   m_unk31C;           // +0x31C
    float   m_maxUnk320;        // +0x320
    float   m_minUnk324;        // +0x324
};
PH_CHECK_OFFSET(phJoint1DofLayout, m_minLimit0, 0x2D0);
PH_CHECK_OFFSET(phJoint1DofLayout, m_minUnk324, 0x324);

struct phJoint3DofLayout {
    phJointLayout m_base;
    phVec4  m_anchorA;           // +0x230  joint position in body A
    phMat44 m_frameA;            // +0x240  joint axes in body A, as columns
    phVec4  m_anchorB;           // +0x280  the same for body B
    phMat44 m_frameB;            // +0x290
    float   m_limit2D0[4];       // +0x2D0
    float   m_limit2E0[2];       // +0x2E0
    uint8_t m_unk2E8;            // +0x2E8
    uint8_t m_hasLimit2E0;       // +0x2E9
    uint8_t m_unk2EA[2];         // +0x2EA
    float   m_unk2EC[4];         // +0x2EC
    float   m_unk2FC;            // +0x2FC
    float   m_unk300;            // +0x300
    float   m_axisAngle;         // +0x304  angle between the third axes of the two frames
    float   m_unk308;            // +0x308
    uint8_t m_unk30C[4];
    float   m_unk310[3];         // +0x310
    uint8_t m_unk31C[4];
    float   m_unk320[3];         // +0x320
    uint8_t m_unk32C[4];
    phVec4  m_unk330;            // +0x330
    phVec4  m_unk340;            // +0x340
    float   m_maxUnk350[3];      // +0x350
    uint8_t m_unk35C[4];
    float   m_minUnk360[3];      // +0x360
    uint8_t m_unk36C[4];
    phVec4  m_crossAxis;         // +0x370  normal to both third axes
    phVec4  m_midAxis;           // +0x380  half way between them
    phVec4  m_sideAxis;          // +0x390  m_midAxis x m_crossAxis
    float   m_midAxisScale;      // +0x3A0  2 / |sum of the third axes|
    uint8_t m_unk3A4[0x0C];
    phMat44 m_worldFrameA;       // +0x3B0
    uint8_t m_unk3F0[0x294];
    float   m_crossResponse;     // +0x684
    float   m_midResponse;       // +0x688
};
PH_CHECK_OFFSET(phJoint3DofLayout, m_frameB, 0x290);
PH_CHECK_OFFSET(phJoint3DofLayout, m_axisAngle, 0x304);
PH_CHECK_OFFSET(phJoint3DofLayout, m_crossAxis, 0x370);
PH_CHECK_OFFSET(phJoint3DofLayout, m_worldFrameA, 0x3B0);
PH_CHECK_OFFSET(phJoint3DofLayout, m_crossResponse, 0x684);

static const float kNoLimit = 3.40282347e+38f;  // @ 0x82079AD8, FLT_MAX

/** Runs `constructor` on each element of an array. @ 0x820C0170, in ph_helpers.cpp */
void rage_ConstructArray(void* elements, int stride, int count, void* constructor);

// ── Frames ──────────────────────────────────────────────────────────────────

/** (row0 . v, row1 . v, row2 . v), with x repeated in w. */
static phVec4 TransformByRows(const phVec4* rows, const phVec4& v) {
    const float x = phDot3(rows[0], v);
    return {x, phDot3(rows[1], v), phDot3(rows[2], v), x};
}

/**
 * Matrix_MultiplyColumns @ 0x820C3BC8 | size: 0xA4
 * matrix = matrix * right, for matrices whose axes are columns. The fourth
 * row stays; the w of the others receives the old x, as in the original.
 */
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right) {
    for (int i = 0; i < 3; i++) {
        const phVec4 row = matrix->row[i];
        matrix->row[i] = {
            row.x * right->row[0].x + row.y * right->row[1].x + row.z * right->row[2].x,
            row.x * right->row[0].y + row.y * right->row[1].y + row.z * right->row[2].y,
            row.x * right->row[0].z + row.y * right->row[1].z + row.z * right->row[2].z,
            row.x,
        };
    }
}

/**
 * Vector_GetPerpendicular @ 0x8225B128 | size: 0xDC
 * A unit vector at right angles to `axis`. w of the output is only scaled.
 */
void Vector_GetPerpendicular(const phVec4* axis, phVec4* out) {
    const float x = axis->x, y = axis->y, z = axis->z;
    if (!(x > 0.5f) && !(x < -0.5f) && !(y > 0.5f) && !(y < -0.5f)) {
        *out = {0.0f, z, -y, out->w};
    } else {
        *out = {y, -x, 0.0f, out->w};
    }
    *out = phNormalize3(*out);
}

/**
 * Vector_GetPerpendicularPair @ 0x8225AFF8 | size: 0x12C
 * As above, and a second unit vector: axis x first. The original returns `axis`.
 */
void Vector_GetPerpendicularPair(const phVec4* axis, phVec4* outFirst, phVec4* outSecond) {
    Vector_GetPerpendicular(axis, outFirst);
    *outSecond = phNormalize3(phCross3(*axis, *outFirst));
}

/** Expresses a world point and world axes (columns of `frame`) in a body. */
static void SetBodyFrame(const phJointBodyLayout* body, const phVec4& point, const phMat44& frame, phVec4* outAnchor,
                         phMat44* outFrame) {
    const phVec4* r = body->m_rotation;
    const phVec4& position = body->m_position;
    const phMat44 inverse = {{{r[0].x, r[1].x, r[2].x, position.x},
                              {r[0].y, r[1].y, r[2].y, position.y},
                              {r[0].z, r[1].z, r[2].z, position.z},
                              position}};
    *outAnchor = TransformByRows(inverse.row, point - position);
    *outFrame = inverse;
    Matrix_MultiplyColumns(outFrame, &frame);
}

/**
 * phJoint3Dof_SetFrames @ 0x82251388 | size: 0x28C (was phJoint_1388)
 * Joins two bodies at a world point, with the joint axes given in world space.
 */
void phJoint3Dof_SetFrames(void* self, const phVec4* point, const phVec4* third, const phVec4* first,
                           const phVec4* second, void* bodyA, void* bodyB) {
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    joint->m_base.m_pBodyA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bodyA));
    joint->m_base.m_pBodyB = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bodyB));

    const phMat44 frame = {{{first->x, second->x, third->x, 0.0f},
                            {first->y, second->y, third->y, 0.0f},
                            {first->z, second->z, third->z, 0.0f},
                            {0.0f, 0.0f, 0.0f, 0.0f}}};
    SetBodyFrame(phLayout<phJointBodyLayout>(bodyA), *point, frame, &joint->m_anchorA, &joint->m_frameA);
    SetBodyFrame(phLayout<phJointBodyLayout>(bodyB), *point, frame, &joint->m_anchorB, &joint->m_frameB);
    joint->m_crossResponse = kNoLimit;
    joint->m_midResponse = kNoLimit;
}

/**
 * phJoint3Dof_SetAxis, slot 13 @ 0x82251200 | size: 0x64 (was SetLimitAtIndex)
 * As above with only the third axis given.
 */
void phJoint3Dof_SetAxis(void* self, const phVec4* point, const phVec4* axis, void* bodyA, void* bodyB) {
    phVec4 first = phSplat(0.0f), second;  // w of `first` is not set in the original and has no effect
    Vector_GetPerpendicularPair(axis, &first, &second);
    phJoint3Dof_SetFrames(self, point, axis, &first, &second, bodyA, bodyB);
}

/**
 * phJoint3Dof_UpdateAxes @ 0x82251618 | size: 0x2A4 (was phJoint_PreSyncState)
 * Recomputes the world frame and the axes derived from the third axes of the
 * two bodies' frames. Returns the angle between those.
 */
float phJoint3Dof_UpdateAxes(void* self) {
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    const phJointBodyLayout* bodyA = phGuestPtr<const phJointBodyLayout>(joint->m_base.m_pBodyA);
    const phJointBodyLayout* bodyB = phGuestPtr<const phJointBodyLayout>(joint->m_base.m_pBodyB);

    phMat44& world = joint->m_worldFrameA;
    world = {{bodyA->m_rotation[0], bodyA->m_rotation[1], bodyA->m_rotation[2], bodyA->m_position}};
    Matrix_MultiplyColumns(&world, &joint->m_frameA);

    // w is not set in the original; it only reaches w of the stored axes.
    const phVec4 axisA = {world.row[0].z, world.row[1].z, world.row[2].z, 0.0f};
    const phMat44& frameB = joint->m_frameB;
    const phVec4 axisB =
        TransformByRows(bodyB->m_rotation, {frameB.row[0].z, frameB.row[1].z, frameB.row[2].z, 0.0f});

    joint->m_crossAxis = phCross3(axisA, axisB);
    const float sineSq = phDot3(joint->m_crossAxis, joint->m_crossAxis);
    float sumLength = 0.0f;
    if (sineSq == 0.0f) {
        joint->m_axisAngle = 0.0f;
        Vector_GetPerpendicular(&axisA, &joint->m_crossAxis);
    } else {
        const float sine = sqrtf(sineSq);
        joint->m_crossAxis = joint->m_crossAxis * (1.0f / sine);
        joint->m_axisAngle = atan2f(sine, phDot3(axisA, axisB));
        joint->m_midAxis = axisA + axisB;
        sumLength = sqrtf(phDot3(joint->m_midAxis, joint->m_midAxis));
    }

    if (sumLength == 0.0f) {
        // Parallel or exactly opposite.
        joint->m_midAxis = axisA;
        joint->m_midAxisScale = 1.0f;
    } else {
        joint->m_midAxisScale = 2.0f / sumLength;
        joint->m_midAxis = joint->m_midAxis * (joint->m_midAxisScale * 0.5f);
    }
    joint->m_sideAxis = phCross3(joint->m_midAxis, joint->m_crossAxis);
    return joint->m_axisAngle;
}

// ── Responses ───────────────────────────────────────────────────────────────

/** Fills `scratch` through virtual slot `Slot` and adds it to `inOut`. */
template <int Slot> static void AddSlotResult(void* self, const phVectorPair* in, phVectorPair* inOut) {
    phVectorPair scratch;
    phGuestVCall<Slot, void, const phVectorPair*, phVectorPair*>(self, in, &scratch);
    inOut->m_vector[0] = inOut->m_vector[0] + scratch.m_vector[0];
    inOut->m_vector[1] = inOut->m_vector[1] + scratch.m_vector[1];
}

/** Slot 25: adds the result of slot 24. @ 0x82254D28 | size: 0x68 (was AccumulateForces) */
void phJoint3Dof_AddSlot24(void* self, const phVectorPair* in, phVectorPair* inOut) {
    AddSlotResult<24>(self, in, inOut);
}

/** Slot 26: adds the result of slot 23. @ 0x82254D90 | size: 0x68 (was AccumulateTorques) */
void phJoint3Dof_AddSlot23(void* self, const phVectorPair* in, phVectorPair* inOut) {
    AddSlotResult<23>(self, in, inOut);
}

/** Slot 29: adds the result of slot 28. @ 0x822550F8 | size: 0x68 (was GetLowerLimit) */
void phJoint3Dof_AddSlot28(void* self, const phVectorPair* in, phVectorPair* inOut) {
    AddSlotResult<28>(self, in, inOut);
}

/** Slot 30: adds the result of slot 27. @ 0x82255160 | size: 0x68 (was GetUpperLimit) */
void phJoint3Dof_AddSlot27(void* self, const phVectorPair* in, phVectorPair* inOut) {
    AddSlotResult<27>(self, in, inOut);
}

/**
 * phJoint_GetAxisResponse @ 0x8225AE38 | size: 0x1C0 (was phJoint1Dof_AE38)
 *
 * With U(v) = (body +0x310 * v, body +0x350 * v), combines U of the axis for
 * both bodies with slots 27 and 29 and returns the part along the axis. The
 * physical meaning of the two matrices is not established.
 */
float phJoint_GetAxisResponse(void* self, const phVec4* axis) {
    const phJointLayout* joint = phLayout<phJointLayout>(self);
    const phJointBodyLayout* bodyA = phGuestPtr<const phJointBodyLayout>(joint->m_pBodyA);
    const phJointBodyLayout* bodyB = phGuestPtr<const phJointBodyLayout>(joint->m_pBodyB);

    phVectorPair fromB = {{TransformByRows(bodyB->m_unk310, *axis), TransformByRows(bodyB->m_unk350, *axis)}};
    const phVec4 zero = phSplat(0.0f);
    const phVectorPair minusA = {
        {zero - TransformByRows(bodyA->m_unk310, *axis), zero - TransformByRows(bodyA->m_unk350, *axis)}};

    phVectorPair slot27;
    phGuestVCall<27, void, const phVectorPair*, phVectorPair*>(self, &fromB, &slot27);
    phGuestVCall<29, void, const phVectorPair*, phVectorPair*>(self, &minusA, &fromB);
    return phDot3(*axis, fromB.m_vector[0] - (minusA.m_vector[0] + slot27.m_vector[0]));
}

/** Slot 31: updates the axes and their responses. @ 0x82253920 | size: 0x88 (was SetLimits) */
void phJoint3Dof_UpdateResponses(void* self) {
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    phJoint3Dof_UpdateAxes(self);
    joint->m_midResponse = joint->m_midAxisScale * phJoint_GetAxisResponse(self, &joint->m_midAxis);
    const float cross = phJoint_GetAxisResponse(self, &joint->m_crossAxis);
    const float side = phJoint_GetAxisResponse(self, &joint->m_sideAxis);
    joint->m_crossResponse = sqrtf((side * side + cross * cross) * 0.5f);  // @ 0x8202D10C
}

// ── State ───────────────────────────────────────────────────────────────────

/** Slot 14. FLT_MAX in `limit2E0` means none. @ 0x82251268 | size: 0x40 (was SetDampingAndStiffness) */
void phJoint3Dof_SetLimits(void* self, float limit2D0, float limit2E0) {
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    for (float& limit : joint->m_limit2D0) {
        limit = limit2D0;
    }
    joint->m_limit2E0[0] = limit2E0;
    joint->m_limit2E0[1] = limit2E0;
    joint->m_unk2E8 = 0;
    joint->m_hasLimit2E0 = limit2E0 != kNoLimit;
}

/** Slot 17. @ 0x82255340 | size: 0x74 (was ComputeJacobian) */
void phJoint3Dof_ClearState(void* self) {
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    joint->m_unk2FC = 0.0f;
    joint->m_unk300 = 0.0f;
    memset(joint->m_base.m_unk30 + 0x180, 0, 0x40);  // +0x1B0 .. +0x1EF
    memset(joint->m_base.m_unk30 + 0x1E0, 0, 0x20);  // +0x210 .. +0x22F
}

/** Slot 15. @ 0x82126CF8 | size: 0x8 */
void* rage::phJoint1Dof::GetMotorData() {
    return phLayout<phJoint1DofLayout>(this)->m_motorData;
}

// ── Constructors ────────────────────────────────────────────────────────────

/** @ 0x8225ABE8 | size: 0x9C. The vtable is that of the abstract base. */
void phJoint_Constructor(void* self) {
    phJointLayout* joint = phLayout<phJointLayout>(self);
    joint->m_pVtable = 0x8204FE9C;
    joint->m_unk10 = 0.0f;
    joint->m_unk14 = 0;
    joint->m_pBodyA = 0;
    joint->m_pBodyB = 0;
    memset(joint->m_unk30, 0, sizeof(joint->m_unk30));
}

/** @ 0x82126D00 | size: 0x98 */
void phJoint1Dof_Constructor(void* self) {
    phJoint_Constructor(self);
    phJoint1DofLayout* joint = phLayout<phJoint1DofLayout>(self);
    joint->m_base.m_pVtable = 0x8203315C;
    joint->m_base.m_type = 0;
    joint->m_minLimit0 = -kNoLimit;
    joint->m_maxLimit0 = kNoLimit;
    joint->m_minLimit1 = -kNoLimit;
    joint->m_maxLimit1 = kNoLimit;
    joint->m_unk310 = 200.0f;
    joint->m_unk314 = 10.0f;
    joint->m_unk318 = 0.0f;
    joint->m_unk31C = 0.0f;
    joint->m_maxUnk320 = 1.0e8f;
    joint->m_minUnk324 = -1.0e8f;
}

/** @ 0x82126D98 | size: 0x108 */
void phJoint3Dof_Constructor(void* self) {
    phJoint_Constructor(self);
    phJoint3DofLayout* joint = phLayout<phJoint3DofLayout>(self);
    joint->m_base.m_pVtable = 0x820331EC;
    joint->m_base.m_type = 1;
    for (float& limit : joint->m_limit2D0) {
        limit = kNoLimit;
    }
    joint->m_limit2E0[0] = kNoLimit;
    joint->m_limit2E0[1] = kNoLimit;
    joint->m_unk2E8 = 0;
    joint->m_hasLimit2E0 = 0;
    joint->m_unk2EA[0] = 0;
    joint->m_unk2EA[1] = 0;
    for (float& value : joint->m_unk2EC) {
        value = kNoLimit;
    }
    joint->m_unk2FC = 0.0f;
    joint->m_unk300 = 0.0f;
    joint->m_axisAngle = 0.0f;
    joint->m_unk308 = 0.0f;
    joint->m_midAxisScale = 0.0f;
    for (int i = 0; i < 3; i++) {
        joint->m_unk310[i] = 200.0f;
        joint->m_unk320[i] = 10.0f;
        joint->m_maxUnk350[i] = 1.0e8f;
        joint->m_minUnk360[i] = -1.0e8f;
    }
    joint->m_unk330 = phSplat(0.0f);
    joint->m_unk340 = phSplat(0.0f);
}

// ── Containers named after joints ───────────────────────────────────────────

/** Element of the next object's arrays. @ 0x8225E3F0 | size: 0x18 */
static void ChainElement_Constructor(void* element) {
    memset(static_cast<uint8_t*>(element) + 0x80, 0, 0x10);
}

/**
 * phJointChain_Constructor @ 0x8225DD70 | size: 0x74
 *
 * 16 lists of 20 elements of 0x90 bytes, each list followed by a word,
 * presumably its count. The class name
 * comes from an earlier pass and is not confirmed.
 */
void phJointChain_Constructor(void* self) {
    uint8_t* chain = static_cast<uint8_t*>(self);
    *reinterpret_cast<uint32_t*>(chain) = 0x82050078;
    for (int i = 0; i < 16; i++) {
        uint8_t* list = chain + 0x8C + i * 0xBC8;
        rage_ConstructArray(list, 0x90, 20, reinterpret_cast<void*>(ChainElement_Constructor));
        *reinterpret_cast<uint32_t*>(list + 0xB40) = 0;
    }
    *reinterpret_cast<uint32_t*>(chain + 0xBC88) = 0;
    chain[4] = 0;
}

/** Up to eight 0x40-byte entries. Not a joint; its class is not known. */
struct EntryBlock {
    struct Entry {
        phVec4  m_unk00;      // +0x00
        phVec4  m_unk10;      // +0x10
        phVec4  m_unk20;      // +0x20
        float   m_unk30;      // +0x30
        float   m_unk34;      // +0x34
        uint8_t m_unk38;      // +0x38
        uint8_t m_unk39;      // +0x39
        uint8_t m_unk3A;      // +0x3A
        uint8_t m_unk3B[5];
    } m_entries[8];
    float   m_unk200[4];      // +0x200
    int16_t m_count;          // +0x210
    int16_t m_unk212;         // +0x212
    uint8_t m_unk214[0x0C];
};
static_assert(sizeof(EntryBlock::Entry) == 0x40 && sizeof(EntryBlock) == 0x220, "EntryBlock");

/**
 * @ 0x82154628 | size: 0xB0 (was phJoint3Dof_ResetAllJoints)
 * Sets default values in the used entries. The second argument is not read.
 * w of the three vectors is not set in the original; here it is 0.
 */
void EntryBlock_Reset(void* self, int unused) {
    (void)unused;
    EntryBlock* block = static_cast<EntryBlock*>(self);
    for (int i = 0; i < block->m_count; i++) {
        EntryBlock::Entry& entry = block->m_entries[i];
        entry.m_unk00 = {0.0f, -1.0f, 0.0f, 0.0f};
        entry.m_unk10 = phSplat(0.0f);
        entry.m_unk20 = phSplat(0.0f);
        entry.m_unk30 = 1.0f;
        entry.m_unk34 = 100.0f;
        entry.m_unk39 = 1;
        entry.m_unk3A = 0;
    }
    block->m_unk200[0] = 0.25f;
    block->m_unk200[1] = 0.25f;
    block->m_unk200[2] = 0.25f;
    block->m_unk200[3] = 1.0f;
}

/**
 * @ 0x821DC4F8 | size: 0x64 (was phJoint3Dof_C4F8_w)
 * Constructs four blocks of three used entries. The original also runs an
 * empty constructor (0x8240E6D0) on every entry.
 */
void* EntryBlocks_Constructor(void* self) {
    EntryBlock* blocks = static_cast<EntryBlock*>(self);
    for (int i = 0; i < 4; i++) {
        blocks[i].m_count = 3;
        blocks[i].m_unk212 = 3;
        EntryBlock_Reset(&blocks[i], -1);
    }
    return self;
}

/**
 * @ 0x822CE7C8 | size: 0x8C (was phJoint3Dof_E7C8_2h)
 * Resets matrix `index` of the array at +0x70 (w of the axis rows is left
 * alone) and the four vectors at +0xF0. The class of the object is not known.
 */
void Object_ResetMatrix70(void* self, uint32_t index) {
    uint8_t* object = static_cast<uint8_t*>(self);
    phMat44* matrix = reinterpret_cast<phMat44*>(object + 0x70) + index;
    matrix->row[0] = {1.0f, 0.0f, 0.0f, matrix->row[0].w};
    matrix->row[1] = {0.0f, 1.0f, 0.0f, matrix->row[1].w};
    matrix->row[2] = {0.0f, 0.0f, 1.0f, matrix->row[2].w};
    matrix->row[3] = phSplat(0.0f);
    memset(object + 0xF0, 0, 0x40);
}
