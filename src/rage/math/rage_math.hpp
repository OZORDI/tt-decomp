/**
 * rage_math.hpp — vectors and matrices whose size is chosen at run time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <memory>

namespace rage {

struct MatrixMND;

/** Vector of integers  [vtable @ 0x82078F48]. */
struct VectorNI {
    explicit VectorNI(int16_t dimension);  // @ 0x8241DDC8
    virtual ~VectorNI() = default;         // [0] @ 0x8241DD60

    int16_t                    m_dimension;  // +0x04
    std::unique_ptr<int32_t[]> m_pData;      // +0x08
};

/** Vector of doubles  [vtable @ 0x82078F54]. */
struct VectorND {
    explicit VectorND(int16_t dimension);  // @ 0x8241DEF8
    virtual ~VectorND() = default;         // [0] @ 0x8241DE90

    double DotColumn(int32_t unused, int16_t lastRow, const MatrixMND& matrix, int32_t column) const;  // @ 0x8241DFC8

    int16_t                   m_dimension;  // +0x04
    std::unique_ptr<double[]> m_pData;      // +0x08
};

/** Matrix of doubles, stored row by row in one block  [vtable @ 0x82078F3C]. */
struct MatrixMND {
    MatrixMND() = default;
    explicit MatrixMND(int16_t rows, int16_t cols = 1);  // @ 0x8241E118
    MatrixMND(const MatrixMND&) = delete;
    MatrixMND& operator=(const MatrixMND&) = delete;
    virtual ~MatrixMND();                                // [0] @ 0x8241E0A0

    /** Gives the matrix new memory of another size, filled with 0. @ 0x8241E2B0 */
    int32_t Resize(int16_t rows, int16_t cols);

    /** The smaller one of the products with the own transpose: M * Mt if M is wider than high, else Mt * M. @ 0x8241E458 */
    int32_t MultiplyByTranspose(MatrixMND* out) const;

    /**
     * Solves this * x = right for every column of right, which is replaced by
     * the solution, as this matrix is by its inverse. Returns 5 if there is
     * none, else 0. @ 0x8241E650
     */
    int32_t Solve(MatrixMND* right);

    /** The same for a single column. @ 0x8241EBF0 */
    int32_t Solve(VectorND* right);

    int16_t  m_rows = 0;            // +0x04
    int16_t  m_cols = 0;            // +0x06
    double** m_pRowPtrs = nullptr;  // +0x08  start of each row; the first one is the block

private:
    void Allocate();
};

}  // namespace rage
