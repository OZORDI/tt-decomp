/**
 * ph_constraint_solver.cpp — solvers for the impulses at contacts and joint
 * limits.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_constraint_solver.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_spatial_math.hpp"

#include <cmath>

rage::phConstraintSolver g_phConstraintSolver;  // @ 0x825F3828
uint8_t g_phOverRelax = 0;                      // @ 0x82606637

namespace rage {

namespace {

const float kOverRelaxation = 1.9f;  // @ 0x8202C3CC
const float kPreviousPart = 0.9f;    // @ 0x825C4930, equals kOverRelaxation - 1
const float kMinPivot = 1.0e-12f;    // @ 0x82079C58

uint32_t AllocateWords(uint32_t count) {
    return phHeap_Allocate(phHeap_ArraySize(count, 4));
}

/** phVec_Dot (phArticulatedCollider_1780_2hr) @ 0x82351780 | size: 0x98 */
float phVec_Dot(int32_t count, const float* a, const float* b) {
    float sum = 0.0f;
    for (int32_t i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

float OverRelax(float value, float previous) {
    return value * kOverRelaxation - previous * kPreviousPart;
}

/** Whether `row` starts a contact or is the first of its friction rows; the callers know which. */
bool IsFollowedByOwnRow(int32_t row, const int32_t* rowKind) {
    return rowKind[row + 1] == row;
}

/**
 * phConstraint_SolveFrictionPair (phBoundCapsule_1448) @ 0x82351448 | size: 0x13C
 *
 * Solves the two friction rows of a contact together and scales the result to
 * the length `limit` if it is longer.
 */
void phConstraint_SolveFrictionPair(int32_t row, float velocity0, int32_t count, const float* matrixRow, float limit,
                                    const float* solution, const float* residual, float* out0, float* out1) {
    const float* nextRow = matrixRow + count;
    const float first = matrixRow[row];
    const float firstToSecond = matrixRow[row + 1];
    const float secondToFirst = nextRow[row];
    const float second = nextRow[row + 1];

    const float velocity1 = residual[row + 1] + phVec_Dot(row, nextRow, solution);
    const float invDeterminant = 1.0f / (second * first - secondToFirst * firstToSecond);
    *out0 = (velocity1 * firstToSecond - second * velocity0) * invDeterminant;
    *out1 = (secondToFirst * velocity0 - velocity1 * first) * invDeterminant;
    if (g_phOverRelax != 0) {
        *out0 = OverRelax(*out0, solution[row]);
        *out1 = OverRelax(*out1, solution[row + 1]);
    }

    const float lengthSq = *out1 * *out1 + *out0 * *out0;
    if (lengthSq > limit * limit) {
        const float scale = limit / sqrtf(lengthSq);
        *out0 *= scale;
        *out1 *= scale;
    }
}

/**
 * phConstraint_SolveContact (phBoundCapsule_1588) @ 0x82351588 | size: 0x1F8
 *
 * Impulse {normal, friction, friction} for the wanted change of velocity. When
 * the impulse that stops the point lies outside the friction cone, the result
 * is the point where the way to it from the impulse without friction leaves the
 * cone. phProduct marks the products that are rounded by themselves; the others are part of the sum they stand in.
 */
void phConstraint_SolveContact(const float* inverse, float friction, const float* change, float* out) {
    const float frictionSq = friction * friction;
    const float stick0 = change[0] * inverse[0] + phProduct(change[1], inverse[1]) + change[2] * inverse[2];
    const float stick1 = change[0] * inverse[3] + (change[1] * inverse[4] + phProduct(change[2], inverse[5]));
    const float stick2 = change[1] * inverse[7] + (change[2] * inverse[8] + phProduct(change[0], inverse[6]));
    if (stick0 >= 0.0f && stick0 * stick0 * frictionSq >= stick2 * stick2 + phProduct(stick1, stick1)) {
        out[0] = stick0;
        out[1] = stick1;
        out[2] = stick2;
        return;
    }

    // Normal impulse with no friction at all
    const float minor = inverse[8] * inverse[4] - phProduct(inverse[7], inverse[5]);
    const float invMinor = fabsf(minor) > kMinPivot ? 1.0f / minor : 0.0f;
    const float part2 = (inverse[3] * inverse[7] - phProduct(inverse[6], inverse[4])) * invMinor;
    const float part1 = (inverse[6] * inverse[5] - phProduct(inverse[3], inverse[8])) * invMinor;
    const float slide = phProduct(part1 * inverse[1] + phProduct(part2, inverse[2]) + inverse[0], change[0]);

    // Cone equation a*t*t + 2*b*t + c = 0 for the way from `slide` to `stick`
    const float difference = stick0 - slide;
    // fnmsubs: -0 when both sides are equal, and `a` is a divisor below.
    const float a = -std::fma(stick2, stick2, -(difference * difference * frictionSq - phProduct(stick1, stick1)));
    const float b = phProduct(difference * slide, frictionSq);
    const float c = slide * slide * frictionSq;
    const float discriminant = b * b - phProduct(a, c);
    const float root = discriminant > 0.0f ? sqrtf(discriminant) : 0.0f;

    float t;
    if (b > 0.0f) {
        t = a > 0.0f ? -(c / (root + b)) : -((root + b) / a);
    } else {
        const float divisor = root - b;
        t = fabsf(divisor) > kMinPivot ? c / divisor : 0.0f;
    }
    t = t >= 0.0f ? t : 0.0f;
    t = t >= 1.0f ? 1.0f : t;

    out[0] = (1.0f - t) * slide + phProduct(t, stick0);
    out[1] = t * stick1;
    out[2] = t * stick2;
}

/**
 * out = -(inverse * velocity): the impulse that stops the point, without limits.
 * The final pass of SolveLargestFirst adds the first row in another order.
 */
void SolveBilateral(const float* inverse, const float* velocity, bool isFinalPass, float* out) {
    out[0] = isFinalPass
                 ? -(inverse[1] * velocity[1] + (inverse[0] * velocity[0] + phProduct(inverse[2], velocity[2])))
                 : -(inverse[0] * velocity[0] + (inverse[2] * velocity[2] + phProduct(inverse[1], velocity[1])));
    out[1] = -(inverse[4] * velocity[1] + (inverse[5] * velocity[2] + phProduct(inverse[3], velocity[0])));
    out[2] = -(inverse[7] * velocity[1] + (inverse[8] * velocity[2] + phProduct(inverse[6], velocity[0])));
}

/**
 * phConstraint_FindLargest (phJoint3Dof_0900_2hr) @ 0x82350900 | size: 0x2EC
 *
 * First row of the contact, or the plain row, with the largest change. Returns
 * -1 when nothing changes. `outBlock` is the index into the block inverses.
 */
int32_t phConstraint_FindLargest(const float* change, const int32_t* rowKind, int32_t contactCount, int32_t otherCount,
                                 int32_t* outBlock) {
    const int32_t rowCount = contactCount * 3 + otherCount;
    int32_t largestRow = -1;
    int32_t largestBlock = 0;
    float largest = 0.0f;
    int32_t row = 0;
    int32_t block = 0;
    for (int32_t i = 0; i < contactCount + otherCount; i++) {
        if (row < rowCount - 2 && IsFollowedByOwnRow(row, rowKind)) {
            const float lengthSq =
                change[row + 1] * change[row + 1] + change[row] * change[row] + change[row + 2] * change[row + 2];
            if (lengthSq > largest) {
                largestRow = row;
                largest = lengthSq;
                largestBlock = block;
            }
            row += 3;
            block += 9;
        } else {
            const float square = change[row] * change[row];
            if (square > largest) {
                largestRow = row;
                largest = square;
            }
            row++;
        }
    }
    *outBlock = largestBlock;
    return largestRow;
}

/** Solution of one contact or bilateral block for the velocity it has without its own part. */
void SolveBlock(const float* inverse, int32_t kind, float friction, const float* velocity, bool isFinalPass,
                float* solution) {
    if (kind == PH_ROW_BILATERAL) {
        SolveBilateral(inverse, velocity, isFinalPass, solution);
    } else if (velocity[0] <= 0.0f) {
        const float change[3] = {-velocity[0], -velocity[1], -velocity[2]};
        phConstraint_SolveContact(inverse, friction, change, solution);
    } else {
        solution[0] = solution[1] = solution[2] = 0.0f;
    }
}

float SolvePlainRow(float diagonal, float velocity) {
    if (!(fabsf(diagonal) > kMinPivot)) {
        return 0.0f;
    }
    const float value = -1.0f / diagonal * velocity;
    return value < 0.0f ? 0.0f : value;
}

} // namespace

// ── Working memory ──────────────────────────────────────────────────────────

/** phConstraintSolver::Construct (cmOperatorCtor_1818_w) @ 0x82351818 | size: 0x23C */
void phConstraintSolver::Construct(int32_t capacity) {
    m_capacity = capacity;
    m_pMatrix = AllocateWords(capacity * capacity);
    m_pRightSide = AllocateWords(m_capacity);
    m_pSolution = AllocateWords(m_capacity);
    m_pVelocity = AllocateWords(m_capacity);
    m_pFriction = AllocateWords(m_capacity);
    m_pRowKind = AllocateWords(m_capacity);
    m_pBlockInverses = AllocateWords(m_capacity * 3);
    m_pWorkSolution = AllocateWords(m_capacity);
    m_pWorkVelocity = AllocateWords(m_capacity);
    m_count = 0;
    m_hasWorkSolution = 0;
}

/** phConstraintSolver::Clear (phJoint3Dof_351A58) @ 0x82351A58 | size: 0x138 — m_pVelocity stays as well as the size */
void phConstraintSolver::Clear() {
    float* matrix = phGuestPtr<float>(m_pMatrix);
    for (int32_t i = 0; i < m_count * m_count; i++) {
        matrix[i] = 0.0f;
    }
    for (int32_t i = 0; i < m_count; i++) {
        phGuestPtr<float>(m_pRightSide)[i] = 0.0f;
        phGuestPtr<float>(m_pVelocity)[i] = 0.0f;
        phGuestPtr<float>(m_pFriction)[i] = 0.0f;
        phGuestPtr<float>(m_pSolution)[i] = 0.0f;
        phGuestPtr<float>(m_pWorkSolution)[i] = 0.0f;
        phGuestPtr<float>(m_pWorkVelocity)[i] = 0.0f;
        phGuestPtr<int32_t>(m_pRowKind)[i] = PH_ROW_UNILATERAL;
    }
    for (int32_t i = 0; i < m_count * 3; i++) {
        phGuestPtr<float>(m_pBlockInverses)[i] = 0.0f;
    }
}

/** phConstraintSolver::AddBlock (phJoint3Dof_1B90_2h) @ 0x82351B90 | size: 0x84 — adds a 3x3 block of a contact pair */
void phConstraintSolver::AddBlock(int columnBlock, int rowBlock, const phMat44* block) {
    float* out = phGuestPtr<float>(m_pMatrix) + (rowBlock * m_count + columnBlock) * 3;
    for (int row = 0; row < 3; row++) {
        out[0] += block->row[row].x;
        out[1] += block->row[row].y;
        out[2] += block->row[row].z;
        out += m_count;
    }
}

/**
 * phConstraintSolver::RemoveFrictionRows (phSimulator_1C18_2h) @ 0x82351C18 | size: 0x67C
 *
 * Keeps only the normal of each contact in the matrix; bilateral contacts keep
 * their three rows. The contacts come first, three rows each, then `otherCount`
 * plain rows. The other arrays are not changed.
 */
void phConstraintSolver::RemoveFrictionRows(int contactCount, int otherCount) {
    const int32_t* rowKind = phGuestPtr<const int32_t>(m_pRowKind);
    int bilateralCount = 0;
    for (int i = 0; i < contactCount; i++) {
        if (rowKind[i * 3] == PH_ROW_BILATERAL) {
            bilateralCount++;
        }
    }
    const int contactRows = bilateralCount * 2 + contactCount;
    const int newCount = contactRows + otherCount;
    const int oldCount = m_count;
    if (newCount >= oldCount) {
        return;
    }

    m_count = newCount;
    float* matrix = phGuestPtr<float>(m_pMatrix);
    int oldRow = 0;
    for (int row = 0; row < newCount; row++) {
        int oldColumn = 0;
        for (int column = 0; column < newCount; column++) {
            matrix[row * newCount + column] = matrix[oldRow * oldCount + oldColumn];
            oldColumn += column < contactRows && rowKind[oldColumn] == PH_ROW_UNILATERAL ? 3 : 1;
        }
        oldRow += row < contactRows && rowKind[oldRow] == PH_ROW_UNILATERAL ? 3 : 1;
    }
}

// ── Solvers ─────────────────────────────────────────────────────────────────

/**
 * phConstraintSolver::SolveBySweeps (phArticulatedCollider_01D8_h) @ 0x823501D8 | size: 0x62C
 *
 * Projected Gauss-Seidel iteration. Keeps the best solution found and stops
 * after 32 sweeps, 20 without an improvement, or two that double the error.
 */
int32_t phConstraintSolver::SolveBySweeps(int32_t count, const float* matrix, const float* rightSide,
                                          const int32_t* rowKind, const float* friction, float* solution,
                                          float* velocity, float* residual, float* workSolution, float* workVelocity,
                                          bool hasWorkSolution, float /*unused*/, int32_t /*unused2*/) {
    for (int32_t i = 0; i < count; i++) {
        residual[i] = rightSide[i];
    }

    const float minError = 9.99999944e-11f;  // @ 0x82079C10
    float smallestError = 1.0e30f;           // @ 0x82079C14
    float lastError = smallestError;
    int32_t sweep = 0;
    int stalledCount = 0;
    int worseCount = 0;
    for (;;) {
        if (!hasWorkSolution || sweep > 0) {
            for (int32_t row = 0; row < count; row++) {
                const float* matrixRow = matrix + row * count;
                const float rowVelocity = residual[row] + phVec_Dot(row, matrixRow, workSolution);
                float* value = &workSolution[row];
                if (rowKind[row] == PH_ROW_UNILATERAL) {
                    if (rowVelocity < 0.0f) {
                        const float wanted = -1.0f / matrixRow[row] * rowVelocity;
                        if (g_phOverRelax != 0) {
                            const float relaxed = OverRelax(wanted, *value);
                            *value = relaxed <= 0.0f ? 0.0f : relaxed;
                        } else {
                            *value = wanted;
                        }
                    } else {
                        *value = 0.0f;
                    }
                } else if (row != count - 1 && IsFollowedByOwnRow(row, rowKind)) {
                    float friction0;
                    float friction1;
                    phConstraint_SolveFrictionPair(row, rowVelocity, count, matrixRow,
                                                   workSolution[rowKind[row]] * friction[row], workSolution, residual,
                                                   &friction0, &friction1);
                    value[0] = friction0;
                    value[1] = friction1;
                    row++;
                } else {
                    float wanted = -1.0f / matrixRow[row] * rowVelocity;
                    if (g_phOverRelax != 0) {
                        wanted = OverRelax(wanted, *value);
                    }
                    const float limit = workSolution[rowKind[row]] * friction[row];
                    if (wanted < -limit) {
                        wanted = -limit;
                    } else if (wanted > limit) {
                        wanted = limit;
                    }
                    *value = wanted;
                }
            }
        }

        // residual = what the rows from here on add to each velocity
        for (int32_t row = 0; row < count; row++) {
            const float* matrixRow = matrix + row * count;
            const bool isFrictionPair =
                row < count - 1 && rowKind[row] != PH_ROW_UNILATERAL && IsFollowedByOwnRow(row, rowKind);
            const int32_t next = row + (isFrictionPair ? 2 : 1);
            residual[row] = rightSide[row] + phVec_Dot(count - next, matrixRow + next, workSolution + next);
            workVelocity[row] = phVec_Dot(next, matrixRow, workSolution) + residual[row];
        }
        if (++sweep >= 32) {
            return sweep;
        }

        float error = 0.0f;
        for (int32_t row = 0; row < count; row++) {
            const float value = workSolution[row];
            const float rowVelocity = workVelocity[row];
            if (rowKind[row] == PH_ROW_UNILATERAL) {  // one of the two has to be 0
                const float smaller = rowVelocity < value ? rowVelocity : value;
                error += smaller * smaller;
            } else if (row != count - 1 && IsFollowedByOwnRow(row, rowKind)) {
                row++;  // sic, the friction of a contact does not count
            } else {
                const float size = fabsf(value);
                const float slack = workSolution[rowKind[row]] * friction[row] - size;
                if (slack < 0.0f) {
                    error += slack * slack;
                }
                if (rowVelocity * value > 0.0f) {  // friction must not push along
                    const float speed = fabsf(rowVelocity);
                    const float smaller = speed >= size ? size : speed;
                    error += smaller * smaller;
                }
            }
        }

        if (error < smallestError) {
            for (int32_t i = 0; i < count; i++) {
                solution[i] = workSolution[i];
                velocity[i] = workVelocity[i];
            }
            if (error < minError) {
                return sweep;
            }
            smallestError = error;
        } else if (error > lastError * 2.0f) {
            if (++worseCount >= 2) {
                return sweep;
            }
        } else if (++stalledCount >= 20) {
            return sweep;
        }
        lastError = error;
    }
}

/**
 * phConstraintSolver::SolveLargestFirst (phJoint3Dof_0BF0) @ 0x82350BF0 | size: 0x854
 *
 * Each step takes the block with the largest change of velocity since it was
 * last solved. A final pass solves every block once with what has become of its
 * velocity. Gives up with an impulse of zero when the error keeps growing.
 */
void phConstraintSolver::SolveLargestFirst(int32_t count, const float* matrix, const float* rightSide,
                                           const int32_t* rowKind, const float* friction, float* solution,
                                           float* blockInverses, float* velocity, float* change, float /*unused*/,
                                           float /*unused2*/, int32_t iterationsPerBlock) {
    for (int32_t i = 0; i < count; i++) {
        solution[i] = 0.0f;
        velocity[i] = 0.0f;
        change[i] = rightSide[i];
    }

    int32_t blockCount = 0;
    for (int32_t row = 0; row < count - 2;) {
        if (!IsFollowedByOwnRow(row, rowKind)) {
            row++;
            continue;
        }
        float* inverse = blockInverses + blockCount * 9;
        const float* source = matrix + row * (count + 1);
        for (int i = 0; i < 9; i++) {
            inverse[i] = source[(i / 3) * count + i % 3];
        }
        const float trace = inverse[8] + inverse[4] + inverse[0];
        const float softness = phProduct(trace - 1.0e-6f >= 0.0f ? trace : 1.0e-6f, 0.002f);  // @ 0x82079E28
        inverse[0] += softness;
        inverse[4] += softness;
        inverse[8] += softness;
        phMatrix33_InvertPositive(inverse, 3);
        blockCount++;
        row += 3;
    }
    const int32_t plainCount = count - blockCount * 3;
    const int32_t totalCount = plainCount + blockCount;
    const int32_t maxIterations = totalCount * iterationsPerBlock;

    int32_t worseCount = 0;
    int32_t block;
    int32_t row = phConstraint_FindLargest(change, rowKind, blockCount, plainCount, &block);
    for (int32_t iteration = 0; row >= 0; iteration++) {
        float error = 0.0f;
        float step[3];
        const bool isBlock = row < count - 1 && IsFollowedByOwnRow(row, rowKind);
        const int blockSize = isBlock ? 3 : 1;
        const float* last = &velocity[row];
        float lastError = isBlock ? last[2] * last[2] + (last[0] * last[0] + phProduct(last[1], last[1]))
                                  : last[0] * last[0];
        for (int i = 0; i < blockSize; i++) {
            velocity[row + i] += change[row + i];
            change[row + i] = 0.0f;
            step[i] = -solution[row + i];
        }
        if (isBlock) {
            SolveBlock(blockInverses + block, rowKind[row], friction[row + 1], &velocity[row], false,
                       &solution[row]);
        } else {
            solution[row] = SolvePlainRow(matrix[row * (count + 1)], velocity[row]);
        }
        for (int i = 0; i < blockSize; i++) {
            step[i] = solution[row + i] + step[i];
        }

        for (int32_t other = 0; other < count; other++) {
            if (other >= row && other < row + blockSize) {
                continue;
            }
            const float* source = matrix + other * count + row;
            if (isBlock) {
                change[other] = source[0] * step[0] + (source[2] * step[2] + phProduct(source[1], step[1])) +
                                change[other];
            } else {
                change[other] = source[0] * step[0] + change[other];
            }
            lastError += velocity[other] * velocity[other];
            error += change[other] * change[other];
        }

        if (iteration > 0) {
            if (error < lastError * 9.99999905e-09f || (lastError < 9.99999944e-11f && error < 9.99999944e-11f) ||
                iteration >= maxIterations) {
                break;
            }
            if (error > lastError && ++worseCount >= count * 3) {
                for (int32_t i = 0; i < count; i++) {
                    solution[i] = 0.0f;
                }
                return;
            }
        }
        row = phConstraint_FindLargest(change, rowKind, blockCount, plainCount, &block);
    }
    if (row < 0) {
        return;
    }

    block = 0;
    row = 0;
    for (int32_t i = 0; i < totalCount; i++) {
        if (row < count - 1 && IsFollowedByOwnRow(row, rowKind)) {
            for (int j = 0; j < 3; j++) {
                velocity[row + j] += change[row + j];
            }
            SolveBlock(blockInverses + block, rowKind[row], friction[row + 1], &velocity[row], true,
                       &solution[row]);
            row += 3;
            block += 9;
        } else {
            velocity[row] += change[row];
            solution[row] = SolvePlainRow(matrix[row * (count + 1)], velocity[row]);
            row++;
        }
    }
}

} // namespace rage
