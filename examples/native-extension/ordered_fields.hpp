#pragma once

#include <array>
#include <cmath>
#include <stdexcept>

namespace ordered_fields {

using Pentarnion = std::array<double, 5>;

inline Pentarnion add(const Pentarnion& a, const Pentarnion& b) {
    Pentarnion value{};
    for (std::size_t k = 0; k < value.size(); ++k) value[k] = a[k] + b[k];
    return value;
}

inline Pentarnion scale(double scalar, const Pentarnion& p) {
    Pentarnion value{};
    for (std::size_t k = 0; k < value.size(); ++k) value[k] = scalar * p[k];
    return value;
}

class Algebra {
public:
    explicit Algebra(double gamma) {
        if (!std::isfinite(gamma) || gamma < 0.0 || gamma > 1.0)
            throw std::domain_error("A_gamma_v1 requires gamma in [0,1].");

        for (std::size_t k = 0; k < 5; ++k) {
            table_[0][k][k] = 1.0;
            table_[k][0][k] = 1.0;
        }
        for (std::size_t k = 1; k < 5; ++k) table_[k][k][0] = -1.0;

        const double kappa = 1.0 / std::sqrt(1.0 + gamma * gamma);
        const double sigma = gamma * kappa;
        const double halfRoot = 1.0 / std::sqrt(2.0);
        antiPair(1, 2, {0, 0, 0, kappa, sigma});
        antiPair(1, 3, {0, 0, -kappa, 0, -sigma});
        antiPair(2, 3, {0, kappa, 0, 0, sigma});
        antiPair(1, 4, {0, 0, -halfRoot, -halfRoot, 0});
        antiPair(2, 4, {0, -halfRoot, 0, -halfRoot, 0});
        antiPair(3, 4, {0, -halfRoot, -halfRoot, 0, 0});
    }

    Pentarnion multiply(const Pentarnion& a, const Pentarnion& b) const {
        std::array<long double, 5> total{};
        for (std::size_t i = 0; i < 5; ++i) {
            for (std::size_t j = 0; j < 5; ++j) {
                const long double factor = static_cast<long double>(a[i]) * b[j];
                for (std::size_t k = 0; k < 5; ++k) total[k] += factor * table_[i][j][k];
            }
        }
        Pentarnion result{};
        for (std::size_t k = 0; k < 5; ++k) result[k] = static_cast<double>(total[k]);
        return result;
    }

    Pentarnion rhs(const Pentarnion& p, const Pentarnion& a, const Pentarnion& b, double eta) const {
        const auto linear = multiply(a, p);
        const auto rightGrouped = multiply(b, multiply(p, p));
        const auto leftGrouped = multiply(multiply(b, p), p);
        return add(add(linear, scale(1.0 - eta, rightGrouped)), scale(eta, leftGrouped));
    }

    Pentarnion direction(const Pentarnion& p, const Pentarnion& h, const Pentarnion& a,
                         const Pentarnion& b, double eta) const {
        const auto linear = multiply(a, h);
        const auto rightGrouped = multiply(b, add(multiply(h, p), multiply(p, h)));
        const auto leftGrouped = add(multiply(multiply(b, h), p), multiply(multiply(b, p), h));
        return add(add(linear, scale(1.0 - eta, rightGrouped)), scale(eta, leftGrouped));
    }

private:
    void antiPair(std::size_t i, std::size_t j, const Pentarnion& coordinates) {
        table_[i][j] = coordinates;
        table_[j][i] = scale(-1.0, coordinates);
    }

    std::array<std::array<Pentarnion, 5>, 5> table_{};
};

} // namespace ordered_fields
