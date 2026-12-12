#pragma once

#include "symbolic_quadratic_field.hpp"

#include <cstdint>

namespace penta::symbolic::core::modular_matrix {
using Json = nlohmann::json;
using Residue = std::int64_t;
using ResidueMatrix = quadratic_field::CertifiedMatrix<Residue>;

inline constexpr Residue maximumPrime = 2147483647;
inline constexpr std::size_t maximumDimension = 16;
inline constexpr unsigned coefficientBits = 4096;

class PrimeField {
public:
    PrimeField(ScalarContext& context, Residue prime) : context_(context), prime_(prime) {
        if (prime_ < 2 || prime_ > maximumPrime || !isPrime())
            throw Error(1, "The modulus must be a prime integer from 2 to 2147483647.");
    }

    Residue add(Residue a, Residue b) const {
        context_.tick();
        const auto sum = a + b;
        return sum >= prime_ ? sum - prime_ : sum;
    }

    Residue multiply(Residue a, Residue b) const {
        context_.tick();
        // Both residues have at most 31 significant bits, so their product
        // fits in signed 64-bit arithmetic without platform extensions.
        return a * b % prime_;
    }

    Residue negate(Residue value) const {
        context_.tick();
        return value == 0 ? 0 : prime_ - value;
    }

    Residue reciprocal(Residue value) const {
        if (value == 0) throw Error(4, "A zero modular pivot cannot be inverted.");
        Residue result = 1;
        // Fermat inversion is used only after exact primality testing.
        for (auto exponent = prime_ - 2; exponent != 0; exponent >>= 1) {
            if (exponent & 1) result = multiply(result, value);
            value = multiply(value, value);
        }
        return result;
    }

private:
    ScalarContext& context_;
    Residue prime_;

    bool isPrime() const {
        if (prime_ % 2 == 0) return prime_ == 2;
        for (Residue divisor = 3; divisor * divisor <= prime_; divisor += 2) {
            context_.tick();
            if (prime_ % divisor == 0) return false;
        }
        return true;
    }
};

inline ResidueMatrix readMatrix(ScalarContext& context, const Json& entries,
                                std::size_t rows, std::size_t columns, Residue prime) {
    const auto exactIntegerInput = [&] {
        return !context.complex() && !context.approximate() && context.conditions().empty();
    };
    if (!exactIntegerInput())
        throw Error(1, "A modular matrix requires unconditionally exact integers.");
    if (!entries.is_array() || entries.size() != rows * columns)
        throw Error(1, "The modular matrix entries do not match the declared shape.");
    ResidueMatrix matrix(rows, columns);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries.at(i);
        if (!entry.is_string() && !entry.is_number_integer())
            throw Error(1, "A modular matrix requires an exact integer in every entry.");
        const auto value = entry.is_string() ? context.parse(entry.get_ref<const std::string&>())
                                             : context.rational(entry.dump());
        const auto graph = expressionGraph(context, value);
        if (!exactIntegerInput() || graph.value("kind", std::string{}) != "rational" ||
            graph.at("denominator") != "1")
            throw Error(1, "A modular matrix requires unconditionally exact integers.");
        using quadratic_field::Integer;
        const Integer integer(graph.at("numerator").get_ref<const std::string&>());
        if (integer != 0 && boost::multiprecision::msb(boost::multiprecision::abs(integer)) >= coefficientBits)
            throw Error(7, "A modular matrix coefficient exceeds 4096 bits.");
        Integer reduced = integer % prime;
        if (reduced < 0) reduced += prime;
        matrix.entries[i] = reduced.convert_to<Residue>();
    }
    return matrix;
}

inline Json representation(ScalarContext& context, const ResidueMatrix& matrix) {
    auto entries = Json::array();
    for (const auto entry : matrix.entries) {
        context.tick();
        entries.push_back(std::to_string(entry));
    }
    return {{"entries", std::move(entries)}, {"rows", matrix.rows}, {"columns", matrix.columns}};
}

inline Json execute(ScalarContext& context, const Json& request) {
    const auto rows = request.at("matrix_rows").get<std::size_t>();
    const auto columns = request.at("matrix_columns").get<std::size_t>();
    if (rows < 1 || rows > maximumDimension || columns < 1 || columns > maximumDimension)
        throw Error(1, "Modular matrices support 1 to 16 rows and columns.");
    const auto& modulus = request.at("prime");
    if (!modulus.is_number_integer())
        throw Error(1, "Use an exact integer for the prime modulus.");
    const auto prime = modulus.get<Residue>();
    PrimeField field(context, prime);
    const auto original = readMatrix(context, request.at("entries"), rows, columns, prime);
    const auto reduction = quadratic_field::exactReduce(field, original);
    quadratic_field::checkReduction(field, original, reduction);
    const auto kernel = quadratic_field::exactRightKernel(field, reduction);
    if (quadratic_field::exactProduct(field, original, kernel) != ResidueMatrix(rows, kernel.columns))
        throw Error(4, "The modular right nullspace failed verification.");

    // The identity on free coordinates separately certifies independence.
    std::size_t freeIndex = 0;
    for (std::size_t column = 0; column < columns; ++column) {
        if (std::binary_search(reduction.pivots.begin(), reduction.pivots.end(), column)) continue;
        for (std::size_t index = 0; index < kernel.columns; ++index)
            if (kernel(column, index) != static_cast<Residue>(index == freeIndex))
                throw Error(4, "The modular right nullspace lost a free-coordinate identity.");
        ++freeIndex;
    }

    auto result = representation(context, reduction.rref);
    auto pivots = Json::array();
    for (const auto column : reduction.pivots) pivots.push_back(column + 1);
    result.update({{"row_transform", representation(context, reduction.transform)},
                   {"row_transform_inverse", representation(context, reduction.inverse)},
                   {"nullspace", representation(context, kernel)},
                   {"prime", prime}, {"rank", reduction.pivots.size()}, {"nullity", kernel.columns},
                   {"pivot_columns", std::move(pivots)}, {"coefficient_domain", "GF(p)"},
                   {"residue_convention", "least_nonnegative"}, {"execution", "completed"},
                   {"verification", "exact_identity_checked"}, {"evidence", "exact_identity_checked"},
                   {"coverage", "complete_for_declared_scope"}, {"representation", "prime_field_rref"},
                   {"modular_matrix_format_version", 1}});
    return result;
}
}
