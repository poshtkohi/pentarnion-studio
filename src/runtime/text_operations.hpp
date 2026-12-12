#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::text_ops {

struct Context {
    std::function<void()> checkpoint;
    std::size_t maxBytes = 8 * 1024 * 1024;
    std::size_t maxItems = 100000;
};

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

inline constexpr std::size_t unlimited = std::numeric_limits<std::size_t>::max();

[[nodiscard]] std::size_t length(const Context& context, std::string_view text);
[[nodiscard]] std::string slice(const Context& context, std::string_view text, std::size_t first, std::size_t last);
[[nodiscard]] std::uint32_t codepoint(const Context& context, std::string_view text, std::size_t index);
[[nodiscard]] std::vector<std::uint32_t> codepoints(const Context& context, std::string_view text);
[[nodiscard]] std::string fromCodepoint(const Context& context, std::int64_t value);
[[nodiscard]] std::string fromCodepoints(const Context& context, std::span<const std::int64_t> values);
[[nodiscard]] std::string fromBytes(const Context& context, std::span<const std::uint8_t> bytes);
[[nodiscard]] std::vector<std::uint8_t> toBytes(const Context& context, std::string_view text);

[[nodiscard]] std::size_t find(const Context& context, std::string_view text, std::string_view needle,
                               std::size_t first = 1);
[[nodiscard]] bool contains(const Context& context, std::string_view text, std::string_view needle);
[[nodiscard]] bool startsWith(const Context& context, std::string_view text, std::string_view prefix);
[[nodiscard]] bool endsWith(const Context& context, std::string_view text, std::string_view suffix);
[[nodiscard]] std::string replace(const Context& context, std::string_view text, std::string_view needle,
                                  std::string_view replacement, std::size_t limit = unlimited);
[[nodiscard]] std::vector<std::string> split(const Context& context, std::string_view text,
                                             std::string_view separator, std::size_t limit = unlimited);
[[nodiscard]] std::string join(const Context& context, std::span<const std::string> pieces,
                               std::string_view separator);
[[nodiscard]] std::string concat(const Context& context, std::span<const std::string> pieces);

[[nodiscard]] std::string trim(const Context& context, std::string_view text);
[[nodiscard]] std::string lower(const Context& context, std::string_view text);
[[nodiscard]] std::string upper(const Context& context, std::string_view text);
[[nodiscard]] std::string caseFold(const Context& context, std::string_view text);
[[nodiscard]] std::string normalize(const Context& context, std::string_view text,
                                    std::string_view form = "NFC");

[[nodiscard]] std::int64_t parseInteger(const Context& context, std::string_view text, int base = 10);
[[nodiscard]] double parseReal(const Context& context, std::string_view text);
[[nodiscard]] std::string formatInteger(const Context& context, std::int64_t value, int base = 10);
[[nodiscard]] std::string formatReal(const Context& context, double value,
                                     std::string_view format = "general", int precision = -1);

} // namespace penta::runtime::text_ops
