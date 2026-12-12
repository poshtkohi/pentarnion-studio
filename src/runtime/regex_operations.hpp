#pragma once

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::regex_ops {

struct Options {
    bool ignoreCase = false;
    bool multiline = false;
    bool dotAll = false;
};

// User code may supply its own operation/cancellation check.
struct Context {
    std::function<void()> checkpoint;
};

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// One-based Unicode scalar positions, with an inclusive end. An empty
// match has end = start - 1 and a missing match has both positions zero.
struct Capture {
    bool found = false;
    std::size_t start = 0;
    std::size_t end = 0;
    std::string text;
    std::string name;
};

struct Match {
    bool found = false;
    std::size_t start = 0;
    std::size_t end = 0;
    std::string text;
    std::vector<Capture> captures;
};

inline constexpr std::size_t maximumResults = 4096;

[[nodiscard]] bool isMatch(std::string_view subject, std::string_view pattern,
                           const Options& options = {}, const Context& context = {});
[[nodiscard]] bool matches(std::string_view subject, std::string_view pattern,
                           const Options& options = {}, const Context& context = {});
[[nodiscard]] Match match(std::string_view subject, std::string_view pattern,
                          const Options& options = {}, const Context& context = {});

// A zero limit consumes all available matches, up to maximumResults. A
// positive limit stops after that many matches, splits, or replacements.
[[nodiscard]] std::vector<Match> findAll(std::string_view subject, std::string_view pattern,
                                        const Options& options = {}, const Context& context = {},
                                        std::size_t limit = 0);
[[nodiscard]] std::vector<std::string> split(std::string_view subject, std::string_view pattern,
                                           const Options& options = {}, const Context& context = {},
                                           std::size_t limit = 0);
[[nodiscard]] std::string replace(std::string_view subject, std::string_view pattern,
                                  std::string_view replacement, const Options& options = {},
                                  const Context& context = {}, std::size_t limit = 0);
[[nodiscard]] std::string escape(std::string_view text, const Context& context = {});

} // namespace penta::runtime::regex_ops
