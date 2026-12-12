#pragma once

#include <boost/multiprecision/cpp_int.hpp>

namespace penta::algebra::exact_quadratic {

using Integer = boost::multiprecision::cpp_int;
using Rational = boost::multiprecision::cpp_rational;

struct Number {
    Rational scalar{};
    Rational radical{};
    bool operator==(const Number&) const = default;
};

[[nodiscard]] inline Number add(const Number& left, const Number& right) {
    return {left.scalar + right.scalar, left.radical + right.radical};
}

[[nodiscard]] inline Number negate(const Number& value) {
    return {-value.scalar, -value.radical};
}

[[nodiscard]] inline Number multiply(const Number& left, const Number& right, const Rational& radicand) {
    return {left.scalar * right.scalar + radicand * left.radical * right.radical,
            left.scalar * right.radical + left.radical * right.scalar};
}

[[nodiscard]] inline Rational norm(const Number& value, const Rational& radicand) {
    return value.scalar * value.scalar - radicand * value.radical * value.radical;
}

}

