#pragma once

#include "symbolic_core.hpp"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <string_view>
#include <utility>

namespace penta::symbolic::core {

inline nlohmann::json exactMatrixSource(ScalarContext& context, std::string_view source) {
    constexpr std::size_t maximumSide = 64;
    constexpr std::size_t maximumSourceBytes = 256 * 1024;
    if (source.size() > maximumSourceBytes)
        throw Error(7, "Exact matrix text exceeds its 256 KiB source allowance.");
    const auto trim = [](std::string_view value) {
        constexpr std::string_view whitespace = " \t\r\n";
        const auto first = value.find_first_not_of(whitespace);
        if (first == std::string_view::npos) return std::string_view{};
        return value.substr(first, value.find_last_not_of(whitespace) - first + 1);
    };
    source = trim(source);
    if (source.size() < 2 || source.front() != '[' || source.back() != ']')
        throw Error(1, "Expected exact matrix text delimited by [ and ].");
    source.remove_prefix(1);
    source.remove_suffix(1);

    std::size_t rows = 0, columns = 0, rowWidth = 0, start = 0, depth = 0;
    auto entries = nlohmann::json::array();
    const auto appendEntry = [&](std::size_t end) {
        const auto field = trim(source.substr(start, end - start));
        if (field.empty()) throw Error(1, "Exact matrix entries cannot be empty.");
        if (++rowWidth > maximumSide || entries.size() >= maximumSide * maximumSide)
            throw Error(7, "Exact matrix text supports at most 64 rows and 64 columns.");
        const auto scalar = context.parse(field);
        if (!context.exact(scalar) || context.approximate() || !context.symbols(scalar).empty())
            throw Error(1, "Exact matrix text requires closed exact scalar entries in the declared domain.");
        entries.push_back(context.source(scalar));
    };
    const auto finishRow = [&] {
        if (rows == 0) columns = rowWidth;
        if (rowWidth != columns) throw Error(1, "Exact matrix rows must have the same number of columns.");
        if (++rows > maximumSide) throw Error(7, "Exact matrix text supports at most 64 rows and 64 columns.");
        rowWidth = 0;
    };
    for (std::size_t offset = 0; offset < source.size(); ++offset) {
        if (offset % 128 == 0) context.tick();
        switch (source[offset]) {
        case '(':
            if (++depth > 256) throw Error(7, "Exact matrix entry exceeds its nesting allowance.");
            break;
        case ')':
            if (depth == 0) throw Error(1, "Unbalanced parentheses in the exact matrix.");
            --depth;
            break;
        case '[':
        case ']':
            throw Error(1, "Nested matrices are outside the exact matrix text format.");
        case ',':
        case ';':
            if (depth != 0) break;
            appendEntry(offset);
            if (source[offset] == ';') finishRow();
            start = offset + 1;
            break;
        }
    }
    if (depth != 0) throw Error(1, "Unbalanced parentheses in the exact matrix.");
    appendEntry(source.size());
    finishRow();
    // Even a closed formula may leave an unresolved real-domain condition.
    if (!context.conditions().empty())
        throw Error(2, "Exact matrix text left an unresolved scalar domain condition.");
    return {{"entries", std::move(entries)}, {"rows", rows}, {"columns", columns}};
}

}
