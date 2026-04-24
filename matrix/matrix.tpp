#pragma once

#include "matrix.hpp"

// Residue
template <size_t Mod>
Residue<Mod>::Residue(int value)
    : residue_((value % static_cast<int>(Mod) + static_cast<int>(Mod)) % static_cast<int>(Mod)) {
}

template <size_t Mod>
Residue<Mod>::operator int() const {
    return static_cast<int>(residue_);
}

template <size_t Mod>
Residue<Mod>& Residue<Mod>::operator+=(const Residue& other) {
    residue_ += other.residue_;
    normalize_();
    return *this;
}

template <size_t Mod>
Residue<Mod>& Residue<Mod>::operator-=(const Residue& other) {
    residue_ += Mod - other.residue_;
    normalize_();
    return *this;
}

template <size_t Mod>
Residue<Mod>& Residue<Mod>::operator*=(const Residue& other) {
    residue_ *= other.residue_;
    normalize_();
    return *this;
}

template <size_t Mod>
Residue<Mod>& Residue<Mod>::operator/=(const Residue& other)
    requires(Details::isPrime(Mod))
{
    if (other.residue_ == 0) {
        throw std::runtime_error("Residue: divide by zero");
    }
    residue_ *= reciprocal_(other.residue_);
    normalize_();
    return *this;
}

template <size_t Mod>
Residue<Mod>& Residue<Mod>::pow(size_t degree) {
    if (residue_ == 1ull) {
        return *this;
    }
    size_t result = 1ull;
    while (degree > 0ll) {
        if (degree & 1ll) {
            result *= residue_;
            result %= Mod;
            --degree;
        } else {
            residue_ *= residue_;
            residue_ %= Mod;
            degree >>= 1ll;
        }
    }
    residue_ = result;
    return *this;
}

template <size_t Mod>
void Residue<Mod>::normalize_() {
    residue_ = (residue_ % Mod + Mod) % Mod;
}

template <size_t Mod>
size_t Residue<Mod>::reciprocal_(size_t value) {
    Residue cur(value);
    cur.pow(Mod - 2);
    return cur.residue_;
}

template <size_t Mod>
Residue<Mod> operator+(const Residue<Mod>& lhs, const Residue<Mod>& rhs) {
    Residue<Mod> result = lhs;
    result += rhs;
    return result;
}

template <size_t Mod>
Residue<Mod> operator-(const Residue<Mod>& lhs, const Residue<Mod>& rhs) {
    Residue<Mod> result = lhs;
    result -= rhs;
    return result;
}

template <size_t Mod>
Residue<Mod> operator*(const Residue<Mod>& lhs, const Residue<Mod>& rhs) {
    Residue<Mod> result = lhs;
    result *= rhs;
    return result;
}

template <size_t Mod>
Residue<Mod> operator/(const Residue<Mod>& lhs, const Residue<Mod>& rhs)
    requires(Details::isPrime(Mod))
{
    Residue<Mod> result = lhs;
    result /= rhs;
    return result;
}

// Matrix
template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field>::Matrix(const std::initializer_list<std::initializer_list<Field>>& init) {
    if (init.size() != Rows) {
        throw std::runtime_error("Matrix initializers must have the same size");
    }
    size_t i = 0;
    for (const auto& row : init) {
        if (row.size() != Cols) {
            throw std::runtime_error("Matrix initializers must have the same size");
        }

        std::copy(row.begin(), row.end(), data_[i].begin());
        ++i;
    }
}

template <size_t Rows, size_t Cols, typename Field>
void Matrix<Rows, Cols, Field>::swap(Matrix& other) noexcept {
    data_.swap(other.data_);
}

template <size_t Rows, size_t Cols, typename Field>
template <typename E>
    requires(Rows == E::kRows && Cols == E::kColumns)
Matrix<Rows, Cols, Field>::Matrix(const MatrixExpression<E, Field>& expr) {
    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Cols; ++j) {
            data_[i][j] = expr[i, j];
        }
    }
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field>& Matrix<Rows, Cols, Field>::operator+=(const Matrix& other) {
    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Cols; ++j) {
            data_[i][j] += other[i, j];
        }
    }
    return *this;
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field>& Matrix<Rows, Cols, Field>::operator-=(const Matrix& other) {
    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Cols; ++j) {
            data_[i][j] -= other[i, j];
        }
    }
    return *this;
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field>& Matrix<Rows, Cols, Field>::operator*=(const Field& scalar) {
    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Cols; ++j) {
            data_[i][j] *= scalar;
        }
    }
    return *this;
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field>& Matrix<Rows, Cols, Field>::operator*=(
    const Matrix<Cols, Cols, Field>& other) {
    *this = *this * other;
    return *this;
}

template <size_t Rows, size_t Cols, typename Field>
Field Matrix<Rows, Cols, Field>::det() const
    requires(Rows == Cols)
{
    Field result = kOne;
    auto copy = *this;
    copy.template toTriangleMatrix<isDet>(result);
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Cols, Rows, Field> Matrix<Rows, Cols, Field>::transposed() const {
    Matrix<Cols, Rows, Field> result;
    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Cols; ++j) {
            result[j, i] = data_[i][j];
        }
    }
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
size_t Matrix<Rows, Cols, Field>::rank() const {
    size_t result = 0;
    auto copy = *this;
    copy.template toTriangleMatrix<isRank>(result);
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Cols, Field> Matrix<Rows, Cols, Field>::inverted() const
    requires(Rows == Cols)
{
    auto result = *this;
    result.invert();
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
void Matrix<Rows, Cols, Field>::invert()
    requires(Rows == Cols)
{
    auto result = Matrix<Rows, Rows, Field>::unityMatrix().data_;

    for (size_t col = 0; col < Rows; ++col) {
        size_t target = col;
        for (size_t i = col; i < Rows; ++i) {
            if (data_[i][col] != 0) {
                target = i;
            }
        }

        if (data_[target][col] == 0) {
            throw std::runtime_error("Matrix has no inverse matrix");
        }
        data_[target].swap(data_[col]);
        result[target].swap(result[col]);

        for (size_t i = 0; i < Rows; ++i) {
            if (i == col) {
                continue;
            }
            Field coef = data_[i][col] / data_[col][col];
            for (size_t j = 0; j < Rows; ++j) {
                data_[i][j] -= data_[col][j] * coef;
                result[i][j] -= result[col][j] * coef;
            }
        }
    }

    for (size_t i = 0; i < Rows; ++i) {
        for (size_t j = 0; j < Rows; ++j) {
            result[i][j] /= data_[i][i];
        }
    }
    data_.swap(result);
}

template <size_t Rows, size_t Cols, typename Field>
Field Matrix<Rows, Cols, Field>::trace() const
    requires(Rows == Cols)
{
    Field result = 0;
    for (size_t i = 0; i < Rows; ++i) {
        result += data_[i][i];
    }
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
std::array<Field, Cols> Matrix<Rows, Cols, Field>::getRow(size_t i) const {
    return data_[i];
}

template <size_t Rows, size_t Cols, typename Field>
std::array<Field, Rows> Matrix<Rows, Cols, Field>::getColumn(size_t j) const {
    std::array<Field, Rows> result;
    for (size_t i = 0; i < Rows; ++i) {
        result[i] = data_[i][j];
    }
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
const Field& Matrix<Rows, Cols, Field>::operator[](size_t i, size_t j) const {
    return data_[i][j];
}

template <size_t Rows, size_t Cols, typename Field>
Field& Matrix<Rows, Cols, Field>::operator[](size_t i, size_t j) {
    return data_[i][j];
}

template <size_t Rows, size_t Cols, typename Field>
Matrix<Rows, Rows, Field> Matrix<Rows, Cols, Field>::unityMatrix()
    requires(Rows == Cols)
{
    Matrix<Rows, Rows, Field> result;
    for (size_t i = 0; i < Rows; ++i) {
        result[i, i] = kOne;
    }
    return result;
}

template <size_t Rows, size_t Cols, typename Field>
template <typename ::Matrix<Rows, Cols, Field>::TypeOperation Type, typename Result>
void Matrix<Rows, Cols, Field>::toTriangleMatrix(Result& result) {
    size_t cur_row = 0;

    for (size_t i = 0; i < Cols; ++i) {
        size_t target = cur_row;
        for (; target < Rows; ++target) {
            if (data_[target][i] != kZero) {
                break;
            }
        }

        if (target == Rows) {
            if constexpr (Type == isDet) {
                result = kZero;
                return;
            }
            continue;
        }

        if (target != cur_row) {
            data_[target].swap(data_[cur_row]);
            if constexpr (Type == isDet) {
                result *= -1;
            }
        }
        if constexpr (Type == isDet) {
            result *= data_[i][i];
        }

        for (size_t j = i + 1; j < Cols; ++j) {
            data_[cur_row][j] /= data_[cur_row][i];
        }
        for (size_t row = 0; row < Rows; ++row) {
            if (row == cur_row || data_[row][i] == kZero) {
                continue;
            }
            for (size_t z = i + 1; z < Cols; ++z) {
                data_[row][z] -= data_[cur_row][z] * data_[row][i];
            }
        }
        ++cur_row;
    }

    if constexpr (Type == isRank) {
        result = cur_row;
    }
}

// MatrixExpression
template <typename E, typename Field>
decltype(auto) MatrixExpression<E, Field>::operator[](size_t i, size_t j) const {
    return static_cast<const E&>(*this)[i, j];
}

// MatrixSum
template <typename E1, typename E2, typename Field>
MatrixSum<E1, E2, Field>::MatrixSum(const E1& lhs, const E2& rhs)
    : lhs_(lhs),
      rhs_(rhs) {
}

template <typename E1, typename E2, typename Field>
Field MatrixSum<E1, E2, Field>::operator[](size_t i, size_t j) const {
    Field result = lhs_[i, j] + rhs_[i, j];
    return result;
}

// MatrixSubtraction
template <typename E1, typename E2, typename Field>
MatrixSubtraction<E1, E2, Field>::MatrixSubtraction(const E1& lhs, const E2& rhs)
    : lhs_(lhs),
      rhs_(rhs) {
}

template <typename E1, typename E2, typename Field>
Field MatrixSubtraction<E1, E2, Field>::operator[](size_t i, size_t j) const {
    Field result = lhs_[i, j] - rhs_[i, j];
    return result;
}

// MatrixProduct
template <typename E1, typename E2, typename Field>
MatrixProduct<E1, E2, Field>::MatrixProduct(const E1& lhs, const E2& rhs)
    : lhs_(lhs),
      rhs_(rhs) {
}

template <typename E1, typename E2, typename Field>
Field MatrixProduct<E1, E2, Field>::operator[](size_t i, size_t j) const {
    Field result(0);
    for (size_t z = 0; z < E1::kColumns; ++z) {
        result += lhs_[i, z] * rhs_[z, j];
    }
    return result;
}

// MatrixOnFieldProduct
template <typename E, typename Field>
MatrixOnFieldProduct<E, Field>::MatrixOnFieldProduct(const Field& scalar, const E& matrix)
    : scalar_(scalar),
      matrix_(matrix) {
}

template <typename E, typename Field>
Field MatrixOnFieldProduct<E, Field>::operator[](size_t i, size_t j) const {
    Field result = matrix_[i, j] * scalar_;
    return result;
}
