#include "symbolic_hermite_form.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using nlohmann::json;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

json request(std::size_t rows, std::size_t columns, json entries) {
    return {{"matrix_rows", rows}, {"matrix_columns", columns}, {"entries", std::move(entries)}};
}

json run(const json& input) {
    ScalarContext context;
    return penta::symbolic::core::hermite::execute(context, input);
}

template<class Callable> void reject(Callable call, int expected) {
    try { call(); }
    catch (const Error& error) {
        check(error.status == expected, "Incorrect diagnostic for rejecting a Hermite input.");
        return;
    }
    throw std::runtime_error("An unsupported Hermite input was accepted.");
}

std::int64_t smallInteger(const json& values, std::size_t index) {
    return std::stoll(values.at(index).get<std::string>());
}

void rectangular() {
    const std::int64_t A[3][2]{{-4,-6}, {2,8}, {6,14}};
    const auto result = run(request(3, 2, {-4,-6,2,8,6,14}));
    check(result.at("entries") == json({"2","8","0","10","0","0"}) &&
          result.at("rows") == 3 && result.at("columns") == 2 &&
          result.at("rank") == 2 && result.at("pivot_columns") == json({1,2}),
          "Wrong row Hermite form for a signed, rank-deficient rectangle.");
    const auto& transform = result.at("transform");
    check(transform.at("rows") == 3 && transform.at("columns") == 3,
          "A rectangular input requires a square row transform.");
    const auto& matrix = transform.at("entries");
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 2; ++column) {
            std::int64_t product = 0;
            for (std::size_t k = 0; k < 3; ++k)
                product += smallInteger(matrix, row * 3 + k) * A[k][column];
            check(product == smallInteger(result.at("entries"), row * 2 + column),
                  "An independently evaluated row certificate does not reconstruct H.");
        }
    }
    const auto U = [&](std::size_t row, std::size_t column) { return smallInteger(matrix, row * 3 + column); };
    const auto det = U(0,0)*(U(1,1)*U(2,2)-U(1,2)*U(2,1)) -
                     U(0,1)*(U(1,0)*U(2,2)-U(1,2)*U(2,0)) +
                     U(0,2)*(U(1,0)*U(2,1)-U(1,1)*U(2,0));
    check((det == -1 || det == 1) && result.at("transform_determinant") == det,
          "The row transform failed an independent unimodularity check.");

    const auto changedBasis = run(request(3, 2, {6,14,10,30,-2,-8}));
    check(changedBasis.at("entries") == result.at("entries"),
          "Unimodular endpoint row operations changed the canonical lattice basis.");
    const auto wide = run(request(2, 3, {0,-6,13,0,4,-9}));
    check(wide.at("entries") == json({"0","2","0","0","0","1"}) &&
          wide.at("pivot_columns") == json({2,3}),
          "A wide input did not skip its empty leading column.");
}

void limitsAndExactIntegers() {
    const auto zero = run(request(2, 3, {0,0,0,0,0,0}));
    check(zero.at("rank") == 0 && zero.at("pivot_columns").empty() &&
          zero.at("transform").at("entries") == json({"1","0","0","1"}),
          "The zero matrix lost its dimensions or the identity transform.");
    const std::string large = "1208925819614629174706177";
    const auto exact = run(request(2, 2, {"-2^80-1",0,0,2}));
    check(exact.at("entries") == json({large,"0","0","2"}),
          "An integer larger than machine precision was rounded.");
    check(exact.at("transform_determinant") == -1 &&
          exact.at("evidence") == "exact_identity_checked",
          "Large integer did not preserve its exact proof status.");

    reject([] { run(request(2, 2, {1,0,1})); }, 1);
    reject([] { run(request(17, 1, json::array())); }, 1);
    reject([] { run(request(1, 1, {2.0})); }, 1);
    reject([] { run(request(1, 1, {"1/2"})); }, 1);
    reject([] { run(request(1, 1, {"x/x"})); }, 1);
    reject([] { run(request(1, 1, {"sqrt(2)"})); }, 1);
    reject([] { run(request(1, 1, {"2^1024"})); }, 7);
    reject([] {
        ScalarContext context(false, [](std::size_t) { throw Error(3, "cancelled by test host"); });
        penta::symbolic::core::hermite::execute(context, request(1, 1, {1}));
    }, 3);
}
}

int main() {
    try {
        rectangular();
        limitsAndExactIntegers();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
