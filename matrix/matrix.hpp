#pragma once

#include <algorithm>
#include <array>
#include <sstream>
#include <type_traits>

namespace Details {
constexpr bool isPrime(size_t n) {
    if (n <= 1) {
        return false;
    }
    for (size_t i = 2; i * i <= n; ++i) {
        if (n % i == 0) {
            return false;
        }
    }
    return true;
}
}  // namespace Details

template <size_t Mod>
class Residue;

template <size_t Rows, size_t Cols, typename Field>
class Matrix;

template <size_t Rows, typename Field>
using SquareMatrix = Matrix<Rows, Rows, Field>;

template <typename E, typename Field>
class MatrixExpression;

template <typename E1, typename E2, typename Field>
class MatrixSum;

template <typename E1, typename E2, typename Field>
class MatrixSubtraction;

template <typename E1, typename E2, typename Field>
class MatrixProduct;

template <typename E, typename Field>
class MatrixOnFieldProduct;

template <size_t Mod>
class Residue final {
public:
    Residue() = default;

    Residue(const Residue&) = default;

    Residue& operator=(const Residue&) = default;

    Residue(int);

    explicit operator int() const;

    Residue& operator+=(const Residue&);

    Residue& operator-=(const Residue&);

    Residue& operator*=(const Residue&);

    Residue& operator/=(const Residue&)
        requires(Details::isPrime(Mod));

    Residue& pow(size_t);

    friend bool operator==(const Residue& lhs, const Residue& rhs) = default;

private:
    size_t residue_{0};

    void normalize_();

    static size_t reciprocal_(size_t);
};

template <size_t Mod>
Residue<Mod> operator+(const Residue<Mod>&, const Residue<Mod>&);

template <size_t Mod>
Residue<Mod> operator-(const Residue<Mod>&, const Residue<Mod>&);

template <size_t Mod>
Residue<Mod> operator*(const Residue<Mod>&, const Residue<Mod>&);

template <size_t Mod>
Residue<Mod> operator/(const Residue<Mod>&, const Residue<Mod>&)
    requires(Details::isPrime(Mod));

template <size_t Rows, size_t Cols, typename Field>
class Matrix final : public MatrixExpression<Matrix<Rows, Cols, Field>, Field> {
public:
    Matrix() = default;

    Matrix(const Matrix&) = default;

    Matrix(const std::initializer_list<std::initializer_list<Field>>&);

    Matrix& operator=(const Matrix&) = default;

    void swap(Matrix&) noexcept;

    template <typename E>
        requires(Rows == E::kRows && Cols == E::kColumns)
    Matrix(const MatrixExpression<E, Field>&);

    Matrix& operator+=(const Matrix&);

    Matrix& operator-=(const Matrix&);

    Matrix& operator*=(const Field&);

    Matrix& operator*=(const Matrix<Cols, Cols, Field>&);

    Field det() const
        requires(Rows == Cols);

    Matrix<Cols, Rows, Field> transposed() const;

    size_t rank() const;

    Matrix inverted() const
        requires(Rows == Cols);

    void invert()
        requires(Rows == Cols);

    Field trace() const
        requires(Rows == Cols);

    std::array<Field, Cols> getRow(size_t) const;

    std::array<Field, Rows> getColumn(size_t) const;

    const Field& operator[](size_t, size_t) const;

    Field& operator[](size_t, size_t);

    static Matrix<Rows, Rows, Field> unityMatrix()
        requires(Rows == Cols);

    static constexpr bool kIsLeaf = true;
    static constexpr size_t kRows = Rows;
    static constexpr size_t kColumns = Cols;

private:
    std::array<std::array<Field, Cols>, Rows> data_{};

    inline static const Field kZero = Field{0};
    inline static const Field kOne = Field{1};

    enum TypeOperation { isDet, isRank };

    template <TypeOperation Type, typename Result>
    void toTriangleMatrix(Result& result);
};

template <typename E, typename Field>
class MatrixExpression {
public:
    static constexpr bool kIsLeaf = false;
    static constexpr size_t kRows = E::kRows;
    static constexpr size_t kColumns = E::kColumns;

    decltype(auto) operator[](size_t, size_t) const;

    template <typename E2>
        requires(kRows == E2::kRows && kColumns == E2::kColumns)
    friend MatrixSum<E, E2, Field> operator+(const MatrixExpression<E, Field>& lhs,
                                             const MatrixExpression<E2, Field>& rhs) {
        auto result =
            MatrixSum<E, E2, Field>(static_cast<const E&>(lhs), static_cast<const E2&>(rhs));
        return result;
    }

    template <typename E2>
        requires(kRows == E2::kRows && kColumns == E2::kColumns)
    friend MatrixSubtraction<E, E2, Field> operator-(const MatrixExpression<E, Field>& lhs,
                                                     const MatrixExpression<E2, Field>& rhs) {
        auto result = MatrixSubtraction<E, E2, Field>(static_cast<const E&>(lhs),
                                                      static_cast<const E2&>(rhs));
        return result;
    }

    template <typename E2>
        requires(kColumns == E2::kRows)
    friend MatrixProduct<E, E2, Field> operator*(const MatrixExpression<E, Field>& lhs,
                                                 const MatrixExpression<E2, Field>& rhs) {
        auto result =
            MatrixProduct<E, E2, Field>(static_cast<const E&>(lhs), static_cast<const E2&>(rhs));
        return result;
    }

    friend MatrixOnFieldProduct<E, Field> operator*(const Field& scalar,
                                                    const MatrixExpression<E, Field>& matrix) {
        auto result = MatrixOnFieldProduct<E, Field>(scalar, static_cast<const E&>(matrix));
        return result;
    }

    friend MatrixOnFieldProduct<E, Field> operator*(const MatrixExpression<E, Field>& matrix,
                                                    const Field& scalar) {
        auto result = MatrixOnFieldProduct<E, Field>(scalar, static_cast<const E&>(matrix));
        return result;
    }

    template <typename E2>
        requires(kRows == E2::kRows && kColumns == E2::kColumns)
    friend bool operator==(const MatrixExpression& lhs, const MatrixExpression<E2, Field>& rhs) {
        for (size_t i = 0; i < kRows; ++i) {
            for (size_t j = 0; j < kColumns; ++j) {
                if (!(lhs[i, j] == rhs[i, j])) {
                    return false;
                }
            }
        }
        return true;
    }
};

template <typename E1, typename E2, typename Field>
class MatrixSum final : public MatrixExpression<MatrixSum<E1, E2, Field>, Field> {
private:
    std::conditional_t<E1::kIsLeaf, const E1&, const E1> lhs_;
    std::conditional_t<E2::kIsLeaf, const E2&, const E2> rhs_;
    //  E1 lhs_;
    //  E2 rhs_;

public:
    static constexpr bool kIsLeaf = false;
    static constexpr size_t kRows = E1::kRows;
    static constexpr size_t kColumns = E1::kColumns;

    MatrixSum(const E1&, const E2&);

    Field operator[](size_t, size_t) const;
};

template <typename E1, typename E2, typename Field>
class MatrixSubtraction final : public MatrixExpression<MatrixSubtraction<E1, E2, Field>, Field> {
private:
    std::conditional_t<E1::kIsLeaf, const E1&, const E1> lhs_;
    std::conditional_t<E2::kIsLeaf, const E2&, const E2> rhs_;
    //  E1 lhs_;
    //  E2 rhs_;

public:
    static constexpr bool kIsLeaf = false;
    static constexpr size_t kRows = E1::kRows;
    static constexpr size_t kColumns = E1::kColumns;

    MatrixSubtraction(const E1&, const E2&);

    Field operator[](size_t, size_t) const;
};

template <typename E1, typename E2, typename Field>
class MatrixProduct final : public MatrixExpression<MatrixProduct<E1, E2, Field>, Field> {
private:
    std::conditional_t<E1::kIsLeaf, const E1&, const E1> lhs_;
    std::conditional_t<E2::kIsLeaf, const E2&, const E2> rhs_;
    //  E1 lhs_;
    //  E2 rhs_;

public:
    static constexpr bool kIsLeaf = false;
    static constexpr size_t kRows = E1::kRows;
    static constexpr size_t kColumns = E2::kColumns;

    MatrixProduct(const E1&, const E2&);

    Field operator[](size_t, size_t) const;
};

template <typename E, typename Field>
class MatrixOnFieldProduct final : public MatrixExpression<MatrixOnFieldProduct<E, Field>, Field> {
private:
    const Field& scalar_;
    std::conditional_t<E::kIsLeaf, const E&, const E> matrix_;
    //  Field scalar_;
    //  E matrix_;

public:
    static constexpr bool kIsLeaf = false;
    static constexpr size_t kRows = E::kRows;
    static constexpr size_t kColumns = E::kColumns;

    MatrixOnFieldProduct(const Field&, const E&);

    Field operator[](size_t, size_t) const;
};

#include "matrix.tpp"
