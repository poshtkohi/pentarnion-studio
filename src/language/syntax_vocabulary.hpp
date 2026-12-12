#pragma once

#include "lexer.hpp"

namespace penta::language {

// Presentation-only categories for names that the parser recognizes beyond
// the lexer's token categories. This keeps contextual names legal identifiers.
[[nodiscard]] TokenKind supplementalSyntaxKind(std::string_view name) noexcept;

} // namespace penta::language
