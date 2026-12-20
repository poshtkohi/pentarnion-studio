#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace penta::mp {

// A compiled scalar formula. Copies share immutable instructions. The source
// and symbols may be released after construction. Safe for concurrent reads.
class Expression {
public:
    Expression(std::string_view text, const std::vector<std::string>& symbols);

    // Both spans use the original symbol order. An empty derivatives span
    // requests only the value. A domain error leaves the output untouched.
    double evaluate(std::span<const double> values, std::span<double> derivatives = {}) const;
    // Differentiate only symbols in [firstActive,endActive). Other symbols
    // are constant inputs and their entries in the full output span are zero.
    double evaluate(std::span<const double> values, std::span<double> derivatives,
                    std::size_t firstActive, std::size_t endActive) const;
    // Differentiate twice with respect to the first n symbols, where
    // n = gradient.size() <= 8. Supply a row-major n by n Hessian.
    double secondOrder(std::span<const double> values, std::span<double> gradient,
                       std::span<double> hessian) const;
    bool uses(std::size_t index) const;

private:
    struct Program;
    std::shared_ptr<const Program> program_;
};

} // namespace penta::mp
