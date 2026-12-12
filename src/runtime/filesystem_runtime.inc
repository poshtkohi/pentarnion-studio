    static constexpr std::size_t filesystemMaxPathUnits = 32768;

    static bool filesystemHasIo(std::string_view operation) {
        return operation.starts_with("fs.") && operation != "fs.path" &&
            operation != "fs.project_root" && operation != "fs.absolute";
    }

    std::filesystem::path filesystemPath(const Value& argument, SourceSpan span) const {
        if (const auto* path = std::get_if<PathValue>(&argument)) return path->path;
        if (const auto* text = std::get_if<std::string>(&argument)) {
            if (text->size() > 4 * filesystemMaxPathUnits)
                fail("R2871", "A path exceeds the maximum supported length.", span);
            auto path = filesystem_ops::fromUtf8(*text);
            if (path.native().size() > filesystemMaxPathUnits)
                fail("R2871", "A path exceeds the maximum supported length.", span);
            return path;
        }
        fail("R2871", "Expected a path or string.", span);
    }

    Value filesystemValue(std::filesystem::path path, SourceSpan span) const {
        path.make_preferred();
        if (path.native().size() > filesystemMaxPathUnits)
            fail("R2871", "A path exceeds the maximum supported length.", span);
        (void)filesystem_ops::toUtf8(path);
        return PathValue{std::move(path)};
    }

    std::vector<std::uint8_t> filesystemBytes(const Value& input, SourceSpan span) {
        const auto sequence = dsReadSequence(input, span);
        if (sequence.kind != "bytes")
            fail("R2871", "Use a byte buffer created by bytes_from_hex, sequence(\"bytes\", 0), or fs.read_bytes.", span);
        std::vector<std::uint8_t> bytes;
        bytes.reserve(static_cast<std::size_t>(sequence.size));
        for (I index = 0; index < sequence.size; ++index) {
            tick(span);
            const auto value = dsSequenceCell(sequence, index, span);
            dsCheckByte(value, span);
            bytes.push_back(static_cast<std::uint8_t>(dsInteger(value, span)));
        }
        return bytes;
    }

    Value evaluateFilesystemCall(const Expr& expression, std::size_t depth) {
        namespace fs = filesystem_ops;
        const auto& name = expression.text;
        const auto span = expression.span;
        if (filesystemHasIo(name)) {
            if (options_.uiRestoringWorksheet) rejectWorksheetControlSetup(span);
            if (taskNesting_ || tasks::currentTaskId())
                fail("R2702", "Run filesystem operations in the owning script, worksheet, or Command Window.", span);
        }
        std::vector<Value> arguments;
        arguments.reserve(expression.children.size());
        for (const auto& child : expression.children) arguments.push_back(evaluate(*child, depth + 1));
        const auto path = [&](std::size_t index) { return filesystemPath(arguments.at(index), span); };
        const auto flag = [&](std::size_t index, bool defaultValue = false) {
            if (index >= arguments.size()) return defaultValue;
            if (const auto* boolean = std::get_if<BooleanValue>(&arguments[index])) return boolean->value;
            if (const auto* integer = std::get_if<I>(&arguments[index]); integer && (*integer == 0 || *integer == 1))
                return *integer == 1;
            fail("R2871", "A filesystem option requires boolean or integer 0/1.", span);
        };
        try {
            if (name.starts_with("path.")) {
                auto receiver = path(0);
                if (name == "path.join") {
                    for (std::size_t index = 1; index < arguments.size(); ++index) {
                        receiver /= path(index);
                        if (receiver.native().size() > filesystemMaxPathUnits)
                            fail("R2871", "A joined path exceeds the maximum supported length.", span);
                    }
                    return filesystemValue(std::move(receiver), span);
                }
                if (name == "path.parent") return filesystemValue(receiver.parent_path(), span);
                if (name == "path.name") return fs::toUtf8(receiver.filename());
                if (name == "path.stem") return fs::toUtf8(receiver.stem());
                if (name == "path.extension") return fs::toUtf8(receiver.extension());
                if (name == "path.text") return fs::toUtf8(receiver);
                if (name == "path.is_absolute") return BooleanValue{receiver.is_absolute()};
            }
            if (name == "fs.path") return filesystemValue(path(0), span);

            fs::Context context{options_.dataDirectory, [&] { tick(span); }};
            if (name == "fs.project_root") {
                const auto base = context.base.empty() ? std::filesystem::current_path() :
                    std::filesystem::absolute(context.base);
                return filesystemValue(fs::absolute(context, base), span);
            }
            if (name == "fs.absolute") return filesystemValue(fs::absolute(context, path(0)), span);
            if (name == "fs.canonical") return filesystemValue(fs::canonical(context, path(0)), span);
            if (name == "fs.exists" || name == "fs.is_file" || name == "fs.is_directory" || name == "fs.stat") {
                const auto status = fs::stat(context, path(0));
                if (name == "fs.exists") return BooleanValue{status.kind != fs::Kind::Missing};
                if (name == "fs.is_file") return BooleanValue{status.kind == fs::Kind::File};
                if (name == "fs.is_directory") return BooleanValue{status.kind == fs::Kind::Directory};
                if (status.size > static_cast<std::uintmax_t>(std::numeric_limits<I>::max()))
                    fail("R2871", "File size exceeds the language's signed integer range.", span);
                return makeRecord({{"kind", std::string(fs::kindName(status.kind))},
                    {"size", static_cast<I>(status.size)},
                    {"modified_unix_seconds", static_cast<I>(status.modifiedUnixSeconds)}}, span);
            }
            if (name == "fs.list") {
                context.maxEntries = static_cast<std::size_t>(DsLimit);
                context.maxBytes = 8u * 1024u * 1024u;
                const auto listing = fs::list(context, path(0), flag(1));
                std::vector<Value> entries;
                entries.reserve(listing.size());
                for (const auto& entry : listing) entries.push_back(filesystemValue(entry.path, span));
                return dsNewSequence("list", PathValue{}, DsLimit, entries, span);
            }
            if (name == "fs.read_text") {
                context.maxBytes = 8u * 1024u * 1024u;
                return fs::readText(context, path(0));
            }
            if (name == "fs.read_bytes") {
                context.maxBytes = static_cast<std::size_t>(DsLimit);
                std::vector<std::uint8_t> bytes;
                if (arguments.size() == 3) {
                    const auto offset = integer(arguments[1], span);
                    const auto count = integer(arguments[2], span);
                    if (offset < 0 || count < 0 || count > DsLimit)
                        fail("R2871", "Byte ranges require a nonnegative offset and a count from 0 to 16384.", span);
                    bytes = fs::readBytes(context, path(0), static_cast<std::uintmax_t>(offset),
                        static_cast<std::size_t>(count));
                } else {
                    bytes = fs::readBytes(context, path(0));
                }
                std::vector<Value> entries;
                entries.reserve(bytes.size());
                for (const auto byte : bytes) entries.emplace_back(static_cast<I>(byte));
                return dsNewSequence("bytes", I(0), DsLimit, entries, span);
            }
            if (name == "fs.create_directory") fs::createDirectory(context, path(0), flag(1, true));
            else if (name == "fs.remove") fs::remove(context, path(0), flag(1));
            else if (name == "fs.copy") fs::copy(context, path(0), path(1), flag(2), flag(3));
            else if (name == "fs.move") fs::move(context, path(0), path(1), flag(2));
            else if (name == "fs.write_text" || name == "fs.append_text") {
                context.maxBytes = 8u * 1024u * 1024u;
                fs::writeText(context, path(0), dsText(arguments.at(1), span), flag(2), name == "fs.append_text");
            } else if (name == "fs.write_bytes" || name == "fs.append_bytes") {
                context.maxBytes = static_cast<std::size_t>(DsLimit);
                const auto bytes = filesystemBytes(arguments.at(1), span);
                fs::writeBytes(context, path(0), bytes, flag(2), name == "fs.append_bytes");
            } else {
                fail("R2871", "Unknown checked filesystem operation.", span);
            }
            return I(0);
        } catch (const fs::Error& error) {
            fail("R2871", name + ": " + error.what(), span);
        } catch (const std::filesystem::filesystem_error& error) {
            fail("R2871", name + ": " + error.what(), span);
        }
    }
