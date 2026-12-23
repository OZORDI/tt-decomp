/**
 * ph_contact_problem.cpp — sets up the equations for the contacts of one group.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_contact_solver.hpp"

#include "ph_collider_math.hpp"
#include "ph_spatial_math.hpp"

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

enum { SIDE_COUNT = 2, AXIS_COUNT = 3 };

phVec4 Splat(float value) {
    return {value, value, value, value};
}

/** Turns three rows, w included, into columns and takes the first three of them. */
void Transpose(phMat44* matrix) {
    phTransposeRotation(matrix, *matrix);
}

void Negate(phMat44* matrix) {
    for (int i = 0; i < 3; i++) {
        matrix->row[i] = kZero - matrix->row[i];
    }
}

void Clear(phMat44* matrix) {
    for (phVec4& row : matrix->row) {
        row = kZero;
    }
}

float MaxZero(float value) {
    return -value >= 0.0f ? 0.0f : value;
}

bool Touches(const phContact& contact, uint32_t instance) {
    return instance == contact.m_pInst[0] || instance == contact.m_pInst[1];
}

/** Velocity that closes the gap to the penetration that is left alone within the step. */
float DepthVelocity(const phContact& contact, float invTimeStep) {
    return MaxZero(g_phNearlyStillDistance - contact.m_depth) * invTimeStep;
}

/** Row 0 is the normal; an angular contact has the axes of the world. */
void SetAxes(phMat44* axes, const phContact& contact) {
    if (contact.m_type != phContact::TYPE_ANGULAR) {
        axes->row[0] = contact.m_normal;
        Vector_GetTangents(&axes->row[0], &axes->row[1], &axes->row[2]);
        return;
    }
    for (int i = 0; i < 3; i++) {  // w stays
        axes->row[i].x = i == 0 ? 1.0f : 0.0f;
        axes->row[i].y = i == 1 ? 1.0f : 0.0f;
        axes->row[i].z = i == 2 ? 1.0f : 0.0f;
    }
    axes->row[3] = kZero;
}

/** Velocity that a point of the object will have at the end of the step without contacts. */
phVec4 PointVelocity(phCollider* collider, const phVec4* point, float timeStep, int32_t part) {
    return collider != nullptr ? phGuestVCall<19, phVec4>(collider, point, timeStep, part) : kZero;
}

phVec4 AngVelocity(phCollider* collider, float timeStep, int32_t part) {
    return collider != nullptr ? phGuestVCall<20, phVec4>(collider, timeStep, part) : kZero;
}

/** Relative velocity along the axes, plus what the depth asks for. */
phVec4 ImpactVelocity(const phContact& contact, const phMat44& axes, const phVec4& velocity, float invTimeStep) {
    phVec4 along = phToLocal(axes, velocity);
    along.x = DepthVelocity(contact, invTimeStep) + along.x;
    return along;
}

} // namespace

// ── Response of one contact to an impulse at another ─────────────────────────

/** phResponse_ToContactAxes (phJoint3Dof_ECA0_w) @ 0x822CECA0 | size: 0xF4 */
void phResponse_ToContactAxes(const phMat44* response, const phMat44* axesA, const phMat44* axesB, phMat44* out) {
    phMatrix33_Multiply(&out->row[0].x, &axesA->row[0].x, &response->row[0].x);
    for (int i = 0; i < 3; i++) {
        alignas(16) const phVec4 row = out->row[i];
        out->row[i] = {phDot3(row, axesB->row[0]), phDot3(row, axesB->row[1]), phDot3(row, axesB->row[2]), row.x};
    }
    Transpose(out);
}

namespace {

/** Response of a point of the instance; it has its own function for when it is not active. */
void GetPointResponse(void* instance, phCollider* collider, phMat44* out, const phVec4* point, const phVec4* impulsePoint,
                      int32_t part, int32_t impulsePart, const phVec4* axis) {
    if (collider != nullptr) {
        phGuestVCall<15>(collider, out, point, impulsePoint, part, impulsePart, axis);  // GetInvMassMatrix
    } else {
        phGuestVCall<31>(instance, out, point, impulsePoint, part, impulsePart, axis);
    }
}

} // namespace

/**
 * phContact_GetResponse (phJoint3Dof_EE18_w) @ 0x822CEE18 | size: 0x1E8
 *
 * Velocity of a point of the instance along `axesA`, for impulses along the
 * axes `axesB` of the contact. `side` is the one that `point` belongs to; the
 * sign is that for the relative velocity of its contact.
 */
void phContact_GetResponse(const phContact* contact, void* instance, phCollider* collider, int side, int32_t part,
                           const phVec4* point, const phMat44* axesA, const phMat44* axesB, phMat44* out) {
    const uint32_t address = AddressOf(instance);
    alignas(16) phMat44 response;
    if (contact->m_type != phContact::TYPE_ANGULAR) {
        alignas(16) const phVec4 position = phContact_PositionOn(*contact, address);
        const int32_t contactPart = contact->m_part[address == contact->m_pInst[0] ? 0 : 1];
        GetPointResponse(instance, collider, &response, point, &position, part, contactPart, &axesB->row[0]);
        phResponse_ToContactAxes(&response, axesA, axesB, out);
    } else {
        if (collider != nullptr) {
            phGuestVCall<16>(collider, &response, point);
        } else {
            Clear(&response);
        }
        phMatrix33_Multiply(&out->row[0].x, &axesA->row[0].x, &response.row[0].x);
        Transpose(out);
    }
    if ((side == 0) != (address == contact->m_pInst[0])) {
        Negate(out);
    }
}

/**
 * phContact_GetAngResponse (phJoint3Dof_F000_2h) @ 0x822CF000 | size: 0x248
 * The same for the angular velocity of the instance.
 */
void phContact_GetAngResponse(const phContact* contact, void* instance, phCollider* collider, int side,
                              int32_t /*part*/, const phVec4* /*point*/, const phMat44* /*axesA*/,
                              const phMat44* axesB, phMat44* out) {
    const uint32_t address = AddressOf(instance);
    if (contact->m_type != phContact::TYPE_ANGULAR) {
        alignas(16) const phVec4 position = phContact_PositionOn(*contact, address);
        if (collider != nullptr) {
            phGuestVCall<16>(collider, out, &position);
        } else {
            Clear(out);
        }
        for (int i = 0; i < 3; i++) {
            alignas(16) const phVec4 row = out->row[i];
            out->row[i] = {phDot3(row, axesB->row[0]), phDot3(row, axesB->row[1]), phDot3(row, axesB->row[2]), row.x};
        }
        Transpose(out);
    } else if (collider != nullptr) {
        phGuestVCall<14>(collider, out, 0);  // GetInvInertiaMatrix
    } else {
        Clear(out);
    }
    if ((side == 0) != (address == contact->m_pInst[0])) {
        Negate(out);
    }
}

/**
 * phContact_GetLinkResponse (phJoint3Dof_F250_w) @ 0x822CF250 | size: 0x44C
 *
 * As phContact_GetResponse, for an articulated body; its test impulse is at
 * `point` already. Both sides of the contact may be on the body. The numbers of
 * the two contacts only tell whether they are the same: then the signs on the
 * diagonal are made sure of.
 */
void phContact_GetLinkResponse(const phContact* contact, void* instance, phCollider* collider, int side, int32_t part,
                               const phVec4* point, const phMat44* axesA, const phMat44* axesB, phMat44* out,
                               int32_t number, int32_t otherNumber) {
    const uint32_t address = AddressOf(instance);
    alignas(16) phMat44 response;
    for (int i = 0; i < 3; i++) {
        response.row[i] = kZero;
    }
    if (contact->m_type != phContact::TYPE_ANGULAR) {
        if (contact->m_pInst[0] == address) {
            alignas(16) const phVec4 position = contact->m_position[0];
            GetPointResponse(instance, collider, &response, point, &position, part, contact->m_part[0], &axesB->row[0]);
        }
        if (contact->m_pInst[1] == address) {
            alignas(16) const phVec4 position = contact->m_position[1];
            alignas(16) const phVec4 axis = kZero - axesB->row[0];
            alignas(16) phMat44 other;
            GetPointResponse(instance, collider, &other, point, &position, part, contact->m_part[1], &axis);
            for (int i = 0; i < 3; i++) {
                response.row[i] = response.row[i] - other.row[i];
            }
        }
        Transpose(&response);
        phResponse_ToContactAxes(&response, axesA, axesB, out);
        if (number == otherNumber) {
            for (int i = 0; i < 3; i++) {
                float& diagonal = (&out->row[i].x)[i];
                if (side == 0) {
                    diagonal = diagonal >= 0.0f ? diagonal : 0.0f;
                } else {
                    diagonal = diagonal >= 0.0f ? 0.0f : diagonal;
                }
            }
            if (side == 0) {
                return;
            }
        }
    } else {
        if (contact->m_pInst[0] == address) {
            phGuestVCall<54>(collider, contact->m_part[0], &response);  // GetAngResponseMatrix
        }
        if (contact->m_pInst[1] == address) {
            alignas(16) phMat44 other;
            phGuestVCall<54>(collider, contact->m_part[1], &other);
            for (int i = 0; i < 3; i++) {
                response.row[i] = response.row[i] - other.row[i];
            }
        }
        Transpose(&response);
        phMatrix33_Multiply(&out->row[0].x, &axesA->row[0].x, &response.row[0].x);
        Transpose(out);
    }
    if (side == 1) {
        Negate(out);
    }
}

// ── Dense system ─────────────────────────────────────────────────────────────

/** phCollider_IsNewArticulated (phJoint3Dof_ED98_2hr) @ 0x822CED98 | size: 0x80 | Whether `list` lacks the collider. */
bool phCollider_IsNewArticulated(phCollider* collider, int32_t count, const uint32_t* list) {
    if (collider == nullptr || !phCollider_IsArticulated(collider)) {
        return false;
    }
    for (int32_t i = 0; i < count; i++) {
        if (list[i] == AddressOf(collider)) {
            return false;
        }
    }
    return true;
}

namespace {

/** Adds the first `AXIS_COUNT` lanes to the matrix, below each other. */
void AddColumnPart(phConstraintSolver* rows, int32_t column, int32_t firstRow, const phVec4& values) {
    float* matrix = phGuestPtr<float>(rows->m_pMatrix);
    for (int32_t i = 0; i < AXIS_COUNT; i++) {
        matrix[rows->m_count * column + firstRow + i] += (&values.x)[i];
    }
}

/** Fills the columns of contact `number` for one of its sides if that is part of an articulated body. */
void AddLinkColumns(phContactProblem* problem, phContact* first, const phContact& contact, int32_t number, int side,
                    phArticulatedCollider* collider, void* instance, int32_t part, const phVec4* point,
                    int32_t contactRowCount) {
    phConstraintSolver* rows = &problem->m_rows;
    const phMat44* axes = problem->Axes(number);
    if (contact.IsAngular()) {
        phGuestVCall<53>(collider, part);  // UpdateAngResponse
    } else {
        phGuestVCall<52>(collider, part, point);  // UpdateResponse
    }

    int32_t otherNumber = 0;
    for (const phContact* other = first; other != nullptr; other = other->Next(), otherNumber++) {
        if (Touches(*other, AddressOf(instance))) {
            alignas(16) phMat44 block;
            phContact_GetLinkResponse(other, instance, collider, side, part, point, axes, problem->Axes(otherNumber),
                                      &block, number, otherNumber);
            rows->AddBlock(number, otherNumber, &block);
        }
    }

    if (problem->m_limitCount <= 0) {
        return;
    }
    int32_t column = contactRowCount;
    for (int32_t i = 0; i < problem->m_colliderCount; i++) {
        phArticulatedCollider* listed = problem->Collider(i);
        const bool isFound = listed == collider;
        const int32_t limitCount = phGuestVCall<46, int32_t>(listed);
        if (!isFound) {
            column += limitCount;
            continue;
        }
        for (int32_t limit = 0; limit < limitCount; limit++, column++) {
            alignas(16) phVec4 response;
            phGuestVCall<55>(collider, limit, &response);
            response = phToLocal(*axes, response);
            if (side == 0) {
                response = kZero - response;
            }
            AddColumnPart(rows, column, number * AXIS_COUNT, response);
        }
        break;
    }
}

/** Response of one side of a contact at a joint limit after a test impulse there. */
phVec4 LimitResponse(phArticulatedCollider* collider, const phContact& contact, int side, const phMat44& axes) {
    alignas(16) phVec4 response;
    if (contact.m_type == phContact::TYPE_ANGULAR) {
        phGuestVCall<49>(collider, contact.m_part[side], &response);  // GetAngResponse
        return response;
    }
    phGuestVCall<48>(collider, contact.m_part[side], &contact.m_position[side], &response);  // GetPointResponse
    return phToLocal(axes, response);
}

/** Row and columns of one joint limit. */
void AddLimit(phContactProblem* problem, const phContact* first, phArticulatedCollider* collider, int32_t limit,
              int32_t limitCount, int32_t firstRow, float invTimeStep) {
    phConstraintSolver* rows = &problem->m_rows;
    const int32_t row = firstRow + limit;
    phGuestVCall<51>(collider, limit);  // test impulse at the joint
    phGuestPtr<int32_t>(rows->m_pRowKind)[row] = PH_ROW_UNILATERAL;
    phGuestPtr<float>(rows->m_pFriction)[row] = 0.0f;
    const float value = phGuestVCall<56, float>(collider, limit);  // GetDofValue
    const float range = phGuestVCall<60, float>(collider, limit);  // GetDofRange
    phGuestPtr<float>(rows->m_pRightSide)[row] = MaxZero(g_phLimitSlack - range) * invTimeStep - value;

    for (int32_t other = 0; other < limitCount; other++) {
        phGuestPtr<float>(rows->m_pMatrix)[(firstRow + other) * rows->m_count + row] =
            phGuestVCall<50, float>(collider, other);
    }

    const uint32_t instance = collider->m_pInstance;
    int32_t number = 0;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next(), number++) {
        for (int side = 0; side < SIDE_COUNT; side++) {
            if (contact->m_pInst[side] != instance) {
                continue;
            }
            alignas(16) phVec4 response = LimitResponse(collider, *contact, side, *problem->Axes(number));
            if (side == 0) {
                response = kZero - response;
            }
            float* matrix = phGuestPtr<float>(rows->m_pMatrix);
            for (int32_t i = 0; i < AXIS_COUNT; i++) {
                matrix[rows->m_count * (number * AXIS_COUNT + i) + row] += (&response.x)[i];
            }
        }
    }
}

/** Right side of the three rows of a contact: the relative velocity without impulses. */
void SetRightSide(phContactProblem* problem, const phContact& contact, int32_t number, float timeStep,
                  float invTimeStep, float invScale) {
    float* rightSide = phGuestPtr<float>(problem->m_rows.m_pRightSide) + number * AXIS_COUNT;
    const phVec4 before = contact.m_relativeVelocity;
    phCollider* colliders[SIDE_COUNT] = {phContact_GetCollider(contact, 0), phContact_GetCollider(contact, 1)};

    alignas(16) phVec4 velocity;
    if (contact.m_type == phContact::TYPE_ANGULAR) {
        velocity = AngVelocity(colliders[0], timeStep, contact.m_part[0]);
        if (colliders[1] != nullptr) {
            velocity = velocity - AngVelocity(colliders[1], timeStep, contact.m_part[1]);
        }
        velocity = before + velocity;
    } else {
        velocity = PointVelocity(colliders[0], &contact.m_position[0], timeStep, contact.m_part[0]);
        if (colliders[1] != nullptr) {
            velocity = velocity - PointVelocity(colliders[1], &contact.m_position[1], timeStep, contact.m_part[1]);
        }
        if (contact.m_type == phContact::TYPE_IMPACT) {
            velocity = before + phScale(velocity, Splat(invScale));
            velocity = ImpactVelocity(contact, *problem->Axes(number), velocity, invTimeStep);
        } else {
            velocity = phToLocal(*problem->Axes(number), before + velocity);
        }
    }
    rightSide[0] = velocity.x;
    rightSide[1] = velocity.y;
    rightSide[2] = velocity.z;
}

} // namespace

/**
 * phContactGroups_BuildRows (phJoint3Dof_1A58) @ 0x822D1A58 | size: 0x123C
 *
 * `isNew` is false when the group is solved again after an object broke; then
 * the memory is kept if it is large enough, and so is what is in it.
 */
void phContactGroups_BuildRows(phContactGroups* contacts, phContact* first, int32_t count, float timeStep,
                               float invTimeStep, phContactProblem* problem, bool isNew) {
    phConstraintSolver* rows = &problem->m_rows;
    const int32_t contactRowCount = count * AXIS_COUNT;
    phContactGroups_SortContacts(contacts, first, count, problem);

    problem->m_colliderCount = 0;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next()) {
        for (int side = 0; side < SIDE_COUNT; side++) {
            if (phCollider_IsNewArticulated(phContact_GetCollider(*contact, side), problem->m_colliderCount,
                                            problem->m_pColliders)) {
                problem->m_pColliders[problem->m_colliderCount] = AddressOf(phContact_GetCollider(*contact, side));
                problem->m_colliderCount++;
            }
        }
    }
    problem->m_limitCount = 0;
    for (int32_t i = 0; i < problem->m_colliderCount; i++) {
        problem->m_limitCount += phGuestVCall<47, int32_t>(problem->Collider(i));  // UpdateDofs
    }

    const int32_t rowCount = contactRowCount + problem->m_limitCount;
    if (isNew || rowCount > rows->m_count) {
        rows->Construct(rowCount);
        rows->m_count = rowCount;
        rows->Clear();
    }

    float restitution = 0.0f;
    int32_t number = 0;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next(), number++) {
        SetAxes(problem->Axes(number), *contact);
        if (contact->m_type != phContact::TYPE_ANGULAR) {
            restitution += contact->m_restitution;
        }
    }
    problem->m_impulseScale = restitution / static_cast<float>(count) + 1.0f;
    const float invScale = 1.0f / problem->m_impulseScale;

    number = 0;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next(), number++) {
        SetRightSide(problem, *contact, number, timeStep, invTimeStep, invScale);
        for (int side = 0; side < SIDE_COUNT; side++) {
            phCollider* colliders[SIDE_COUNT] = {phContact_GetCollider(*contact, 0), phContact_GetCollider(*contact, 1)};
            phCollider* collider = colliders[side];
            void* instance = phGuestPtr(contact->m_pInst[side]);
            const int32_t part = contact->m_part[side];
            alignas(16) const phVec4 point = contact->m_position[side];
            if (instance == nullptr ||
                phLevel_GetState(phGuestPtr(g_playerManagerPtr), FieldAt<uint16_t>(instance, 0x08)) == PH_LEVEL_FIXED) {
                continue;
            }
            if (collider != nullptr && phCollider_IsArticulated(collider)) {
                AddLinkColumns(problem, first, *contact, number, side, static_cast<phArticulatedCollider*>(collider),
                               instance, part, &point, contactRowCount);
                continue;
            }
            int32_t otherNumber = 0;
            for (const phContact* other = first; other != nullptr; other = other->Next(), otherNumber++) {
                if (!Touches(*other, contact->m_pInst[side])) {
                    continue;
                }
                alignas(16) phMat44 block;
                (contact->IsAngular() ? phContact_GetAngResponse : phContact_GetResponse)(
                    other, instance, collider, side, part, &point, problem->Axes(number), problem->Axes(otherNumber),
                    &block);
                rows->AddBlock(number, otherNumber, &block);
            }
        }
    }

    if (problem->m_limitCount > 0) {
        int32_t firstRow = contactRowCount;
        for (int32_t i = 0; i < problem->m_colliderCount; i++) {
            phArticulatedCollider* collider = problem->Collider(i);
            const int32_t limitCount = phGuestVCall<46, int32_t>(collider);
            for (int32_t limit = 0; limit < limitCount; limit++) {
                AddLimit(problem, first, collider, limit, limitCount, firstRow, invTimeStep);
            }
            firstRow += limitCount;
        }
    }

    const phContact* contact = first;
    for (int32_t row = 0; row < contactRowCount; row += AXIS_COUNT, contact = contact->Next()) {
        int32_t* rowKind = phGuestPtr<int32_t>(rows->m_pRowKind) + row;
        float* friction = phGuestPtr<float>(rows->m_pFriction) + row;
        const bool isHold = contact->m_type == phContact::TYPE_HOLD || contact->m_type == phContact::TYPE_ANGULAR;
        rowKind[0] = isHold ? PH_ROW_BILATERAL : PH_ROW_UNILATERAL;
        rowKind[1] = row;
        rowKind[2] = row + 1;
        friction[0] = 0.0f;
        friction[1] = contact->m_friction;
        friction[2] = contact->m_friction;
    }
}

// ── Sweeps ───────────────────────────────────────────────────────────────────

/**
 * phContactGroups_CountArticulated (atSingleton_2C98_2h) @ 0x822D2C98 | size: 0x2E0
 *
 * Lists the articulated colliders of a group. Counts the contacts with one and
 * those with two of them, and writes the number for each contact to `counts`.
 */
void phContactGroups_CountArticulated(phContactGroups* /*unused*/, const phContact* first, int32_t* colliderCount,
                                      int32_t* oneCount, int32_t* twoCount, uint32_t* colliders, uint16_t* counts) {
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next()) {
        phCollider* both[SIDE_COUNT] = {phContact_GetCollider(*contact, 0), phContact_GetCollider(*contact, 1)};
        uint16_t articulated = 0;
        for (int side = 0; side < SIDE_COUNT; side++) {
            if (both[side] == nullptr || !phCollider_IsArticulated(both[side])) {
                continue;
            }
            articulated++;
            int32_t i = 0;
            while (i < *colliderCount && colliders[i] != AddressOf(both[side])) {
                i++;
            }
            if (i == *colliderCount) {
                colliders[i] = AddressOf(phContact_GetCollider(*contact, side));
                (*colliderCount)++;
            }
        }
        if (articulated == 1) {
            (*oneCount)++;
        } else if (articulated == 2) {
            (*twoCount)++;
        }
        *counts++ = articulated;
    }
}

/**
 * phContactProblem_FindBody (phJoint3Dof_2F78_2h) @ 0x822D2F78 | size: 0x170
 *
 * Index of the copy of an object, which is made at the first request. An
 * object without a collider is body 0, which does not move.
 */
int32_t phContactProblem_FindBody(phCollider* collider, void* instance, phContactProblem* problem) {
    if (instance == nullptr || collider == nullptr) {
        return 0;
    }
    phContactSweeps* sweeps = problem->Sweeps();
    phGuestArray<int32_t>* indices = &sweeps->m_bodyIndices;
    const int32_t levelIndex = FieldAt<uint16_t>(instance, 0x08);
    const int32_t count = indices->m_count;
    for (int32_t i = 0; i < count; i++) {
        if ((*indices)[i] == levelIndex) {
            return i;
        }
    }
    indices->m_count = static_cast<uint16_t>(count + 1);
    (*indices)[count] = levelIndex;

    alignas(16) phMat44 invInertia;
    phGuestVCall<14>(collider, &invInertia, 0);                                           // GetInvInertiaMatrix
    const float invMass = phGuestVCall<8, float>(phGuestPtr(FieldAt<uint32_t>(instance, 0x04)));  // of the archetype
    phSolverBody* body = &sweeps->m_bodies[sweeps->m_bodies.m_count++];
    body->m_velocity = collider->m_velocity;
    body->m_angVelocity = collider->m_angVelocity;
    body->m_invMass = Splat(invMass);
    body->m_invInertia = invInertia;
    return count;
}

namespace {

/** The next row of an array with room for it. */
template <class Row> Row* TakeRow(phGuestArray<Row>* rows) {
    return &(*rows)[rows->m_count++];
}

/** m_invResponse holds the response; it is inverted after the row for the normal has been copied. */
void InvertContactResponse(phContactRow* row) {
    row->m_normalResponse = row->m_invResponse.row[0];
    row->m_normalResponse = row->m_normalResponse * (1.0f / row->m_invResponse.row[0].x);
    phMatrix33_InvertPositive(&row->m_invResponse.row[0].x, 4);
}

/** Both objects are links, maybe of the same body. */
void AddLinkPair(phContactProblem* problem, const phContact& contact, phMat44* axes, float timeStep, float invTimeStep,
                 float invScale) {
    phCollider* colliders[SIDE_COUNT] = {phContact_GetCollider(contact, 0), phContact_GetCollider(contact, 1)};
    const int32_t parts[SIDE_COUNT] = {contact.m_part[0], contact.m_part[1]};
    alignas(16) const phVec4 points[SIDE_COUNT] = {contact.m_position[0], contact.m_position[1]};
    axes->row[0] = contact.m_normal;
    Vector_GetTangents(&axes->row[0], &axes->row[1], &axes->row[2]);

    phLinkPairRow* row = phLinkPairRows_Append(&problem->Sweeps()->m_linkPairs);
    row->m_axes = *axes;
    Transpose(&row->m_axes);
    for (int side = 0; side < SIDE_COUNT; side++) {
        row->m_pObject[side] = AddressOf(colliders[side]);
        row->m_part[side] = parts[side];
        row->m_position[side] = points[side] - colliders[side]->m_matrix.row[3];
    }

    alignas(16) phMat44 response;
    alignas(16) phMat44 other;
    phGuestVCall<70>(colliders[0], parts[0], &points[0], &response);  // GetPointResponseMatrix
    phGuestVCall<70>(colliders[1], parts[1], &points[1], &other);
    for (int i = 0; i < 3; i++) {
        response.row[i] = response.row[i] + other.row[i];
    }
    if (colliders[0] == colliders[1]) {
        phGuestVCall<69>(colliders[0], parts[0], &points[0], parts[1], &points[1], &other);  // GetCrossResponseMatrix
        alignas(16) phMat44 transposed = other;
        Transpose(&transposed);
        for (int i = 0; i < 3; i++) {
            response.row[i] = response.row[i] - other.row[i] - transposed.row[i];
        }
    }
    Transpose(&response);
    alignas(16) phMat44 alongAxes;
    phResponse_ToContactAxes(&response, axes, axes, &alongAxes);
    row->m_invResponse = alongAxes;
    InvertContactResponse(row);

    alignas(16) phVec4 velocity = PointVelocity(colliders[0], &points[0], timeStep, parts[0]);
    velocity = velocity - PointVelocity(colliders[1], &points[1], timeStep, parts[1]);
    velocity = ImpactVelocity(contact, *axes, phScale(velocity, Splat(invScale)), invTimeStep);
    row->m_target = kZero - velocity;
    row->m_friction = Splat(contact.m_friction);
}

/** One object is a link. It takes the place of the first object, whichever it is. */
void AddLinkContact(phContactProblem* problem, const phContact& contact, phMat44* axes, float timeStep,
                    float invTimeStep, float invScale) {
    phCollider* colliders[SIDE_COUNT] = {phContact_GetCollider(contact, 0), phContact_GetCollider(contact, 1)};
    const int linkSide = phCollider_IsArticulated(colliders[0]) ? 0 : 1;
    const int otherSide = 1 - linkSide;
    phCollider* link = colliders[linkSide];
    phCollider* other = colliders[otherSide];
    void* otherInstance = phGuestPtr(contact.m_pInst[otherSide]);
    const int32_t part = contact.m_part[linkSide];
    alignas(16) const phVec4 point = contact.m_position[linkSide];
    alignas(16) const phVec4 otherPoint = contact.m_position[otherSide];

    const int32_t body = phContactProblem_FindBody(other, otherInstance, problem);
    alignas(16) const phVec4 center = otherInstance != nullptr && other != nullptr ? other->m_matrix.row[3] : kZero;
    SetAxes(axes, contact);

    alignas(16) phVec4 velocity;
    if (contact.m_type == phContact::TYPE_ANGULAR) {
        // sic: the parts belong to the sides, not to the exchanged objects, and the sign is lost twice
        velocity = AngVelocity(link, timeStep, contact.m_part[0]);
        if (other != nullptr) {
            velocity = velocity - AngVelocity(other, timeStep, contact.m_part[1]);
        }
        velocity = kZero - velocity;
    } else {
        velocity = PointVelocity(link, &point, timeStep, part);
        if (other != nullptr) {
            velocity = velocity - PointVelocity(other, &otherPoint, timeStep, -1);
        }
        if (contact.m_type == phContact::TYPE_IMPACT) {
            velocity = ImpactVelocity(contact, *axes, phScale(velocity, Splat(invScale)), invTimeStep);
        } else {
            velocity = phToLocal(*axes, velocity);
        }
    }

    alignas(16) phMat44 response;
    alignas(16) phMat44 alongAxes;
    if (contact.m_type != phContact::TYPE_ANGULAR && contact.m_type != phContact::TYPE_HOLD) {
        phLinkContactRow* row = phLinkContactRows_Append(&problem->Sweeps()->m_linkContacts);
        row->SetArm(1, &otherPoint, &center, axes);
        row->m_pObject[0] = AddressOf(link);
        row->m_part = part;
        row->m_pObject[1] = AddressOf(&problem->Sweeps()->m_bodies[body]);
        row->m_position = point - link->m_matrix.row[3];
        phGuestVCall<70>(link, part, &point, &response);  // GetPointResponseMatrix
        Transpose(&response);
        phResponse_ToContactAxes(&response, axes, axes, &alongAxes);
        row->SetResponse(&alongAxes);
        row->m_target = kZero - velocity;
        row->m_friction = Splat(contact.m_friction);
        return;
    }

    phLinkHoldRow* row = TakeRow(&problem->Sweeps()->m_linkHolds);
    if (contact.m_type == phContact::TYPE_ANGULAR) {
        row->SetAngular(1);
        row->m_isAngular = 1;
        phGuestVCall<14>(link, &response, part);  // GetInvInertiaMatrix
    } else {
        row->SetArm(1, &otherPoint, &center, axes);
        row->m_isAngular = 0;
        phGuestVCall<70>(link, part, &point, &response);  // GetPointResponseMatrix
    }
    row->m_pObject[0] = AddressOf(link);
    row->m_part = part;
    row->m_pObject[1] = AddressOf(&problem->Sweeps()->m_bodies[body]);
    row->m_position = point - link->m_matrix.row[3];
    Transpose(&response);
    phResponse_ToContactAxes(&response, axes, axes, &alongAxes);
    row->SetResponse(&alongAxes);
    row->m_target = kZero - velocity;
}

/** Neither object has joints. */
void AddBodyContact(phContactProblem* problem, const phContact& contact, phMat44* axes, float timeStep,
                    float invTimeStep, float invScale) {
    phContactSweeps* sweeps = problem->Sweeps();
    int32_t bodies[SIDE_COUNT];
    for (int side = 0; side < SIDE_COUNT; side++) {
        bodies[side] = phContactProblem_FindBody(phContact_GetCollider(contact, side), phGuestPtr(contact.m_pInst[side]),
                                                 problem);
    }
    // sic: the first object needs a collider here, not in phContactProblem_FindBody
    alignas(16) phVec4 centers[SIDE_COUNT] = {phContact_GetCollider(contact, 0)->m_matrix.row[3], kZero};
    if (contact.m_pInst[1] != 0 && contact.SecondCollider() != nullptr) {
        centers[1] = contact.SecondCollider()->m_matrix.row[3];
    }
    SetAxes(axes, contact);

    if (contact.m_type == phContact::TYPE_ANGULAR) {
        phHoldRow* row = TakeRow(&sweeps->m_holds);
        row->SetAngular(0);
        row->SetAngular(1);
        row->m_pObject[0] = AddressOf(&sweeps->m_bodies[bodies[0]]);
        row->m_pObject[1] = AddressOf(&sweeps->m_bodies[bodies[1]]);
        row->GetResponse(&row->m_invResponse);
        phMatrix33_InvertPositive(&row->m_invResponse.row[0].x, 4);
        phCollider* first = phContact_GetCollider(contact, 0);
        phCollider* second = contact.SecondCollider();
        alignas(16) phVec4 velocity = AngVelocity(first, timeStep, contact.m_part[0]);
        if (second != nullptr) {
            velocity = velocity - AngVelocity(second, timeStep, contact.m_part[1]);
        }
        row->m_target = kZero - velocity;
        return;
    }

    const bool isHold = contact.m_type == phContact::TYPE_HOLD;
    phHoldRow* row = isHold ? TakeRow(&sweeps->m_holds) : TakeRow(&sweeps->m_contacts);
    row->SetArm(0, &contact.m_position[0], &centers[0], axes);
    row->SetArm(1, &contact.m_position[1], &centers[1], axes);
    row->m_pObject[0] = AddressOf(&sweeps->m_bodies[bodies[0]]);
    row->m_pObject[1] = AddressOf(&sweeps->m_bodies[bodies[1]]);
    row->GetResponse(&row->m_invResponse);
    if (isHold) {
        phMatrix33_InvertPositive(&row->m_invResponse.row[0].x, 4);
    } else {
        InvertContactResponse(static_cast<phContactRow*>(row));
    }

    phCollider* first = contact.FirstCollider();
    phCollider* second = contact.SecondCollider();
    alignas(16) phVec4 velocity = PointVelocity(first, &contact.m_position[0], timeStep, contact.m_part[0]);
    if (second != nullptr) {
        velocity = velocity - PointVelocity(second, &contact.m_position[1], timeStep, contact.m_part[1]);
    }
    if (isHold) {
        row->m_target = kZero - phToWorld(*axes, velocity);  // sic, the other rows use phToLocal
        return;
    }
    velocity = ImpactVelocity(contact, *axes, phScale(velocity, Splat(invScale)), invTimeStep);
    row->m_target = kZero - velocity;
    static_cast<phContactRow*>(row)->m_friction = Splat(contact.m_friction);
}

} // namespace

/**
 * phContactGroups_BuildSweeps (phJoint3Dof_30E8) @ 0x822D30E8 | size: 0x1594
 *
 * phContactGroups_BuildRows for the other solver. It ignores
 * phContact::m_relativeVelocity.
 */
void phContactGroups_BuildSweeps(phContactGroups* contacts, phContact* first, int32_t count, float timeStep,
                                 float invTimeStep, phContactProblem* problem) {
    phContactGroups_SortContacts(contacts, first, count, problem);
    phContactSweeps* sweeps = problem->Sweeps();
    sweeps->ClearRows();
    if (sweeps->m_bodyIndices.m_capacity == 0) {
        sweeps->m_bodyIndices.m_pData = 0;
    }
    sweeps->m_bodyIndices.m_count = 1;
    sweeps->m_bodyIndices[0] = -1;

    phSolverBody* fixed = TakeRow(&sweeps->m_bodies);
    fixed->m_velocity = kZero;
    fixed->m_angVelocity = kZero;
    fixed->m_invMass = kZero;
    for (int i = 0; i < 3; i++) {  // the original leaves row 3 undefined
        fixed->m_invInertia.row[i] = kZero;
    }

    float restitution = 0.0f;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next()) {
        restitution += contact->m_restitution;
    }
    problem->m_impulseScale = restitution / static_cast<float>(count) + 1.0f;
    const float invScale = 1.0f / problem->m_impulseScale;

    const uint16_t* articulatedCounts = phGuestPtr<uint16_t>(problem->m_pArticulatedCounts);
    const phContact* contact = first;
    for (int32_t i = 0; i < count; i++, contact = contact->Next()) {
        switch (articulatedCounts[i]) {
        case 0:
            AddBodyContact(problem, *contact, problem->Axes(i), timeStep, invTimeStep, invScale);
            break;
        case 1:
            AddLinkContact(problem, *contact, problem->Axes(i), timeStep, invTimeStep, invScale);
            break;
        case 2:
            AddLinkPair(problem, *contact, problem->Axes(i), timeStep, invTimeStep, invScale);
            break;
        }
    }

    if (problem->m_limitCount <= 0) {
        return;
    }
    const int32_t colliderCount = problem->m_colliderCount;
    for (int32_t i = 0; i < colliderCount; i++) {
        phArticulatedCollider* collider = problem->Collider(i);
        const int32_t limitCount = phGuestVCall<46, int32_t>(collider);
        for (int32_t limit = 0; limit < limitCount; limit++) {
            const float value = phGuestVCall<56, float>(collider, limit);  // GetDofValue
            const float range = phGuestVCall<60, float>(collider, limit);  // GetDofRange
            const float velocity = MaxZero(g_phLimitSlack - range) * invTimeStep - value;
            phLimitRow* row = phLimitRows_Append(&problem->Sweeps()->m_limits);
            row->m_target = Splat(-velocity);
            const float response = phGuestVCall<17, float>(collider, limit);
            row->m_response = {response, response, response, 0.0f};  // the original leaves w undefined, here as below
            const float inverse = -(1.0f / response);
            row->m_invResponse = {inverse, inverse, inverse, 0.0f};
            row->m_dof = limit;
            row->m_pObject[0] = AddressOf(collider);
        }
    }
}

namespace {

/** Whether the object of that side is an articulated body. */
bool IsArticulated(const phContact& contact, int side) {
    return phContact_GetCollider(contact, side) != nullptr &&
           phCollider_IsArticulated(phContact_GetCollider(contact, side));
}

void StoreImpulse(float* solution, const phVec4& impulse, float sign) {
    solution[0] = sign * impulse.x;
    solution[1] = sign * impulse.y;
    solution[2] = sign * impulse.z;
}

} // namespace

/**
 * phContactProblem_StoreSweeps (phSimulator_F6A0_2h) @ 0x822CF6A0 | size: 0x548
 *
 * For pushes a contact has one row in the solution and it is 0 if an
 * articulated body takes part; a hold has three in both cases. Where the second
 * object was the link the impulse gets its usual side back.
 */
void phContactProblem_StoreSweeps(const phContact* first, phContactProblem* problem, bool isForPushes) {
    const phContactSweeps* sweeps = problem->Sweeps();
    float* solution = phGuestPtr<float>(problem->m_rows.m_pSolution);
    int32_t contactCount = 0, holdCount = 0, normalCount = 0, linkContactCount = 0, linkPairCount = 0;
    int32_t linkHoldCount = 0;
    for (const phContact* contact = first; contact != nullptr; contact = contact->Next()) {
        const bool isFirstLink = IsArticulated(*contact, 0);
        const bool isSecondLink = IsArticulated(*contact, 1);
        const bool isHold = contact->m_type == phContact::TYPE_HOLD || contact->m_type == phContact::TYPE_ANGULAR;
        if (!isHold && isForPushes) {
            *solution++ =
                isFirstLink || isSecondLink ? 0.0f : -sweeps->m_normals[normalCount++].m_impulse.x;
            continue;
        }
        if (isHold) {
            if (isFirstLink && isSecondLink) {
                StoreImpulse(solution, kZero, 1.0f);
            } else if (isFirstLink || isSecondLink) {
                StoreImpulse(solution, sweeps->m_linkHolds[linkHoldCount++].m_impulse, isFirstLink ? -1.0f : 1.0f);
            } else {
                StoreImpulse(solution, sweeps->m_holds[holdCount++].m_impulse, -1.0f);
            }
        } else if (isFirstLink && isSecondLink) {
            StoreImpulse(solution, sweeps->m_linkPairs[linkPairCount++].m_impulse, -1.0f);
        } else if (isFirstLink || isSecondLink) {
            StoreImpulse(solution, sweeps->m_linkContacts[linkContactCount++].m_impulse, isFirstLink ? -1.0f : 1.0f);
        } else {
            StoreImpulse(solution, sweeps->m_contacts[contactCount++].m_impulse, -1.0f);
        }
        solution += AXIS_COUNT;
    }
    for (int32_t i = 0; i < problem->m_limitCount; i++) {
        *solution++ = -sweeps->m_limits[i].m_impulse.x;
    }
}

} // namespace rage
