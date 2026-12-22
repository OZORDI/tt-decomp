/**
 * rage_math.cpp — vectors and matrices whose size is chosen at run time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_math.hpp"

#include <cmath>

namespace rage {

/** VectorNI::VectorNI @ 0x8241DDC8 | size: 0xC8 — every element is 0. */
VectorNI::VectorNI(int16_t dimension) : m_dimension(dimension), m_pData(std::make_unique<int32_t[]>(dimension)) {}

/** VectorND::VectorND @ 0x8241DEF8 | size: 0xCC — every element is 0. */
VectorND::VectorND(int16_t dimension) : m_dimension(dimension), m_pData(std::make_unique<double[]>(dimension)) {}

/**
 * VectorND::DotColumn @ 0x8241DFC8 | size: 0xD8
 *
 * Product of this vector, as a row, with a column of the matrix. lastRow is included. The original has another
 * parameter before lastRow, which it does not use, and handles four elements per iteration in the same order.
 */
double VectorND::DotColumn(int16_t lastRow, const MatrixMND& matrix, int32_t column) const {
    double sum = 0.0;
    for (int32_t row = 0; row <= lastRow; ++row) {
        sum = std::fma(m_pData[row], matrix.m_pRowPtrs[row][column], sum);
    }
    return sum;
}

/**
 * MatrixMND::MatrixMND @ 0x8241E118 | size: 0x194
 *
 * Every element is 0. The number of columns is a constant 1 in the original function, whose only caller needs no other.
 */
MatrixMND::MatrixMND(int16_t rows, int16_t cols)
    : m_rows(rows),
      m_cols(cols),
      m_pRowPtrs(std::make_unique<double*[]>(rows)),
      m_pBlock(std::make_unique<double[]>(static_cast<size_t>(rows) * cols)) {
    for (int32_t row = 0; row < rows; ++row) {
        m_pRowPtrs[row] = &m_pBlock[static_cast<size_t>(row) * cols];
    }
}

}  // namespace rage
