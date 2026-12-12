#include "symbolic_smith_form.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::integer_matrix::Integer;
using penta::symbolic::core::integer_matrix::IntegerMatrix;
using penta::symbolic::core::smith::execute;
using nlohmann::json;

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

IntegerMatrix read(const json& data) {
    const auto rows = data.at("rows").get<std::size_t>();
    const auto columns = data.at("columns").get<std::size_t>();
    const auto& entries = data.at("entries");
    check(entries.size() == rows * columns, "Wrong shape for typed Smith output.");
    IntegerMatrix result(rows, std::vector<Integer>(columns));
    for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t c = 0; c < columns; ++c)
            result[r][c] = Integer(entries.at(r * columns + c).get<std::string>());
    return result;
}

Integer determinantSmall(const IntegerMatrix& matrix) {
    if (matrix.size() == 1) return matrix[0][0];
    if (matrix.size() == 2) return matrix[0][0]*matrix[1][1] - matrix[0][1]*matrix[1][0];
    return matrix[0][0]*(matrix[1][1]*matrix[2][2] - matrix[1][2]*matrix[2][1])
         - matrix[0][1]*(matrix[1][0]*matrix[2][2] - matrix[1][2]*matrix[2][0])
         + matrix[0][2]*(matrix[1][0]*matrix[2][1] - matrix[1][1]*matrix[2][0]);
}

void verifyIndependent(const IntegerMatrix& input, const json& result) {
    check(result.at("evidence") == "exact_identity_checked" &&
          result.at("coverage") == "complete_for_declared_scope", "Expected exact verified status.");
    const auto D = read(result);
    const auto U = read(result.at("left_transform"));
    const auto V = read(result.at("right_transform"));
    const auto factors = read(result.at("invariant_factors"));
    check(U.size() == D.size() && U[0].size() == D.size() &&
          V.size() == D[0].size() && V[0].size() == D[0].size(),
          "Incorrect transformation dimensions.");
    if (U.size() <= 3) {
        const auto determinant = result.at("left_transform_determinant").get<int>();
        check((determinant == -1 || determinant == 1) && determinantSmall(U) == determinant,
              "Left transform failed independent unimodularity check.");
    }
    if (V.size() <= 3) {
        const auto determinant = result.at("right_transform_determinant").get<int>();
        check((determinant == -1 || determinant == 1) && determinantSmall(V) == determinant,
              "Right transform failed independent unimodularity check.");
    }

    for (std::size_t r = 0; r < D.size(); ++r) {
        for (std::size_t c = 0; c < D[0].size(); ++c) {
            Integer entry = 0;
            for (std::size_t i = 0; i < D.size(); ++i)
                for (std::size_t j = 0; j < D[0].size(); ++j)
                    entry += U[r][i] * input[i][j] * V[j][c];
            check(entry == D[r][c], "An independently evaluated U*A*V differs from D.");
            if (r != c || r >= factors.size()) {
                check(entry == 0, "A non-invariant matrix entry is nonzero.");
            } else {
                check(entry == factors[r][0] && entry > 0 &&
                      (r == 0 || entry % factors[r-1][0] == 0), "Invalid invariant factor.");
            }
        }
    }
    check(result.at("rank") == factors.size(), "Rank does not match the number of invariant factors.");
}

void structuredMatrices() {
    const auto result = run(request(3, 2, {-4,-6,2,8,6,14}));
    check(result.at("entries") == json({"2","0","0","10","0","0"}) &&
          result.at("rank") == 2, "Wrong Smith form for the integral group presentation.");
    verifyIndependent({{-4,-6},{2,8},{6,14}}, result);
    const auto equivalent = run(request(3, 2, {-4,-10,-2,0,6,20}));
    check(equivalent.at("entries") == result.at("entries"), "Equivalent presentation changed invariant factors.");
    verifyIndependent({{-4,-10},{-2,0},{6,20}}, equivalent);

    const auto zero = run(request(2, 3, {0,0,0,0,0,0}));
    check(zero.at("rank") == 0 && zero.at("invariant_factors").at("entries").empty(),
          "Zero matrix returned a torsion factor.");
    verifyIndependent({{0,0,0},{0,0,0}}, zero);

    const auto rankOne = run(request(2, 3, {0,-6,12,0,9,-18}));
    check(rankOne.at("entries") == json({"3","0","0","0","0","0"}), "Wide rank-one matrix reduction failed.");
    verifyIndependent({{0,-6,12},{0,9,-18}}, rankOne);

    const auto large = run(request(2, 2, {"-2^80-1",0,0,2}));
    check(large.at("entries") == json({"1","0","0","2417851639229258349412354"}),
          "Beyond-binary64 invariants lost exactness.");
    verifyIndependent({{-(Integer(1)<<80)-1,0},{0,2}}, large);
}

std::vector<Integer> determinantalDivisors(const IntegerMatrix& input) {
    // Independent gcd-of-minors oracle for the 3x3 slice.
    std::int64_t one = 0, two = 0;
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            one = std::gcd(one, input[r][c].convert_to<std::int64_t>());
            for (std::size_t i = r + 1; i < 3; ++i) {
                for (std::size_t j = c + 1; j < 3; ++j) {
                    const Integer minor = input[r][c] * input[i][j] - input[r][j] * input[i][c];
                    two = std::gcd(two, minor.convert_to<std::int64_t>());
                }
            }
        }
    }
    std::vector<Integer> factors;
    if (one != 0) factors.emplace_back(one);
    if (two != 0) factors.emplace_back(two/one);
    const Integer three = determinantSmall(input);
    if (three != 0) factors.push_back(boost::multiprecision::abs(three)/two);
    return factors;
}

void randomizedOracle() {
    std::uint32_t state = 0xbe224a19u;
    for (int test = 0; test < 320; ++test) {
        IntegerMatrix input(3, std::vector<Integer>(3));
        json entries = json::array();
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 3; ++c) {
                state = state * 1664525u + 1013904223u;
                int value = static_cast<int>((state >> 15) % 49) - 24;
                if (test % 4 == 0 && r == 2) value = (input[0][c] + input[1][c]).convert_to<int>();
                input[r][c] = value;
                entries.push_back(value);
            }
        }
        const auto result = run(request(3, 3, std::move(entries)));
        verifyIndependent(input, result);
        const auto factors = read(result.at("invariant_factors"));
        const auto expected = determinantalDivisors(input);
        check(factors.size() == expected.size(), "Wrong rank against the gcd-of-minors oracle.");
        for (std::size_t i = 0; i < expected.size(); ++i)
            check(factors[i][0] == expected[i], "Wrong Smith invariant against the gcd-of-minors oracle.");
    }
}

template<class Callable> void reject(Callable call, int expected) {
    try { call(); }
    catch (const Error& error) {
        check(error.status == expected, "Incorrect diagnostic for a rejected Smith input.");
        return;
    }
    throw std::runtime_error("An unsupported Smith input was accepted.");
}

void rejectsInvalidMatrices() {
    reject([] { run(request(2, 2, {1,0,1})); }, 1);
    reject([] { run(request(17, 1, json::array())); }, 1);
    reject([] { run(request(1, 1, {2.0})); }, 1);
    reject([] { run(request(1, 1, {"1/2"})); }, 1);
    reject([] { run(request(1, 1, {"x/x"})); }, 1);
    reject([] { run(request(1, 1, {"2^1024"})); }, 7);
    reject([] {
        ScalarContext context(false, [](std::size_t) { throw Error(6, "cancelled by test host"); });
        execute(context, request(2, 2, {6,0,0,10}));
    }, 6);
}
}

int main() {
    try {
        structuredMatrices();
        randomizedOracle();
        rejectsInvalidMatrices();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
