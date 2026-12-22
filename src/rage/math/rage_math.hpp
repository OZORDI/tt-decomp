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

    double DotColumn(int16_t lastRow, const MatrixMND& matrix, int32_t column) const;  // @ 0x8241DFC8

    int16_t                   m_dimension;  // +0x04
    std::unique_ptr<double[]> m_pData;      // +0x08
};

/** Matrix of doubles, stored row by row in one block  [vtable @ 0x82078F3C]. */
struct MatrixMND {
    explicit MatrixMND(int16_t rows, int16_t cols = 1);  // @ 0x8241E118
    virtual ~MatrixMND() = default;                      // [0] @ 0x8241E0A0

    int16_t                    m_rows;      // +0x04
    int16_t                    m_cols;      // +0x06
    std::unique_ptr<double*[]> m_pRowPtrs;  // +0x08  start of each row; the first one is the block

private:
    std::unique_ptr<double[]> m_pBlock;  // Not in the original, which frees m_pRowPtrs[0].
};

}  // namespace rage
