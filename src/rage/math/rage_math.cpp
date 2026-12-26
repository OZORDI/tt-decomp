/**
 * rage_math.cpp — vectors and matrices whose size is chosen at run time
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_math.hpp"

#include <cmath>
#include <utility>

namespace rage {

/** VectorNI::VectorNI @ 0x8241DDC8 | size: 0xC8 — every element is 0. */
VectorNI::VectorNI(int16_t dimension) : m_dimension(dimension), m_pData(std::make_unique<int32_t[]>(dimension)) {}

/** VectorND::VectorND @ 0x8241DEF8 | size: 0xCC — every element is 0. */
VectorND::VectorND(int16_t dimension) : m_dimension(dimension), m_pData(std::make_unique<double[]>(dimension)) {}

/**
 * VectorND::DotColumn @ 0x8241DFC8 | size: 0xD8
 *
 * Product of this vector, as a row, with a column of the matrix. lastRow is included. The first parameter is
 * not read. The original handles four elements per iteration in the same order.
 */
double VectorND::DotColumn(int32_t /*unused*/, int16_t lastRow, const MatrixMND& matrix,
                           int32_t column) const {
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
MatrixMND::MatrixMND(int16_t rows, int16_t cols) : m_rows(rows), m_cols(cols) {
    Allocate();
}

/** MatrixMND::~MatrixMND @ 0x8241E0A0 | size: 0x74 */
MatrixMND::~MatrixMND() {
    if (m_pRowPtrs != nullptr) {
        delete[] m_pRowPtrs[0];
        delete[] m_pRowPtrs;
    }
}

/** Expanded inline. */
void MatrixMND::Allocate() {
    m_pRowPtrs = new double*[m_rows];
    m_pRowPtrs[0] = new double[m_rows * m_cols];
    for (int32_t row = 1; row < m_rows; ++row) {
        m_pRowPtrs[row] = m_pRowPtrs[row - 1] + m_cols;
    }
    for (int32_t row = 0; row < m_rows; ++row) {
        for (int32_t column = 0; column < m_cols; ++column) {
            m_pRowPtrs[row][column] = 0.0;
        }
    }
}

/** MatrixMND::Resize @ 0x8241E2B0 | size: 0x1A8 */
int32_t MatrixMND::Resize(int16_t rows, int16_t cols) {
    if (m_pRowPtrs != nullptr) {
        delete[] m_pRowPtrs[0];
        delete[] m_pRowPtrs;
    }
    m_rows = rows;
    m_cols = cols;
    Allocate();
    return 0;
}

/** MatrixMND::MultiplyByTranspose @ 0x8241E458 | size: 0x1F8 */
int32_t MatrixMND::MultiplyByTranspose(MatrixMND* out) const {
    const bool isWide = m_rows < m_cols;
    const int16_t size = isWide ? m_rows : m_cols;
    const int32_t error = out->Resize(size, size);
    if (error != 0) {
        return error;
    }
    for (int32_t i = 0; i < size; ++i) {
        for (int32_t j = 0; j <= i; ++j) {
            double sum = 0.0;
            if (isWide) {
                for (int32_t column = 0; column < m_cols; ++column) {
                    sum = std::fma(m_pRowPtrs[i][column], m_pRowPtrs[j][column], sum);
                }
            } else {
                for (int32_t row = 0; row < m_rows; ++row) {
                    sum = std::fma(m_pRowPtrs[row][i], m_pRowPtrs[row][j], sum);
                }
            }
            out->m_pRowPtrs[i][j] = sum;
            out->m_pRowPtrs[j][i] = sum;
        }
    }
    return 0;
}

/**
 * MatrixMND::Solve @ 0x8241E650 | size: 0x5A0
 *
 * Gauss-Jordan elimination. Each step uses the largest element of the rows
 * and columns that are left.
 */
int32_t MatrixMND::Solve(MatrixMND* right) {
    constexpr int32_t kSingular = 5;

    const int16_t size = m_rows;
    const int32_t rightCols = right->m_cols;
    VectorNI pivotColumns(size);
    VectorNI pivotRows(size);
    VectorNI isDone(size);
    int32_t pivotRow = 0;
    int32_t pivot = 0;
    for (int32_t step = 0; step < size; ++step) {
        double largest = 0.0;
        for (int32_t row = 0; row < size; ++row) {
            if (isDone.m_pData[row] == 1) {
                continue;
            }
            for (int32_t column = 0; column < size; ++column) {
                const double element = std::fabs(m_pRowPtrs[row][column]);
                if (isDone.m_pData[column] == 0 && element >= largest) {
                    largest = element;
                    pivotRow = row;
                    pivot = column;
                }
            }
        }
        ++isDone.m_pData[pivot];

        // Bring the element onto the diagonal.
        if (pivotRow != pivot) {
            for (int32_t column = 0; column < size; ++column) {
                std::swap(m_pRowPtrs[pivotRow][column], m_pRowPtrs[pivot][column]);
            }
            for (int32_t column = 0; column < rightCols; ++column) {
                std::swap(right->m_pRowPtrs[pivotRow][column], right->m_pRowPtrs[pivot][column]);
            }
        }
        pivotRows.m_pData[step] = pivotRow;
        pivotColumns.m_pData[step] = pivot;
        if (m_pRowPtrs[pivot][pivot] == 0.0) {
            return kSingular;
        }

        const double scale = 1.0 / m_pRowPtrs[pivot][pivot];
        m_pRowPtrs[pivot][pivot] = 1.0;
        for (int32_t column = 0; column < size; ++column) {
            m_pRowPtrs[pivot][column] *= scale;
        }
        for (int32_t column = 0; column < rightCols; ++column) {
            right->m_pRowPtrs[pivot][column] *= scale;
        }
        for (int32_t row = 0; row < size; ++row) {
            if (row == pivot) {
                continue;
            }
            // Written so that an element that becomes zero is -0, as in the original.
            const double factor = m_pRowPtrs[row][pivot];
            m_pRowPtrs[row][pivot] = 0.0;
            for (int32_t column = 0; column < size; ++column) {
                m_pRowPtrs[row][column] = -std::fma(m_pRowPtrs[pivot][column], factor, -m_pRowPtrs[row][column]);
            }
            for (int32_t column = 0; column < rightCols; ++column) {
                right->m_pRowPtrs[row][column] =
                    -std::fma(right->m_pRowPtrs[pivot][column], factor, -right->m_pRowPtrs[row][column]);
            }
        }
    }

    // The rows were swapped, so the columns of the inverse have to be.
    for (int32_t step = size - 1; step >= 0; --step) {
        const int32_t row = pivotRows.m_pData[step];
        const int32_t column = pivotColumns.m_pData[step];
        if (row != column) {
            for (int32_t i = 0; i < size; ++i) {
                std::swap(m_pRowPtrs[i][row], m_pRowPtrs[i][column]);
            }
        }
    }
    return 0;
}

/** MatrixMND::Solve @ 0x8241EBF0 | size: 0x150 */
int32_t MatrixMND::Solve(VectorND* right) {
    MatrixMND column(m_rows);
    for (int32_t row = 0; row < m_rows; ++row) {
        column.m_pRowPtrs[row][0] = right->m_pData[row];
    }
    const int32_t error = Solve(&column);
    for (int32_t row = 0; row < m_rows; ++row) {
        right->m_pData[row] = column.m_pRowPtrs[row][0];
    }
    return error;
}

}  // namespace rage
