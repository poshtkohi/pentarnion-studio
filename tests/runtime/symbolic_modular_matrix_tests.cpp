#include "symbolic_modular_matrix.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::modular_matrix::execute;
using nlohmann::json;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

json request(std::int64_t prime, std::size_t rows, std::size_t columns, json entries) {
    return {{"prime", prime}, {"matrix_rows", rows}, {"matrix_columns", columns}, {"entries", std::move(entries)}};
}

json run(const json& input) {
    ScalarContext context;
    return execute(context, input);
}

template<class Callable> void reject(Callable call, int status) {
    try { call(); }
    catch (const Error& error) {
        check(error.status == status, "Incorrect diagnostic for rejecting a modular matrix.");
        return;
    }
    throw std::runtime_error("An unsupported modular operation was accepted.");
}

std::int64_t entry(const json& matrix, std::size_t row, std::size_t column) {
    return std::stoll(matrix.at("entries").at(row * matrix.at("columns").get<std::size_t>() + column).get<std::string>());
}

std::int64_t mod(std::int64_t value, std::int64_t prime) {
    const auto remainder = value % prime;
    return remainder < 0 ? remainder + prime : remainder;
}

void certificates() {
    const std::int64_t A[2][3]{{7,-3,5}, {14,1,10}};
    const auto result = run(request(7, 2, 3, {7,-3,5,14,1,10}));
    check(result.at("entries") == json({"0","1","3","0","0","0"}) &&
          result.at("rank") == 1 && result.at("pivot_columns") == json({2}) &&
          result.at("prime") == 7 && result.at("nullity") == 2 &&
          result.at("evidence") == "exact_identity_checked",
          "The prime-field RREF, rank or evidence was incorrect.");
    const auto& transform = result.at("row_transform");
    const auto& inverse = result.at("row_transform_inverse");
    const auto& kernel = result.at("nullspace");
    check(kernel.at("entries") == json({"1","0","0","4","0","1"}),
          "The reported right kernel is not the expected free-coordinate basis.");
    for (std::size_t row = 0; row < 2; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            const auto multiplied = entry(transform,row,0)*A[0][column] + entry(transform,row,1)*A[1][column];
            check(mod(multiplied,7) == entry(result,row,column),
                  "The independently evaluated modular transform did not reconstruct RREF.");
        }
        for (std::size_t column = 0; column < 2; ++column) {
            const auto identity = entry(transform,row,0)*entry(inverse,0,column) +
                                  entry(transform,row,1)*entry(inverse,1,column);
            const auto zero = A[row][0]*entry(kernel,0,column) + A[row][1]*entry(kernel,1,column) +
                              A[row][2]*entry(kernel,2,column);
            check(mod(identity,7) == static_cast<std::int64_t>(row == column),
                  "The independently evaluated modular inverse was incorrect.");
            check(mod(zero,7) == 0, "The independently evaluated kernel residual was nonzero.");
        }
    }
}

void exhaustiveSmallField() {
    // Count solutions by direct enumeration for all 2-by-3 binary matrices.
    for (unsigned bits = 0; bits < 64; ++bits) {
        auto entries = json::array();
        for (unsigned i = 0; i < 6; ++i) entries.push_back((bits >> i) & 1u);
        const auto result = run(request(2, 2, 3, entries));
        std::size_t solutions = 0;
        for (unsigned candidate = 0; candidate < 8; ++candidate) {
            bool inKernel = true;
            for (unsigned row = 0; row < 2; ++row) {
                unsigned dot = 0;
                for (unsigned column = 0; column < 3; ++column)
                    dot ^= entries.at(row * 3 + column).get<unsigned>() & ((candidate >> column) & 1u);
                inKernel &= dot == 0;
            }
            if (inKernel) ++solutions;
        }
        check(solutions == (std::size_t{1} << result.at("nullity").get<unsigned>()),
              "Enumerated binary nullity disagrees with elimination.");
    }
}

void domainAndLimits() {
    const std::int64_t maxPrime = 2147483647;
    const auto largeModulus = run(request(maxPrime, 2, 2, {maxPrime-1,maxPrime-2,-1,-2}));
    check(largeModulus.at("entries") == json({"1","2","0","0"}),
          "Inverting near the largest supported modulus overflowed.");
    check(run(request(7, 1, 1, {"2^200+3"})).at("rank") == 0,
          "A large exact integer was rounded before taking its residue.");
    const auto fullRank = run(request(3, 2, 2, {0,1,1,0}));
    check(fullRank.at("nullspace").at("rows") == 2 && fullRank.at("nullspace").at("columns") == 0,
          "The full-rank matrix lost its correctly shaped empty nullspace.");

    for (const auto prime : {1,4,561,2147483646})
        reject([&] { run(request(prime, 1, 1, {1})); }, 1);
    reject([] { run(request(2147483659LL, 1, 1, {1})); }, 1);
    reject([] { run(request(3, 1, 17, json::array())); }, 1);
    reject([] { run(request(3, 1, 1, {0.0})); }, 1);
    reject([] { run(request(3, 1, 1, {"2/3"})); }, 1);
    reject([] { run(request(3, 1, 1, {"x/x"})); }, 1);
    reject([] { run(request(3, 1, 1, {"2^4096"})); }, 7);
    reject([] {
        ScalarContext context(false, [](std::size_t) { throw Error(3, "cancelled by test host"); });
        execute(context, request(2147483647, 1, 1, {1}));
    }, 3);
}
}

int main() {
    try {
        certificates();
        exhaustiveSmallField();
        domainAndLimits();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
