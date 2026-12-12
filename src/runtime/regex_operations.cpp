#include "regex_operations.hpp"

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <optional>
#include <utility>

namespace penta::runtime::regex_ops {
namespace {

constexpr std::size_t textBytes = 8 * 1024 * 1024;
constexpr std::size_t patternBytes = 64 * 1024;
constexpr std::size_t outputBytes = 16 * 1024 * 1024;
constexpr std::size_t maximumCaptures = 128;
constexpr std::size_t maximumRetainedCaptures = 65536;
constexpr std::size_t maximumReplacementParts = 4096;
constexpr std::size_t engineMemory = 16 * 1024 * 1024;
constexpr std::size_t engineSteps = 2'000'000;

void checkpoint(const Context& context) {
    if (context.checkpoint) context.checkpoint();
}

PCRE2_SPTR bytes(std::string_view text) {
    return reinterpret_cast<PCRE2_SPTR>(text.empty() ? "" : text.data());
}

bool continuation(unsigned char byte) {
    return (byte & 0xc0) == 0x80;
}

std::size_t scalarWidth(std::string_view text, std::size_t offset) {
    const auto lead = static_cast<unsigned char>(text[offset]);
    if (lead < 0x80) return 1;
    std::size_t length = 0;
    if (lead >= 0xc2 && lead <= 0xdf) length = 2;
    else if (lead >= 0xe0 && lead <= 0xef) length = 3;
    else if (lead >= 0xf0 && lead <= 0xf4) length = 4;
    if (!length || length > text.size() - offset) return 0;
    const auto next = static_cast<unsigned char>(text[offset + 1]);
    if ((lead == 0xe0 && next < 0xa0) || (lead == 0xed && next >= 0xa0) ||
        (lead == 0xf0 && next < 0x90) || (lead == 0xf4 && next >= 0x90)) return 0;
    for (std::size_t n = 1; n < length; ++n)
        if (!continuation(text[offset + n])) return 0;
    return length;
}

class CheckedText {
public:
    CheckedText(std::string_view text, std::size_t bound, const Context& context, bool indexed = false)
        : text_(text) {
        if (text.size() > bound) throw Error("Regular expression text exceeds its byte limit.");
        checkpoint(context);
        std::size_t scalar = 0;
        std::size_t nextCheck = 65536;
        for (std::size_t offset = 0; offset < text.size();) {
            if (offset >= nextCheck) {
                checkpoint(context);
                nextCheck = offset + 65536;
            }
            if (indexed && offset / indexStride == index_.size()) index_.push_back({offset,scalar});
            const auto width = scalarWidth(text,offset);
            if (!width) throw Error("Invalid UTF-8 at byte " + std::to_string(offset+1) + ".");
            offset += width;
            ++scalar;
        }
    }

    [[nodiscard]] std::size_t scalarCount(std::size_t offset) const {
        if (index_.empty()) return 0;
        std::size_t index = offset / indexStride;
        if (index >= index_.size()) index = index_.size() - 1;
        if (index_[index].byte > offset) --index;
        auto [byte,count] = index_[index];
        while (byte < offset) {
            byte += scalarWidth(text_,byte);
            ++count;
        }
        return count;
    }

private:
    static constexpr std::size_t indexStride = 64;
    struct Entry { std::size_t byte, scalar; };
    std::string_view text_;
    std::vector<Entry> index_;
};

struct Arena {
    std::size_t used = 0;
    struct alignas(std::max_align_t) Block { std::size_t size; };

    static void* allocate(PCRE2_SIZE bytes, void* user) noexcept {
        auto& arena = *static_cast<Arena*>(user);
        if (arena.used > engineMemory - sizeof(Block) ||
            bytes > engineMemory - sizeof(Block) - arena.used) return nullptr;
        const auto size = bytes + sizeof(Block);
        auto* block = static_cast<Block*>(std::malloc(size));
        if (!block) return nullptr;
        block->size = size;
        arena.used += size;
        return block + 1;
    }

    static void release(void* memory, void* user) noexcept {
        if (!memory) return;
        auto& arena = *static_cast<Arena*>(user);
        auto* block = static_cast<Block*>(memory) - 1;
        arena.used -= block->size;
        std::free(block);
    }
};

std::string engineError(int code) {
    PCRE2_UCHAR description[256]{};
    const int size = pcre2_get_error_message(code,description,sizeof(description));
    if (size < 0) return "engine error " + std::to_string(code);
    return {reinterpret_cast<const char*>(description),static_cast<std::size_t>(size)};
}

struct ByteRange {
    std::size_t begin, end;
};

void appendBounded(std::string& output, std::string_view text) {
    if (text.size() > outputBytes - output.size()) throw Error("Regular expression output exceeds its byte limit.");
    output.append(text);
}

struct Retained {
    std::size_t bytes = 0;
    std::size_t captures = 0;

    std::string copy(std::string_view value) {
        if (value.size() > outputBytes - bytes) throw Error("Regular expression results exceed their byte limit.");
        bytes += value.size();
        return std::string(value);
    }
};

class Engine {
public:
    Engine(std::string_view subject, std::string_view pattern, const Options& options,
           const Context& context, bool indexed = false)
        : subject_(subject), indexed_(subject,textBytes,context,indexed), context_(context) {
        const CheckedText checkedPattern(pattern,patternBytes,context);
        general_.reset(pcre2_general_context_create(Arena::allocate,Arena::release,&arena_));
        if (!general_) throw Error("Cannot create a regular expression context within its memory limit.");
        std::unique_ptr<pcre2_compile_context,decltype(&pcre2_compile_context_free)> compile(
            pcre2_compile_context_create(general_.get()),pcre2_compile_context_free);
        if (!compile) throw Error("Cannot create a regular expression compile context.");
        pcre2_set_parens_nest_limit(compile.get(),128);

        int error = 0;
        PCRE2_SIZE errorOffset = 0;
        std::uint32_t flags = PCRE2_UTF | PCRE2_UCP | PCRE2_AUTO_CALLOUT | PCRE2_NEVER_BACKSLASH_C;
        if (options.ignoreCase) flags |= PCRE2_CASELESS;
        if (options.multiline) flags |= PCRE2_MULTILINE;
        if (options.dotAll) flags |= PCRE2_DOTALL;
        code_.reset(pcre2_compile(bytes(pattern),pattern.size(),flags,&error,&errorOffset,compile.get()));
        if (!code_) throw Error("Invalid regular expression at pattern byte " + std::to_string(errorOffset+1) +
                                ": " + engineError(error) + ".");

        std::uint32_t captureCount = 0, newline = 0;
        pcre2_pattern_info(code_.get(),PCRE2_INFO_CAPTURECOUNT,&captureCount);
        if (captureCount > maximumCaptures) throw Error("A regular expression can define at most 128 capture groups.");
        names_.resize(captureCount+1);
        pcre2_pattern_info(code_.get(),PCRE2_INFO_NEWLINE,&newline);
        skipCrlf_ = newline == PCRE2_NEWLINE_CRLF || newline == PCRE2_NEWLINE_ANYCRLF || newline == PCRE2_NEWLINE_ANY;

        std::uint32_t count = 0, entrySize = 0;
        PCRE2_SPTR table = nullptr;
        pcre2_pattern_info(code_.get(),PCRE2_INFO_NAMECOUNT,&count);
        pcre2_pattern_info(code_.get(),PCRE2_INFO_NAMEENTRYSIZE,&entrySize);
        pcre2_pattern_info(code_.get(),PCRE2_INFO_NAMETABLE,&table);
        for (std::uint32_t n = 0; n < count; ++n, table += entrySize) {
            const auto group = static_cast<std::size_t>(table[0])*256 + table[1];
            names_[group] = reinterpret_cast<const char*>(table+2);
        }

        matching_.reset(pcre2_match_context_create(general_.get()));
        data_.reset(pcre2_match_data_create_from_pattern(code_.get(),general_.get()));
        if (!matching_ || !data_) throw Error("Cannot allocate regular expression matching data.");
        pcre2_set_match_limit(matching_.get(),100000);
        pcre2_set_depth_limit(matching_.get(),1024);
        pcre2_set_heap_limit(matching_.get(),8192);
        pcre2_set_callout(matching_.get(),callout,this);
    }

    [[nodiscard]] bool search(std::size_t offset = 0, std::uint32_t flags = 0) {
        checkpoint(context_);
        groups_ = pcre2_match(code_.get(),bytes(subject_),subject_.size(),offset,
                              flags | PCRE2_NO_UTF_CHECK | PCRE2_NO_JIT,data_.get(),matching_.get());
        if (pending_) std::rethrow_exception(pending_);
        if (groups_ == PCRE2_ERROR_NOMATCH) return false;
        if (groups_ == PCRE2_ERROR_MATCHLIMIT || groups_ == PCRE2_ERROR_DEPTHLIMIT ||
            groups_ == PCRE2_ERROR_HEAPLIMIT || limited_)
            throw Error("Regular expression matching exceeded its work or memory limit.");
        if (groups_ < 1) throw Error("Regular expression match failed: " + engineError(groups_) + ".");
        return true;
    }

    [[nodiscard]] std::optional<ByteRange> group(std::size_t index) const {
        if (groups_ <= 0 || index >= static_cast<std::size_t>(groups_)) return {};
        const auto* ranges = pcre2_get_ovector_pointer(data_.get());
        const auto begin = ranges[2*index], end = ranges[2*index+1];
        if (begin == PCRE2_UNSET) return {};
        if (begin > end || end > subject_.size() ||
            (begin < subject_.size() && continuation(subject_[begin])) ||
            (end < subject_.size() && continuation(subject_[end])))
            throw Error("The regular expression returned an invalid text range.");
        return ByteRange{begin,end};
    }

    [[nodiscard]] const std::vector<std::string>& names() const { return names_; }

    [[nodiscard]] Match materialize(Retained& retained) const {
        const auto range = *group(0);
        Match result;
        result.found = true;
        result.start = indexed_.scalarCount(range.begin)+1;
        result.end = indexed_.scalarCount(range.end);
        result.text = retained.copy(subject_.substr(range.begin,range.end-range.begin));
        if (names_.size()-1 > maximumRetainedCaptures - retained.captures)
            throw Error("Regular expression results exceed their retained capture limit.");
        retained.captures += names_.size()-1;
        result.captures.reserve(names_.size()-1);
        for (std::size_t n = 1; n < names_.size(); ++n) {
            Capture capture;
            capture.name = retained.copy(names_[n]);
            if (const auto span = group(n)) {
                capture.found = true;
                capture.start = indexed_.scalarCount(span->begin)+1;
                capture.end = indexed_.scalarCount(span->end);
                capture.text = retained.copy(subject_.substr(span->begin,span->end-span->begin));
            }
            result.captures.push_back(std::move(capture));
        }
        return result;
    }

    template<class Visitor> void walk(std::size_t limit, const Visitor& visitor) {
        if (limit > maximumResults) throw Error("The regular expression result limit cannot exceed 4096.");
        std::size_t offset = 0;
        std::size_t count = 0;
        bool retry = false;
        for (;;) {
            const auto flags = retry ? PCRE2_ANCHORED | PCRE2_NOTEMPTY_ATSTART : 0u;
            if (!search(offset,flags)) {
                if (!retry || offset == subject_.size()) return;
                // A failed nonempty retry advances one scalar, or past CRLF
                // if the compiled pattern treats that sequence as a newline.
                if (skipCrlf_ && subject_.substr(offset,2) == "\r\n") offset += 2;
                else offset += scalarWidth(subject_,offset);
                retry = false;
                continue;
            }
            if (count == maximumResults) throw Error("Regular expression results exceed their count limit of 4096.");
            const auto range = *group(0);
            if (range.begin < offset || (retry && range.end == offset))
                throw Error("The regular expression returned a nonadvancing match.");
            visitor(range);
            if (++count == limit) return;
            offset = range.end;
            retry = range.begin == range.end;
        }
    }

private:
    static int callout(pcre2_callout_block*, void* user) noexcept {
        auto& engine = *static_cast<Engine*>(user);
        if (++engine.steps_ > engineSteps) {
            engine.limited_ = true;
            return PCRE2_ERROR_CALLOUT;
        }
        if (engine.steps_ % 128 == 0) {
            try { checkpoint(engine.context_); }
            catch (...) {
                engine.pending_ = std::current_exception();
                return PCRE2_ERROR_CALLOUT;
            }
        }
        return 0;
    }

    std::string_view subject_;
    CheckedText indexed_;
    const Context& context_;
    Arena arena_;
    std::unique_ptr<pcre2_general_context,decltype(&pcre2_general_context_free)> general_{
        nullptr,pcre2_general_context_free};
    std::unique_ptr<pcre2_code,decltype(&pcre2_code_free)> code_{nullptr,pcre2_code_free};
    std::unique_ptr<pcre2_match_context,decltype(&pcre2_match_context_free)> matching_{
        nullptr,pcre2_match_context_free};
    std::unique_ptr<pcre2_match_data,decltype(&pcre2_match_data_free)> data_{nullptr,pcre2_match_data_free};
    std::vector<std::string> names_;
    std::exception_ptr pending_;
    std::size_t steps_ = 0;
    int groups_ = 0;
    bool skipCrlf_ = false;
    bool limited_ = false;
};

struct ReplacementPart {
    std::string_view literal;
    std::vector<std::size_t> groups;
};

bool digit(char value) { return value >= '0' && value <= '9'; }

std::vector<std::size_t> replacementGroups(std::string_view key, const std::vector<std::string>& names) {
    if (!key.empty() && digit(key.front())) {
        std::size_t group = 0;
        const auto parsed = std::from_chars(key.data(),key.data()+key.size(),group);
        if (parsed.ec == std::errc{} && parsed.ptr == key.data()+key.size() && group < names.size())
            return {group};
    } else if (!key.empty()) {
        std::vector<std::size_t> groups;
        for (std::size_t n = 1; n < names.size(); ++n)
            if (names[n] == key) groups.push_back(n);
        if (!groups.empty()) return groups;
    }
    throw Error("Replacement refers to an unknown capture group.");
}

std::vector<ReplacementPart> parseReplacement(std::string_view replacement,
                                              const std::vector<std::string>& names,
                                              const Context& context) {
    const CheckedText checked(replacement,patternBytes,context);
    std::vector<ReplacementPart> parts;
    auto append = [&](ReplacementPart part) {
        if (parts.size() == maximumReplacementParts) throw Error("Replacement has too many parts.");
        parts.push_back(std::move(part));
    };
    for (std::size_t at = 0; at < replacement.size();) {
        checkpoint(context);
        const auto marker = replacement.find('$',at);
        if (marker != at) append({replacement.substr(at,marker == replacement.npos ? marker : marker-at),{}});
        if (marker == replacement.npos) break;
        at = marker+1;
        if (at == replacement.size()) throw Error("Use $$ to insert a literal dollar sign.");
        if (replacement[at] == '$') {
            append({replacement.substr(at++,1),{}});
            continue;
        }
        std::string_view key;
        if (replacement[at] == '{') {
            const auto end = replacement.find('}',++at);
            if (end == replacement.npos) throw Error("Replacement capture reference is missing its closing brace.");
            key = replacement.substr(at,end-at);
            at = end+1;
        } else {
            const auto begin = at;
            while (at < replacement.size() && digit(replacement[at])) ++at;
            if (at == begin) throw Error("Use $0, $1, $" "{name}, or $$ in a replacement.");
            key = replacement.substr(begin,at-begin);
        }
        append({{},replacementGroups(key,names)});
    }
    return parts;
}

} // namespace

bool isMatch(std::string_view subject, std::string_view pattern, const Options& options, const Context& context) {
    Engine engine(subject,pattern,options,context);
    return engine.search();
}

bool matches(std::string_view subject, std::string_view pattern, const Options& options, const Context& context) {
    Engine engine(subject,pattern,options,context);
    if (!engine.search(0,PCRE2_ANCHORED | PCRE2_ENDANCHORED)) return false;
    const auto range = *engine.group(0);
    return range.begin == 0 && range.end == subject.size();
}

Match match(std::string_view subject, std::string_view pattern, const Options& options, const Context& context) {
    Engine engine(subject,pattern,options,context,true);
    Retained retained;
    return engine.search() ? engine.materialize(retained) : Match{};
}

std::vector<Match> findAll(std::string_view subject, std::string_view pattern, const Options& options,
                           const Context& context, std::size_t limit) {
    Engine engine(subject,pattern,options,context,true);
    Retained retained;
    std::vector<Match> result;
    engine.walk(limit,[&](ByteRange) { result.push_back(engine.materialize(retained)); });
    return result;
}

std::vector<std::string> split(std::string_view subject, std::string_view pattern, const Options& options,
                               const Context& context, std::size_t limit) {
    Engine engine(subject,pattern,options,context);
    std::vector<std::string> result;
    std::size_t consumed = 0;
    engine.walk(limit,[&](ByteRange range) {
        result.emplace_back(subject.substr(consumed,range.begin-consumed));
        consumed = range.end;
    });
    result.emplace_back(subject.substr(consumed));
    return result;
}

std::string replace(std::string_view subject, std::string_view pattern, std::string_view replacement,
                    const Options& options, const Context& context, std::size_t limit) {
    Engine engine(subject,pattern,options,context);
    const auto parts = parseReplacement(replacement,engine.names(),context);
    std::string result;
    std::size_t consumed = 0;
    std::size_t work = 0;
    const auto charge = [&] {
        if (++work > engineSteps) throw Error("Regular expression replacement exceeded its work limit.");
        if (work % 128 == 0) checkpoint(context);
    };
    engine.walk(limit,[&](ByteRange range) {
        appendBounded(result,subject.substr(consumed,range.begin-consumed));
        for (const auto& part : parts) {
            charge();
            if (part.groups.empty()) {
                appendBounded(result,part.literal);
                continue;
            }
            for (const auto group : part.groups) {
                charge();
                const auto captured = engine.group(group);
                if (!captured) continue;
                appendBounded(result,subject.substr(captured->begin,captured->end-captured->begin));
                break;
            }
        }
        consumed = range.end;
    });
    appendBounded(result,subject.substr(consumed));
    return result;
}

std::string escape(std::string_view text, const Context& context) {
    const CheckedText checked(text,textBytes,context);
    std::string result;
    constexpr std::string_view special = R"(\.^$|()[]{}*+?-# )";
    for (std::size_t n = 0; n < text.size(); ++n) {
        if (n % 65536 == 0) checkpoint(context);
        const char character = text[n];
        if (character == '\0') appendBounded(result,R"(\x{0})");
        else if (character == '\t') appendBounded(result,R"(\t)");
        else if (character == '\n') appendBounded(result,R"(\n)");
        else if (character == '\r') appendBounded(result,R"(\r)");
        else if (character == '\v') appendBounded(result,R"(\v)");
        else if (character == '\f') appendBounded(result,R"(\f)");
        else {
            if (special.find(character) != special.npos) appendBounded(result,R"(\)");
            appendBounded(result,std::string_view(&character,1));
        }
    }
    return result;
}

} // namespace penta::runtime::regex_ops
