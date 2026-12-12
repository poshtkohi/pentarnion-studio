#include "symbolic_rational_canonical.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::quadratic_field::Rational;
using penta::symbolic::core::rational_canonical::execute;
using nlohmann::json;
using Matrix = std::vector<std::vector<Rational>>;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

json request(std::size_t rows, std::size_t columns, json entries) {
    return {{"matrix_rows", rows}, {"matrix_columns", columns}, {"entries", std::move(entries)}};
}

json run(const json& input) {
    ScalarContext context;
    return execute(context, input);
}

Matrix read(const json& data) {
    const auto rows = data.at("rows").get<std::size_t>();
    const auto columns = data.at("columns").get<std::size_t>();
    const auto& entries = data.at("entries");
    check(entries.size() == rows * columns, "Wrong shape for a rational canonical matrix.");
    Matrix result(rows, std::vector<Rational>(columns));
    for (std::size_t row = 0; row < rows; ++row)
        for (std::size_t col = 0; col < columns; ++col)
            result[row][col] = Rational(entries.at(row * columns + col).get<std::string>());
    return result;
}

Matrix product(const Matrix& a, const Matrix& b) {
    Matrix output(a.size(), std::vector<Rational>(b[0].size()));
    for (std::size_t row = 0; row < a.size(); ++row)
        for (std::size_t col = 0; col < b[0].size(); ++col)
            for (std::size_t k = 0; k < b.size(); ++k)
                output[row][col] += a[row][k] * b[k][col];
    return output;
}

Matrix identity(std::size_t n) {
    Matrix result(n, std::vector<Rational>(n));
    for (std::size_t i = 0; i < n; ++i) result[i][i] = 1;
    return result;
}

void verify(const Matrix& matrix, const json& output) {
    check(output.at("execution") == "completed" && output.at("evidence") == "exact_identity_checked" &&
          output.at("coefficient_domain") == "Q", "No verified rational canonical result.");
    const auto value = read(output);
    const auto basis = read(output.at("similarity"));
    const auto inverse = read(output.at("similarity_inverse"));
    const auto unit = identity(matrix.size());
    check(product(matrix, basis) == product(basis, value), "Independent similarity check failed.");
    check(product(basis, inverse) == unit && product(inverse, basis) == unit,
          "Independent inverse checks failed.");

    // Compute the characteristic polynomial independently by the
    // Faddeev-LeVerrier recurrence over exact rationals.
    const auto coefficients = read(output.at("characteristic_coefficients"));
    const auto n = matrix.size();
    auto B = unit;
    check(coefficients.size() == n+1 && coefficients[n][0] == 1, "Invalid characteristic polynomial.");
    for (std::size_t k = 1; k <= n; ++k) {
        B = product(matrix, B);
        Rational trace;
        for (std::size_t i = 0; i < n; ++i) trace += B[i][i];
        const Rational coefficient = -trace / k;
        check(coefficient == coefficients[n-k][0], "Characteristic polynomial disagrees with trace recurrence.");
        for (std::size_t i = 0; i < n; ++i) B[i][i] += coefficient;
    }
}

json requestMatrix(const Matrix& matrix) {
    json entries = json::array();
    for (const auto& row : matrix)
        for (const auto& value : row) entries.push_back(value.str());
    return request(matrix.size(), matrix[0].size(), std::move(entries));
}

void mixedAndDegenerate() {
    const Matrix split{{1,Rational("1/2"),0,0},{0,1,0,0},{0,0,2,0},{0,0,0,1}};
    const auto result = run(requestMatrix(split));
    verify(split, result);
    check(result.at("block_count") == 2 &&
          read(result.at("invariant_degrees")) == Matrix{{1},{3}} &&
          read(result.at("invariant_coefficients")) == Matrix{{-1,1,0,0},{-2,5,-4,1}} &&
          read(result.at("minimal_coefficients")) == Matrix{{-2},{5},{-4},{1}},
          "Repeated eigenvalues with mixed block sizes gave wrong invariant factors.");

    const Matrix zero(3, std::vector<Rational>(3));
    const auto zeroResult = run(requestMatrix(zero));
    verify(zero, zeroResult);
    check(zeroResult.at("block_count") == 3 &&
          read(zeroResult.at("minimal_coefficients")) == Matrix{{0},{1}},
          "Zero matrix should have three linear blocks.");

    const Matrix distinct{{2,0},{0,3}};
    const auto distinctResult = run(requestMatrix(distinct));
    verify(distinct, distinctResult);
    check(distinctResult.at("block_count") == 1 &&
          read(distinctResult.at("minimal_coefficients")) == Matrix{{6},{-5},{1}},
          "A nondividing pair of diagonal factors must merge into one block.");

    const auto huge = run(request(1, 1, {"2^80/3+1"}));
    check(read(huge.at("minimal_coefficients"))[0][0] == Rational("-1208925819614629174706179/3"),
          "A beyond-binary64 rational did not retain its exact numerator.");
}

void invariantUnderSimilarity() {
    // Factors x²+1, x²+1 and (x²+1)(x²+2), with irreducible quadratic
    // factors over Q. Make the original representation dense by conjugation.
    Matrix canonical(8, std::vector<Rational>(8));
    canonical[1][0] = 1;
    canonical[3][2] = 1;
    canonical[0][1] = -1;
    canonical[2][3] = -1;
    canonical[5][4] = 1;
    canonical[6][5] = 1;
    canonical[7][6] = 1;
    canonical[4][7] = -2;
    canonical[6][7] = -3;

    auto similar = canonical;
    for (std::size_t index = 0; index < 8; ++index) {
        const std::size_t other = (index+3)%8;
        const Rational multiple = Rational(index+1)/2;
        for (std::size_t row = 0; row < 8; ++row) similar[row][index] += multiple*similar[row][other];
        for (std::size_t col = 0; col < 8; ++col) similar[other][col] -= multiple*similar[index][col];
    }
    const auto result = run(requestMatrix(similar));
    verify(similar, result);
    check(read(result) == canonical &&
          read(result.at("invariant_degrees")) == Matrix{{2},{2},{4}} &&
          read(result.at("minimal_coefficients")) == Matrix{{2},{0},{3},{0},{1}},
          "Rational canonical form changed under a change of basis.");
}

void randomizedMatrices() {
    std::uint32_t state = 0x70d5ab1cu;
    for (int iteration = 0; iteration < 60; ++iteration) {
        Matrix matrix(4, std::vector<Rational>(4));
        for (auto& row : matrix) {
            for (auto& value : row) {
                state = state*1664525u+1013904223u;
                value = Rational(static_cast<int>((state>>16)%17)-8) / (1+(state%3));
            }
        }
        if (iteration % 3 == 0) matrix[3] = matrix[1];
        verify(matrix, run(requestMatrix(matrix)));
    }
}

template<class Callable> void reject(Callable call, int expected) {
    try { call(); }
    catch (const Error& error) {
        check(error.status == expected, "An invalid input produced the wrong diagnostic.");
        return;
    }
    throw std::runtime_error("An invalid rational canonical input was accepted.");
}

void rejectsInvalidMatrices() {
    reject([] { run(request(1, 2, {1,2})); }, 1);
    reject([] { run(request(9, 9, json::array())); }, 1);
    reject([] { run(request(1, 1, {1.25})); }, 1);
    reject([] { run(request(1, 1, {"sqrt(2)"})); }, 1);
    reject([] { run(request(1, 1, {"x/x"})); }, 1);
    reject([] {
        ScalarContext context(false, [](std::size_t) { throw Error(6, "cancelled by test host"); });
        execute(context, request(2, 2, {1,1,0,2}));
    }, 6);
}
}

int main() {
    try {
        mixedAndDegenerate();
        invariantUnderSimilarity();
        randomizedMatrices();
        rejectsInvalidMatrices();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
