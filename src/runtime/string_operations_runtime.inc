    Value stringOperationList(const std::vector<std::string>& strings, SourceSpan span) {
        std::vector<Value> entries;
        entries.reserve(strings.size());
        for (const auto& item : strings) entries.emplace_back(item);
        return dsNewSequence("list", std::string{}, DsLimit, entries, span);
    }

    Value regexCaptureValue(regex_ops::Capture capture, SourceSpan span) {
        return makeRecord({{"found", BooleanValue{capture.found}}, {"start", static_cast<I>(capture.start)},
            {"end", static_cast<I>(capture.end)}, {"text", std::move(capture.text)},
            {"name", std::move(capture.name)}}, span);
    }

    Value regexMatchValue(regex_ops::Match match, SourceSpan span) {
        std::vector<Value> captures;
        captures.reserve(match.captures.size());
        for (auto& capture : match.captures) {
            tick(span);
            captures.push_back(regexCaptureValue(std::move(capture), span));
        }
        return makeRecord({{"found", BooleanValue{match.found}}, {"start", static_cast<I>(match.start)},
            {"end", static_cast<I>(match.end)}, {"text", std::move(match.text)},
            {"captures", dsNewSequence("list", regexCaptureValue({}, span), DsLimit, captures, span)}}, span);
    }

    std::size_t stringOperationSize(const Value& value, SourceSpan span, const char* code) const {
        const auto count = integer(value, span);
        if (count < 0 || static_cast<std::uintmax_t>(count) > std::numeric_limits<std::size_t>::max())
            fail(code, "Text offsets and counts require nonnegative integers in the platform size range.", span);
        return static_cast<std::size_t>(count);
    }

    Value evaluateRegexOperation(std::string_view name, const std::vector<Value>& arguments, SourceSpan span) {
        const regex_ops::Context context{[&] { tick(span); }};
        const auto input = [&](std::size_t index) -> const std::string& {
            return std::get<std::string>(arguments.at(index));
        };
        if (name == "escape") return regex_ops::escape(input(0), context);
        const auto flagsIndex = name == "replace" ? 3u : 2u;
        regex_ops::Options options;
        if (arguments.size() > flagsIndex) {
            for (const char flag : input(flagsIndex)) {
                if (flag == 'i') options.ignoreCase = true;
                else if (flag == 'm') options.multiline = true;
                else if (flag == 's') options.dotAll = true;
                else fail("R2873", "Regex flags may contain only i, m, and s.", span);
            }
        }
        std::size_t limit = 0;
        if (arguments.size() > flagsIndex + 1) {
            limit = stringOperationSize(arguments[flagsIndex + 1], span, "R2873");
            if (limit > regex_ops::maximumResults)
                fail("R2873", "The regex result limit exceeds " +
                    std::to_string(regex_ops::maximumResults) + ".", span);
        }
        const auto& subject = input(0);
        const auto& pattern = input(1);
        if (name == "is_match") return BooleanValue{regex_ops::isMatch(subject, pattern, options, context)};
        if (name == "matches") return BooleanValue{regex_ops::matches(subject, pattern, options, context)};
        if (name == "match") return regexMatchValue(regex_ops::match(subject, pattern, options, context), span);
        if (name == "split") return stringOperationList(regex_ops::split(subject, pattern, options, context, limit), span);
        if (name == "replace") return regex_ops::replace(subject, pattern, input(2), options, context, limit);
        if (name == "find_all") {
            auto matches = regex_ops::findAll(subject, pattern, options, context, limit);
            std::vector<Value> entries;
            entries.reserve(matches.size());
            for (auto& match : matches) {
                tick(span);
                entries.push_back(regexMatchValue(std::move(match), span));
            }
            return dsNewSequence("list", regexMatchValue({}, span), DsLimit, entries, span);
        }
        fail("R2873", "Unknown checked regex operation.", span);
    }

    Value evaluateTextOperation(std::string_view name, std::vector<Value>& arguments, SourceSpan span) {
        text_ops::Context context{[&] { tick(span); }};
        context.maxItems = static_cast<std::size_t>(DsLimit);
        const auto input = [&](std::size_t index) -> const std::string& {
            return std::get<std::string>(arguments.at(index));
        };
        const auto count = [&](std::size_t index, std::size_t fallback = 0u) {
            return index < arguments.size() ? stringOperationSize(arguments[index], span, "R2872") : fallback;
        };
        const auto intOption = [&](std::size_t index, int fallback, int low, int high) {
            if (index >= arguments.size()) return fallback;
            const I actual = integer(arguments[index], span);
            if (actual < low || actual > high) fail("R2872", "Numeric text option is outside its supported range.", span);
            return static_cast<int>(actual);
        };
        if (name == "length") return static_cast<I>(text_ops::length(context, input(0)));
        if (name == "slice" || name == "copy") {
            if (arguments.size() == 3) return text_ops::slice(context, input(0), count(1), count(2));
            (void)text_ops::length(context, input(0));
            return std::move(arguments[0]);
        }
        if (name == "codepoint") return static_cast<I>(text_ops::codepoint(context, input(0), count(1)));
        if (name == "from_codepoint") return text_ops::fromCodepoint(context, integer(arguments[0], span));
        if (name == "codepoints" || name == "to_bytes") {
            std::vector<Value> entries;
            if (name == "to_bytes") {
                context.maxBytes = static_cast<std::size_t>(DsLimit);
                const auto bytes = text_ops::toBytes(context, input(0));
                entries.reserve(bytes.size());
                for (const auto byte : bytes) entries.emplace_back(static_cast<I>(byte));
            } else {
                const auto points = text_ops::codepoints(context, input(0));
                entries.reserve(points.size());
                for (const auto point : points) entries.emplace_back(static_cast<I>(point));
            }
            return dsNewSequence(name == "to_bytes" ? "bytes" : "list", I(0), DsLimit, entries, span);
        }
        if (name == "join" || name == "from_bytes" || name == "from_codepoints") {
            const auto sequence = dsReadSequence(arguments[0], span);
            const auto size = static_cast<std::size_t>(sequence.size);
            if (name == "join") {
                std::vector<std::string> strings;
                strings.reserve(size);
                for (I index = 0; index < sequence.size; ++index) {
                    tick(span);
                    const auto cell = dsSequenceCell(sequence, index, span);
                    strings.push_back(dsText(cell, span));
                }
                return text_ops::join(context, strings, input(1));
            }
            if (name == "from_bytes") {
                if (sequence.kind != "bytes")
                    fail("R2872", "text.from_bytes requires a byte-buffer sequence.", span);
                std::vector<std::uint8_t> bytes;
                bytes.reserve(size);
                for (I index = 0; index < sequence.size; ++index) {
                    tick(span);
                    const auto cell = dsSequenceCell(sequence, index, span);
                    dsCheckByte(cell, span);
                    bytes.push_back(static_cast<std::uint8_t>(dsInteger(cell, span)));
                }
                return text_ops::fromBytes(context, bytes);
            }
            std::vector<I> points;
            points.reserve(size);
            for (I index = 0; index < sequence.size; ++index) {
                tick(span);
                points.push_back(dsInteger(dsSequenceCell(sequence, index, span), span));
            }
            return text_ops::fromCodepoints(context, points);
        }
        if (name == "concat") {
            std::vector<std::string> strings;
            strings.reserve(arguments.size());
            for (auto& argument : arguments) strings.push_back(std::move(std::get<std::string>(argument)));
            return text_ops::concat(context, strings);
        }
        if (name == "find") return static_cast<I>(text_ops::find(context, input(0), input(1), count(2, 1)));
        if (name == "contains") return BooleanValue{text_ops::contains(context, input(0), input(1))};
        if (name == "starts_with") return BooleanValue{text_ops::startsWith(context, input(0), input(1))};
        if (name == "ends_with") return BooleanValue{text_ops::endsWith(context, input(0), input(1))};
        constexpr auto unlimited = std::numeric_limits<std::size_t>::max();
        if (name == "replace") return text_ops::replace(context, input(0), input(1), input(2), count(3, unlimited));
        if (name == "split") return stringOperationList(text_ops::split(context, input(0), input(1), count(2, unlimited)), span);
        if (name == "trim") return text_ops::trim(context, input(0));
        if (name == "lower") return text_ops::lower(context, input(0));
        if (name == "upper") return text_ops::upper(context, input(0));
        if (name == "casefold") return text_ops::caseFold(context, input(0));
        if (name == "normalize") return text_ops::normalize(context, input(0), arguments.size() > 1 ? input(1) : "NFC");
        if (name == "parse_integer") return text_ops::parseInteger(context, input(0), intOption(1, 10, 2, 36));
        if (name == "parse_real") return text_ops::parseReal(context, input(0));
        if (name == "format_integer") return text_ops::formatInteger(context, integer(arguments[0], span), intOption(1, 10, 2, 36));
        if (name == "format_real")
            return text_ops::formatReal(context, real(arguments[0], span), arguments.size() > 1 ? input(1) : "general",
                intOption(2, -1, -1, 1000));
        fail("R2872", "Unknown checked text operation.", span);
    }

    Value evaluateStringOperation(const Expr& expression, std::size_t depth) {
        std::vector<Value> arguments;
        arguments.reserve(expression.children.size());
        for (const auto& child : expression.children) arguments.push_back(evaluate(*child, depth + 1));
        const std::string_view operation = expression.text;
        try {
            if (operation.starts_with("regex."))
                return evaluateRegexOperation(operation.substr(6), arguments, expression.span);
            return evaluateTextOperation(operation.substr(5), arguments, expression.span);
        } catch (const regex_ops::Error& error) {
            fail("R2873", expression.text + ": " + error.what(), expression.span);
        } catch (const text_ops::Error& error) {
            fail("R2872", expression.text + ": " + error.what(), expression.span);
        }
    }
