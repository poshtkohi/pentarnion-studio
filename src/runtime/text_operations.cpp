#include "runtime/text_operations.hpp"

#include <unicode/bytestream.h>
#include <unicode/casemap.h>
#include <unicode/normalizer2.h>
#include <unicode/uchar.h>
#include <unicode/utf8.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <system_error>
#include <utility>

namespace penta::runtime::text_ops {
namespace {

constexpr std::size_t checkpointInterval = 4096;
constexpr int maximumPrecision = 1000;

void check(const Context& context) {
    if (context.checkpoint) context.checkpoint();
}

struct Work {
    explicit Work(const Context& settings) : context(settings) {}

    void advance(std::size_t units = 1) {
        pending += units;
        if (pending < checkpointInterval) return;
        check(context);
        pending = 0;
    }

    const Context& context;
    std::size_t pending = 0;
};

std::int32_t checkInput(const Context& context, std::string_view text) {
    check(context);
    if (text.size() > context.maxBytes ||
        text.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        throw Error("The text exceeds the configured UTF-8 byte limit.");
    return static_cast<std::int32_t>(text.size());
}

template<class Visit>
std::size_t scan(const Context& context, std::string_view text, Visit visit) {
    const auto size = checkInput(context, text);
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
    Work work(context);
    std::size_t index = 0;
    for (std::int32_t next = 0; next < size;) {
        const auto start = next;
        UChar32 value = U_SENTINEL;
        U8_NEXT(bytes, next, size, value);
        if (value < 0) throw Error("Invalid UTF-8 at byte " +
                                   std::to_string(static_cast<std::size_t>(start) + 1) + ".");
        visit(++index, static_cast<std::size_t>(start), static_cast<std::size_t>(next), value);
        work.advance(static_cast<std::size_t>(next - start));
    }
    return index;
}

void validate(const Context& context, std::string_view text) {
    scan(context, text, [](std::size_t, std::size_t, std::size_t, UChar32) {});
}

void append(const Context& context, std::string& destination, std::string_view data) {
    if (data.size() > context.maxBytes - destination.size())
        throw Error("The result exceeds the configured UTF-8 byte limit.");
    destination.append(data);
}

void checkItems(const Context& context, std::size_t count) {
    if (count > context.maxItems) throw Error("The string collection exceeds the configured entry limit.");
}

void appendScalar(const Context& context, std::string& result, std::int64_t value) {
    if (value < 0 || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
        throw Error("A code point must be a Unicode scalar value.");
    std::array<std::uint8_t, U8_MAX_LENGTH> bytes{};
    std::int32_t count = 0;
    UBool error = false;
    U8_APPEND(bytes.data(), count, static_cast<std::int32_t>(bytes.size()),
              static_cast<std::uint32_t>(value), error);
    if (error) throw Error("Cannot encode the Unicode scalar as UTF-8.");
    append(context, result, {reinterpret_cast<const char*>(bytes.data()), static_cast<std::size_t>(count)});
}

bool isStartByte(char value) {
    return (static_cast<unsigned char>(value) & 0xC0) != 0x80;
}

std::size_t nextBoundary(std::string_view text, std::size_t offset) {
    auto next = offset + 1;
    while (next < text.size() && !isStartByte(text[next])) ++next;
    return next;
}

// A valid UTF-8 needle starts with a noncontinuation byte, so a literal byte
// match in validated text always starts on a scalar boundary.
class Literal {
public:
    Literal(const Context& context, std::string_view needle, std::size_t haystackSize)
        : context_(context), needle_(needle) {
        if (needle.size() <= shortNeedle || needle.size() > haystackSize) return;
        prefix_.resize(needle.size());
        Work work(context);
        std::size_t matched = 0;
        for (std::size_t i = 1; i < needle.size(); ++i) {
            while (matched && needle[i] != needle[matched]) {
                matched = prefix_[matched - 1];
                work.advance();
            }
            if (needle[i] == needle[matched]) ++matched;
            prefix_[i] = static_cast<std::uint32_t>(matched);
            work.advance();
        }
    }

    [[nodiscard]] std::size_t next(std::string_view text, std::size_t start) const {
        if (needle_.empty()) return start;
        if (needle_.size() > text.size() - start) return std::string_view::npos;
        Work work(context_);
        if (prefix_.empty()) {
            const auto last = text.size() - needle_.size();
            for (std::size_t i = start; i <= last; ++i) {
                if (text[i] == needle_.front() && text.substr(i, needle_.size()) == needle_) return i;
                work.advance();
            }
            return std::string_view::npos;
        }
        std::size_t matched = 0;
        for (std::size_t i = start; i < text.size(); ++i) {
            while (matched && text[i] != needle_[matched]) {
                matched = prefix_[matched - 1];
                work.advance();
            }
            if (text[i] == needle_[matched]) ++matched;
            if (matched == needle_.size()) return i + 1 - matched;
            work.advance();
        }
        return std::string_view::npos;
    }

private:
    static constexpr std::size_t shortNeedle = 16;
    const Context& context_;
    std::string_view needle_;
    std::vector<std::uint32_t> prefix_;
};

std::string_view trimView(const Context& context, std::string_view text) {
    std::size_t first = text.size();
    std::size_t last = text.size();
    scan(context, text, [&](std::size_t, std::size_t begin, std::size_t end, UChar32 value) {
        if (!u_isUWhiteSpace(value)) {
            if (first == text.size()) first = begin;
            last = end;
        }
    });
    return text.substr(first, last - first);
}

class UnicodeOutput final : public icu::ByteSink {
public:
    explicit UnicodeOutput(std::size_t maximum) : maximum_(maximum) {}

    void Append(const char* data, std::int32_t count) override {
        if (exceeded_ || count <= 0) return;
        const auto size = static_cast<std::size_t>(count);
        if (size > maximum_ - result_.size()) exceeded_ = true;
        else result_.append(data, size);
    }

    [[nodiscard]] std::string finish(const Context& context, UErrorCode status) {
        check(context);
        if (exceeded_) throw Error("The Unicode result exceeds the configured UTF-8 byte limit.");
        if (U_FAILURE(status)) throw Error(std::string("Unicode transformation failed with ") + u_errorName(status) + ".");
        return std::move(result_);
    }

private:
    std::size_t maximum_;
    std::string result_;
    bool exceeded_ = false;
};

template<class Transform>
std::string unicodeTransform(const Context& context, std::string_view text, Transform transform) {
    validate(context, text);
    if (text.empty()) return {};
    UnicodeOutput output(context.maxBytes);
    UErrorCode status = U_ZERO_ERROR;
    transform(icu::StringPiece(text.data(), static_cast<std::int32_t>(text.size())), output, status);
    return output.finish(context, status);
}

std::string toBoundedString(const Context& context, const char* first, const char* last) {
    if (static_cast<std::size_t>(last - first) > context.maxBytes)
        throw Error("The formatted number exceeds the configured text byte limit.");
    return {first, last};
}

void checkBase(int base) {
    if (base < 2 || base > 36) throw Error("An integer base must be between 2 and 36.");
}

int digitValue(char item) {
    if (item >= '0' && item <= '9') return item - '0';
    if (item >= 'a' && item <= 'z') return item - 'a' + 10;
    if (item >= 'A' && item <= 'Z') return item - 'A' + 10;
    return -1;
}

} // namespace

std::size_t length(const Context& context, std::string_view text) {
    return scan(context, text, [](std::size_t, std::size_t, std::size_t, UChar32) {});
}

std::string slice(const Context& context, std::string_view text, std::size_t first, std::size_t last) {
    if (!first || (last < first && first - last != 1))
        throw Error("A text slice needs ordered, one-based inclusive positions.");
    std::size_t start = 0;
    std::size_t end = 0;
    const auto count = scan(context, text, [&](std::size_t index, std::size_t begin, std::size_t after, UChar32) {
        if (index == first) start = begin;
        if (index == last) end = after;
    });
    if (first > count + 1 || last > count) throw Error("A text slice position is outside the string.");
    if (last < first) return {};
    return std::string(text.substr(start, end - start));
}

std::uint32_t codepoint(const Context& context, std::string_view text, std::size_t index) {
    std::uint32_t result = 0;
    const auto count = scan(context, text, [&](std::size_t i, std::size_t, std::size_t, UChar32 value) {
        if (i == index) result = static_cast<std::uint32_t>(value);
    });
    if (!index || index > count) throw Error("The one-based code point position is outside the string.");
    return result;
}

std::vector<std::uint32_t> codepoints(const Context& context, std::string_view text) {
    std::vector<std::uint32_t> result;
    scan(context, text, [&](std::size_t index, std::size_t, std::size_t, UChar32 value) {
        checkItems(context, index);
        result.push_back(static_cast<std::uint32_t>(value));
    });
    return result;
}

std::string fromCodepoint(const Context& context, std::int64_t value) {
    check(context);
    std::string result;
    appendScalar(context, result, value);
    return result;
}

std::string fromCodepoints(const Context& context, std::span<const std::int64_t> values) {
    check(context);
    checkItems(context, values.size());
    std::string result;
    Work work(context);
    for (const auto value : values) {
        appendScalar(context, result, value);
        work.advance();
    }
    return result;
}

std::string fromBytes(const Context& context, std::span<const std::uint8_t> bytes) {
    const auto text = bytes.empty() ? std::string_view{} :
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    validate(context, text);
    return std::string(text);
}

std::vector<std::uint8_t> toBytes(const Context& context, std::string_view text) {
    validate(context, text);
    if (text.empty()) return {};
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
    return {bytes, bytes + text.size()};
}

std::size_t find(const Context& context, std::string_view text, std::string_view needle, std::size_t first) {
    if (!first) throw Error("The search start must be a positive, one-based position.");
    validate(context, needle);
    std::size_t start = text.size();
    const auto count = scan(context, text, [&](std::size_t index, std::size_t begin, std::size_t, UChar32) {
        if (index == first) start = begin;
    });
    if (first > count + 1) throw Error("The search start is outside the string.");
    const auto match = Literal(context, needle, text.size() - start).next(text, start);
    if (match == std::string_view::npos) return 0;
    auto result = first;
    Work work(context);
    for (auto i = start; i < match; ++i) {
        if (isStartByte(text[i])) ++result;
        work.advance();
    }
    return result;
}

bool contains(const Context& context, std::string_view text, std::string_view needle) {
    validate(context, text);
    validate(context, needle);
    return Literal(context, needle, text.size()).next(text, 0) != std::string_view::npos;
}

bool startsWith(const Context& context, std::string_view text, std::string_view prefix) {
    validate(context, text);
    validate(context, prefix);
    return text.starts_with(prefix);
}

bool endsWith(const Context& context, std::string_view text, std::string_view suffix) {
    validate(context, text);
    validate(context, suffix);
    return text.ends_with(suffix);
}

std::string replace(const Context& context, std::string_view text, std::string_view needle,
                    std::string_view replacement, std::size_t limit) {
    validate(context, text);
    validate(context, needle);
    validate(context, replacement);
    if (!limit || needle == replacement) return std::string(text);
    const Literal pattern(context, needle, text.size());
    std::string result;
    std::size_t start = 0;
    Work work(context);
    for (std::size_t replaced = 0; replaced < limit; ++replaced) {
        const auto match = pattern.next(text, start);
        if (match == std::string_view::npos) break;
        append(context, result, text.substr(start, match - start));
        append(context, result, replacement);
        work.advance();
        if (!needle.empty()) {
            start = match + needle.size();
        } else {
            if (start == text.size()) return result;
            const auto next = nextBoundary(text, start);
            append(context, result, text.substr(start, next - start));
            start = next;
        }
    }
    append(context, result, text.substr(start));
    return result;
}

std::vector<std::string> split(const Context& context, std::string_view text, std::string_view separator,
                               std::size_t limit) {
    validate(context, text);
    validate(context, separator);
    std::vector<std::string> result;
    if (!limit || (text.empty() && separator.empty())) return result;
    const auto add = [&](std::string_view part) {
        checkItems(context, result.size() + 1);
        result.emplace_back(part);
    };
    const Literal pattern(context, separator, text.size());
    std::size_t start = 0;
    Work work(context);
    while (result.size() + 1 < limit) {
        if (separator.empty()) {
            if (start == text.size()) return result;
            const auto next = nextBoundary(text, start);
            add(text.substr(start, next - start));
            start = next;
        } else {
            const auto match = pattern.next(text, start);
            if (match == std::string_view::npos) break;
            add(text.substr(start, match - start));
            start = match + separator.size();
        }
        work.advance();
    }
    if (!separator.empty() || start < text.size()) add(text.substr(start));
    return result;
}

std::string join(const Context& context, std::span<const std::string> pieces, std::string_view separator) {
    validate(context, separator);
    checkItems(context, pieces.size());
    std::string result;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        validate(context, pieces[i]);
        if (i) append(context, result, separator);
        append(context, result, pieces[i]);
    }
    return result;
}

std::string concat(const Context& context, std::span<const std::string> pieces) {
    return join(context, pieces, {});
}

std::string trim(const Context& context, std::string_view text) {
    return std::string(trimView(context, text));
}

std::string lower(const Context& context, std::string_view text) {
    return unicodeTransform(context, text, [](icu::StringPiece source, UnicodeOutput& output, UErrorCode& status) {
        icu::CaseMap::utf8ToLower("", 0, source, output, nullptr, status);
    });
}

std::string upper(const Context& context, std::string_view text) {
    return unicodeTransform(context, text, [](icu::StringPiece source, UnicodeOutput& output, UErrorCode& status) {
        icu::CaseMap::utf8ToUpper("", 0, source, output, nullptr, status);
    });
}

std::string caseFold(const Context& context, std::string_view text) {
    return unicodeTransform(context, text, [](icu::StringPiece source, UnicodeOutput& output, UErrorCode& status) {
        icu::CaseMap::utf8Fold(0, source, output, nullptr, status);
    });
}

std::string normalize(const Context& context, std::string_view text, std::string_view form) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* normalizer = nullptr;
    if (form == "NFC" || form == "nfc") normalizer = icu::Normalizer2::getNFCInstance(status);
    else if (form == "NFD" || form == "nfd") normalizer = icu::Normalizer2::getNFDInstance(status);
    else if (form == "NFKC" || form == "nfkc") normalizer = icu::Normalizer2::getNFKCInstance(status);
    else if (form == "NFKD" || form == "nfkd") normalizer = icu::Normalizer2::getNFKDInstance(status);
    else throw Error("Choose NFC, NFD, NFKC, or NFKD normalization.");
    if (U_FAILURE(status) || !normalizer) throw Error("The Unicode normalizer could not be initialized.");
    return unicodeTransform(context, text, [normalizer](icu::StringPiece source, UnicodeOutput& output,
                                                        UErrorCode& error) {
        normalizer->normalizeUTF8(0, source, output, nullptr, error);
    });
}

std::int64_t parseInteger(const Context& context, std::string_view text, int base) {
    checkBase(base);
    text = trimView(context, text);
    const bool negative = !text.empty() && text.front() == '-';
    if (negative || (!text.empty() && text.front() == '+')) text.remove_prefix(1);
    if (text.size() >= 2 && text.front() == '0' &&
        ((base == 16 && (text[1] == 'x' || text[1] == 'X')) ||
         (base == 8 && (text[1] == 'o' || text[1] == 'O')) ||
         (base == 2 && (text[1] == 'b' || text[1] == 'B')))) text.remove_prefix(2);
    if (text.empty()) throw Error("An integer needs at least one digit.");

    constexpr auto positiveLimit = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    constexpr auto negativeLimit = positiveLimit + 1;
    const auto bound = negative ? negativeLimit : positiveLimit;
    const auto radix = static_cast<std::uint64_t>(base);
    std::uint64_t result = 0;
    Work work(context);
    for (const auto character : text) {
        const auto digit = digitValue(character);
        if (digit < 0 || digit >= base) throw Error("The input contains a digit outside the selected integer base.");
        const auto value = static_cast<std::uint64_t>(digit);
        if (result > (bound - value) / radix) throw Error("The integer is outside the signed 64-bit range.");
        result = result * radix + value;
        work.advance();
    }
    if (negative && result == negativeLimit) return std::numeric_limits<std::int64_t>::min();
    const auto signedValue = static_cast<std::int64_t>(result);
    return negative ? -signedValue : signedValue;
}

double parseReal(const Context& context, std::string_view text) {
    text = trimView(context, text);
    if (!text.empty() && text.front() == '+') {
        text.remove_prefix(1);
        if (!text.empty() && text.front() == '-') throw Error("The input must be a finite decimal real number.");
    }
    if (text.empty()) throw Error("The input must be a finite decimal real number.");
    double result = 0;
    const auto* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, result, std::chars_format::general);
    if (parsed.ec == std::errc::result_out_of_range) throw Error("The real number is outside the binary64 range.");
    if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(result))
        throw Error("The input must be a finite decimal real number.");
    return result;
}

std::string formatInteger(const Context& context, std::int64_t value, int base) {
    check(context);
    checkBase(base);
    std::array<char, 65> result{};
    const auto formatted = std::to_chars(result.data(), result.data() + result.size(), value, base);
    if (formatted.ec != std::errc{}) throw Error("The integer could not be formatted.");
    return toBoundedString(context, result.data(), formatted.ptr);
}

std::string formatReal(const Context& context, double value, std::string_view format, int precision) {
    check(context);
    if (!std::isfinite(value)) throw Error("Only finite real numbers can be formatted.");
    if (precision < -1 || precision > maximumPrecision)
        throw Error("Real formatting precision must be between 0 and 1000, or -1 for the shortest form.");
    std::chars_format style;
    if (format == "general") style = std::chars_format::general;
    else if (format == "fixed") style = std::chars_format::fixed;
    else if (format == "scientific") style = std::chars_format::scientific;
    else throw Error("Choose general, fixed, or scientific real formatting.");
    // Maximum finite binary64 integer part has 309 decimal digits.
    std::array<char, maximumPrecision + 320> result{};
    auto* end = result.data() + result.size();
    const auto formatted = precision < 0 ? std::to_chars(result.data(), end, value, style) :
        std::to_chars(result.data(), end, value, style, precision);
    if (formatted.ec != std::errc{}) throw Error("The real number could not be formatted.");
    return toBoundedString(context, result.data(), formatted.ptr);
}

} // namespace penta::runtime::text_ops
