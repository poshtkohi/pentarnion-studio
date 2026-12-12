#include "runtime/serialization_io.hpp"
#include "runtime/text_operations.hpp"

#include <nlohmann/json.hpp>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <limits>
#include <ostream>
#include <streambuf>
#include <utility>

namespace penta::runtime::serialization_io {
namespace {

using Json = nlohmann::json;

constexpr std::string_view formatName = "PentarnionValue";
constexpr std::uint16_t wireVersion = 1;
constexpr std::array<std::uint8_t, 8> binaryMagic{'P', 'E', 'N', 'T', 'A', 'V', 'A', 'L'};
constexpr std::size_t headerBytes = 24;
constexpr std::size_t hardDepthLimit = 128;
constexpr std::size_t hardNodeLimit = 1000000;
constexpr std::size_t byteCheckpoint = 64 * 1024;

void check(const Context& context) {
    if (context.files.checkpoint) context.files.checkpoint();
}

void checkSize(const Context& context, std::size_t size) {
    check(context);
    if (size > context.maxBytes) throw Error("The serialized data exceeds the configured byte limit.");
}

class TreeBudget {
public:
    explicit TreeBudget(const Context& context, bool jsonEnvelope = false)
        : context_(context),
          maxNodes_(std::min(context.maxNodes, hardNodeLimit) + (jsonEnvelope ? 3u : 0u)),
          maxDepth_(std::min(context.maxDepth, hardDepthLimit) + (jsonEnvelope ? 1u : 0u)) {}

    void add(std::size_t depth) {
        if (depth > maxDepth_) throw Error("The serialized data exceeds the configured nesting limit.");
        if (nodes_ == maxNodes_) throw Error("The serialized data exceeds the configured node limit.");
        if (++nodes_ % 1024 == 0) check(context_);
    }

    void checkChildren(std::size_t count) const {
        if (count > maxNodes_ - nodes_) throw Error("The serialized data exceeds the configured node limit.");
    }

    void string(std::string_view value) {
        if (value.size() > context_.maxBytes - stringBytes_)
            throw Error("The serialized string data exceeds the configured byte limit.");
        stringBytes_ += value.size();
        text_ops::Context settings;
        settings.maxBytes = context_.maxBytes;
        settings.checkpoint = context_.files.checkpoint;
        try {
            (void)text_ops::length(settings, value);
        } catch (const text_ops::Error& error) {
            throw Error(error.what());
        }
    }

private:
    const Context& context_;
    std::size_t maxNodes_;
    std::size_t maxDepth_;
    std::size_t nodes_ = 0;
    std::size_t stringBytes_ = 0;
};

void validatePayload(const Json& value, TreeBudget& budget, std::size_t depth = 0) {
    budget.add(depth);
    if (value.is_number_float() && !std::isfinite(value.get<double>()))
        throw Error("Only finite real numbers can be serialized.");
    if (value.is_discarded() || value.is_binary())
        throw Error("The typed serialization payload must use JSON-compatible values.");
    if (value.is_string()) budget.string(value.get_ref<const std::string&>());
    if (value.is_structured()) {
        budget.checkChildren(value.size());
        for (auto item = value.begin(); item != value.end(); ++item) {
            if (value.is_object()) budget.string(item.key());
            validatePayload(*item, budget, depth + 1);
        }
    }
}

class CappedBuffer final : public std::streambuf {
public:
    CappedBuffer(const Context& context, std::size_t maximum) : context_(context), maximum_(maximum) {}
    [[nodiscard]] std::string take() { return std::move(bytes_); }

protected:
    std::streamsize xsputn(const char* data, std::streamsize count) override {
        if (count <= 0) return 0;
        const auto size = static_cast<std::size_t>(count);
        if (size > maximum_ - bytes_.size()) throw Error("The serialized data exceeds the configured byte limit.");
        if ((bytes_.size() + size) / byteCheckpoint != bytes_.size() / byteCheckpoint) check(context_);
        bytes_.append(data, size);
        return count;
    }

    int_type overflow(int_type value) override {
        if (traits_type::eq_int_type(value, traits_type::eof())) return traits_type::not_eof(value);
        const char character = traits_type::to_char_type(value);
        xsputn(&character, 1);
        return value;
    }

private:
    const Context& context_;
    std::size_t maximum_;
    std::string bytes_;
};

class SaxTree final : public nlohmann::json_sax<Json> {
public:
    SaxTree(const Context& context, bool jsonEnvelope) : budget_(context, jsonEnvelope), json_(jsonEnvelope) {}

    bool null() override { return scalar(nullptr); }
    bool boolean(bool value) override { return scalar(value); }
    bool number_integer(number_integer_t value) override { return scalar(value); }
    bool number_unsigned(number_unsigned_t value) override { return scalar(value); }

    bool number_float(number_float_t value, const string_t& token) override {
        if (!std::isfinite(value)) throw Error("The serialized number must be finite.");
        // JSON tokens that spell integers must never be silently coerced to binary64.
        // CBOR's floating-point tokens do not have a text spelling.
        if (!token.empty()) {
            if (token.find_first_of(".eE") == std::string::npos)
                throw Error("The serialized integer is outside the supported range.");
            const auto* end = token.data() + token.size();
            const auto parsed = std::from_chars(token.data(), end, value, std::chars_format::general);
            if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value))
                throw Error("The serialized real is outside the finite binary64 range.");
        }
        return scalar(value);
    }

    bool string(string_t& value) override {
        budget_.string(value);
        return scalar(std::move(value));
    }

    bool binary(binary_t&) override { throw Error("Raw CBOR byte strings are not valid typed payload fields."); }

    bool start_object(std::size_t count) override { return begin(Json::object(), count); }
    bool end_object() override { return end(); }
    bool start_array(std::size_t count) override { return begin(Json::array(), count); }
    bool end_array() override { return end(); }

    bool key(string_t& value) override {
        budget_.string(value);
        auto& frame = stack_.back();
        if (frame.value.contains(value)) throw Error("The serialization contains a duplicate object key.");
        frame.key = std::move(value);
        return true;
    }

    bool parse_error(std::size_t position, const std::string&, const nlohmann::detail::exception&) override {
        throw Error(std::string("Invalid ") + (json_ ? "JSON" : "CBOR") +
                    " near byte " + std::to_string(position) + ".");
    }

    [[nodiscard]] Json take() { return std::move(value_); }

private:
    struct Frame {
        Json value;
        std::string key;
    };

    bool scalar(Json value) {
        budget_.add(stack_.size());
        insert(std::move(value));
        return true;
    }

    bool begin(Json value, std::size_t count) {
        budget_.add(stack_.size());
        if (count != std::numeric_limits<std::size_t>::max()) budget_.checkChildren(count);
        stack_.push_back({std::move(value), {}});
        return true;
    }

    bool end() {
        auto value = std::move(stack_.back().value);
        stack_.pop_back();
        insert(std::move(value));
        return true;
    }

    void insert(Json value) {
        if (stack_.empty()) {
            value_ = std::move(value);
        } else {
            auto& frame = stack_.back();
            if (frame.value.is_array()) frame.value.push_back(std::move(value));
            else frame.value[std::move(frame.key)] = std::move(value);
        }
    }

    TreeBudget budget_;
    bool json_;
    std::vector<Frame> stack_;
    Json value_;
};

// Restrict the binary payload to the definite-length CBOR structures emitted
// by the writer before allowing the generic SAX reader to parse it. In
// particular, indefinite-length CBOR strings can nest without SAX callbacks.
class CborBounds {
public:
    CborBounds(const Context& context, std::span<const std::uint8_t> bytes)
        : bytes_(bytes), budget_(context) {}

    void inspect() {
        value(0);
        if (position_ != bytes_.size()) throw Error("Unexpected trailing data after the CBOR value.");
    }

private:
    [[noreturn]] static void invalid() {
        throw Error("Invalid or unsupported CBOR in the serialization payload.");
    }

    std::uint8_t take() {
        if (position_ == bytes_.size()) invalid();
        return bytes_[position_++];
    }

    void skip(std::uint64_t length) {
        if (length > bytes_.size() - position_) invalid();
        position_ += static_cast<std::size_t>(length);
    }

    std::uint64_t argument(unsigned code) {
        if (code < 24) return code;
        if (code > 27) invalid();
        const unsigned width = 1u << (code - 24);
        std::uint64_t result = 0;
        for (unsigned i = 0; i < width; ++i) result = (result << 8) | take();
        return result;
    }

    void value(std::size_t depth) {
        budget_.add(depth);
        const auto marker = take();
        const unsigned code = marker & 31u;
        const unsigned major = marker >> 5;
        switch (major) {
        case 0:
            (void)argument(code);
            return;
        case 1:
            if (argument(code) > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
                throw Error("The serialized integer is outside the supported range.");
            return;
        case 3:
            skip(argument(code));
            return;
        case 4:
        case 5: {
            const auto count = argument(code);
            if (count > bytes_.size() - position_) invalid();
            budget_.checkChildren(static_cast<std::size_t>(count));
            for (std::uint64_t i = 0; i < count; ++i) {
                if (major == 5) {
                    const auto key = take();
                    if ((key >> 5) != 3) invalid();
                    skip(argument(key & 31u));
                }
                value(depth + 1);
            }
            return;
        }
        case 7:
            if (code >= 20 && code <= 22) return;
            if (code >= 25 && code <= 27) {
                skip(1u << (code - 24));
                return;
            }
            break;
        default:
            break;
        }
        invalid();
    }

    std::span<const std::uint8_t> bytes_;
    TreeBudget budget_;
    std::size_t position_ = 0;
};

template<class Input>
Json readTree(const Context& context, Input input, Json::input_format_t format) {
    SaxTree reader(context, format == Json::input_format_t::json);
    try {
        if (!Json::sax_parse(input.begin(), input.end(), &reader, format, true))
            throw Error("Unable to read the serialized value.");
    } catch (const Json::exception&) {
        throw Error("Unable to read the serialized value.");
    }
    check(context);
    return reader.take();
}

void appendLittle(std::vector<std::uint8_t>& bytes, std::uint64_t value, std::size_t width) {
    for (std::size_t i = 0; i < width; ++i)
        bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}

std::uint64_t readLittle(std::span<const std::uint8_t> bytes, std::size_t offset, std::size_t width) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < width; ++i)
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (i * 8);
    return value;
}

std::uint32_t checksum(const Context& context, std::span<const std::uint8_t> payload) {
    auto crc = crc32(0, Z_NULL, 0);
    while (!payload.empty()) {
        check(context);
        const auto count = std::min(payload.size(), byteCheckpoint);
        crc = crc32(crc, payload.data(), static_cast<uInt>(count));
        payload = payload.subspan(count);
    }
    return static_cast<std::uint32_t>(crc);
}

filesystem_ops::Context fileSettings(const Context& context) {
    auto files = context.files;
    files.maxBytes = std::min(files.maxBytes, context.maxBytes);
    return files;
}

template<class Operation>
decltype(auto) withFile(Operation operation) {
    try {
        return operation();
    } catch (const filesystem_ops::Error& error) {
        throw Error(error.what());
    }
}

} // namespace

std::string toJson(const Context& context, const nlohmann::json& payload, bool pretty) {
    check(context);
    TreeBudget budget(context);
    validatePayload(payload, budget);
    const Json document = {{"format", formatName}, {"version", wireVersion}, {"payload", payload}};
    CappedBuffer buffer(context, context.maxBytes);
    std::ostream stream(&buffer);
    stream.exceptions(std::ios_base::badbit | std::ios_base::failbit);
    try {
        if (pretty) stream << std::setw(2);
        stream << document;
    } catch (const Json::exception&) {
        throw Error("Unable to write the serialized JSON value.");
    }
    check(context);
    return buffer.take();
}

nlohmann::json fromJson(const Context& context, std::string_view document) {
    checkSize(context, document.size());
    // The generic JSON scanner recognizes a raw NUL as an end-of-input sentinel.
    // A NUL byte in a JSON document must instead be written as a JSON escape.
    if (document.find('\0') != std::string_view::npos) throw Error("JSON documents cannot contain raw NUL bytes.");
    auto json = readTree(context, document, Json::input_format_t::json);
    if (!json.is_object() || json.size() != 3 || !json.contains("format") ||
        json["format"] != formatName || !json.contains("version") ||
        !json["version"].is_number_integer() || !json.contains("payload"))
        throw Error("The JSON document is not a PentarnionValue serialization envelope.");
    if (json["version"] != wireVersion) throw Error("Unsupported PentarnionValue JSON version.");
    // Release the envelope after transferring ownership of the validated payload.
    return std::move(json["payload"]);
}

std::vector<std::uint8_t> toBinary(const Context& context, const nlohmann::json& payload) {
    checkSize(context, headerBytes);
    TreeBudget budget(context);
    validatePayload(payload, budget);
    CappedBuffer buffer(context, context.maxBytes - headerBytes);
    std::ostream stream(&buffer);
    stream.exceptions(std::ios_base::badbit | std::ios_base::failbit);
    try {
        Json::to_cbor(payload, stream);
    } catch (const Json::exception&) {
        throw Error("Unable to write the serialized CBOR value.");
    }
    const auto data = buffer.take();
    const std::span encoded(reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
    std::vector<std::uint8_t> result;
    result.reserve(headerBytes + encoded.size());
    result.insert(result.end(), binaryMagic.begin(), binaryMagic.end());
    appendLittle(result, wireVersion, 2);
    appendLittle(result, 0, 2);
    appendLittle(result, encoded.size(), 8);
    appendLittle(result, checksum(context, encoded), 4);
    result.insert(result.end(), encoded.begin(), encoded.end());
    check(context);
    return result;
}

nlohmann::json fromBinary(const Context& context, std::span<const std::uint8_t> document) {
    checkSize(context, document.size());
    if (document.size() < headerBytes || !std::equal(binaryMagic.begin(), binaryMagic.end(), document.begin()))
        throw Error("The binary data lacks the PentarnionValue header.");
    if (readLittle(document, 8, 2) != wireVersion) throw Error("Unsupported PentarnionValue binary version.");
    if (readLittle(document, 10, 2) != 0) throw Error("Unsupported flags in the PentarnionValue binary header.");
    const auto payload = document.subspan(headerBytes);
    if (readLittle(document, 12, 8) != payload.size()) throw Error("The binary serialization length does not match its header.");
    if (checksum(context, payload) != readLittle(document, 20, 4))
        throw Error("The binary serialization checksum does not match its payload.");
    CborBounds(context, payload).inspect();
    return readTree(context, payload, Json::input_format_t::cbor);
}

void saveJson(const Context& context, const std::filesystem::path& path, const nlohmann::json& payload,
              bool overwrite) {
    const auto document = toJson(context, payload, true);
    withFile([&] { filesystem_ops::writeText(fileSettings(context), path, document, overwrite); });
}

nlohmann::json loadJson(const Context& context, const std::filesystem::path& path) {
    const auto document = withFile([&] { return filesystem_ops::readText(fileSettings(context), path); });
    return fromJson(context, document);
}

void saveBinary(const Context& context, const std::filesystem::path& path, const nlohmann::json& payload,
                bool overwrite) {
    const auto document = toBinary(context, payload);
    withFile([&] { filesystem_ops::writeBytes(fileSettings(context), path, document, overwrite); });
}

nlohmann::json loadBinary(const Context& context, const std::filesystem::path& path) {
    const auto document = withFile([&] { return filesystem_ops::readBytes(fileSettings(context), path); });
    return fromBinary(context, document);
}

} // namespace penta::runtime::serialization_io
