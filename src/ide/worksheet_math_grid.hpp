#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace penta::worksheet {

struct MathGridShape {
    std::size_t rows, columns;
};

inline constexpr std::size_t maxMathGridDimension=8;
inline constexpr std::size_t maxMathGridCells=36;

inline bool validMathGridShape(std::size_t rows, std::size_t columns) {
    return rows>0 && columns>0 && rows<=maxMathGridDimension &&
        columns<=maxMathGridDimension && rows*columns<=maxMathGridCells;
}

inline std::optional<MathGridShape> mathGridShape(std::string_view kind) {
    if(kind=="matrix")return MathGridShape{2,2};
    if(kind=="column")return MathGridShape{3,1};
    if(kind.size()!=8 || !kind.starts_with("grid-") || kind[6]!='x')return {};
    if(kind[5]<'1' || kind[5]>'8' || kind[7]<'1' || kind[7]>'8')return {};
    const auto rows=static_cast<std::size_t>(kind[5]-'0');
    const auto columns=static_cast<std::size_t>(kind[7]-'0');
    if(!validMathGridShape(rows,columns))return {};
    return MathGridShape{rows,columns};
}

inline std::string mathGridKind(const MathGridShape& shape) {
    return "grid-"+std::to_string(shape.rows)+'x'+std::to_string(shape.columns);
}

} // namespace penta::worksheet
