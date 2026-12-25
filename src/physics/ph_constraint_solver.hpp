/**
 * ph_constraint_solver.hpp — equations for the impulses at contacts and joint
 * limits, and two iterative solvers for them. Private to src/physics.
 *
 * Rows of the system: velocity = matrix * solution + rightSide. A plain row is
 * solved for velocity 0 with a solution that is not negative. A contact has
 * three rows: the normal and two friction directions. The solution is the
 * impulse with the sign turned.
 */
#pragma once

#include <initializer_list>

#include "ph_bound_layout.hpp"
#include "ph_heap.hpp"

namespace rage {

/** Values of phConstraintSolver::m_pRowKind that are not a row index. */
enum phConstraintRowKind : int32_t {
    PH_ROW_UNILATERAL = -1,  // plain row, or the normal of a contact
    PH_ROW_BILATERAL = -2,   // first of three rows without limits
    // else a friction row: the first one holds the index of the normal's row,
    // the second one that of the first
};

/** Working memory of a system. The arrays have one entry for each row. */
struct phConstraintSolver {
    uint32_t m_pMatrix;         // +0x00  float[m_count * m_count]
    uint32_t m_pRightSide;      // +0x04  float[]
    uint32_t m_pVelocity;       // +0x08  float[]  of the solution
    uint32_t m_pFriction;       // +0x0C  float[]  coefficient, for friction rows
    uint32_t m_pSolution;       // +0x10  float[]
    uint32_t m_pBlockInverses;  // +0x14  float[3 * rows]
    uint32_t m_pWorkSolution;   // +0x18  float[]
    uint32_t m_pWorkVelocity;   // +0x1C  float[]
    uint32_t m_pRowKind;        // +0x20  int32_t[]
    int32_t  m_count;           // +0x24
    int32_t  m_capacity;        // +0x28
    uint8_t  m_hasWorkSolution; // +0x2C  m_pWorkSolution is where to start from
    uint8_t  m_paddingAfterHasWorkSolution[3];  // +0x2D

    void Construct(int32_t capacity);                                         // @ 0x82351818
    /** Frees the arrays. Inlined in the original. */
    void Destruct() {
        for (const uint32_t array : {m_pMatrix, m_pRightSide, m_pSolution, m_pBlockInverses, m_pWorkSolution,
                                     m_pWorkVelocity, m_pVelocity, m_pFriction, m_pRowKind}) {
            rage_free(phGuestPtr(array));
        }
    }
    void Clear();                                                             // @ 0x82351A58
    void AddBlock(int columnBlock, int rowBlock, const phMat44* block);       // @ 0x82351B90
    void RemoveFrictionRows(int contactCount, int otherCount);                // @ 0x82351C18

    /** Solves by sweeps over the rows. Returns the number of sweeps. @ 0x823501D8 */
    static int32_t SolveBySweeps(int32_t count, const float* matrix, const float* rightSide, const int32_t* rowKind,
                                 const float* friction, float* solution, float* velocity, float* residual,
                                 float* workSolution, float* workVelocity, bool hasWorkSolution, float unused,
                                 int32_t unused2);

    /** Solves the row or contact with the largest error first. @ 0x82350BF0 */
    static void SolveLargestFirst(int32_t count, const float* matrix, const float* rightSide, const int32_t* rowKind,
                                  const float* friction, float* solution, float* blockInverses, float* velocity,
                                  float* change, float unused, float unused2, int32_t iterationsPerBlock);
};
static_assert(sizeof(phConstraintSolver) == 0x30, "phConstraintSolver");

} // namespace rage

extern rage::phConstraintSolver g_phConstraintSolver;  // @ 0x825F3828
extern uint8_t g_phOverRelax;                          // @ 0x82606637
