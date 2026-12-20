    // Static contracts for the extended Signal Processing toolbox. Existing
    // real-vector science commands retain their established schemas.
    std::optional<Type> checkSignalProcessingCall(const ExprPtr& value) {
        const auto& name = value->text;
        const auto count = value->children.size();
        const bool fft1 = name == "fft" || name == "ifft";
        const bool fftMulti = name == "fft2" || name == "ifft2" || name == "fftn" || name == "ifftn";
        const bool filtering = name == "filter" || name == "filterstate" || name == "filtfilt";
        const bool fir = name == "fir1";
        const bool cheby = name == "cheby1" || name == "cheby2";
        const bool elliptic = name == "ellip";
        const bool butter = name == "butter";
        const bool pole = name == "iirnotch" || name == "iirpeak";
        const bool design = fir || cheby || elliptic || butter || pole;
        const bool frequency = name == "freqz", impulse = name == "impz";
        const bool rate = name == "resample" || name == "decimate";
        const bool decomposition = name == "dwt" || name == "wavedec";
        const bool reconstruction = name == "idwt" || name == "waverec";
        if (!fft1 && !fftMulti && !filtering && !design && !frequency && !impulse &&
            !rate && !decomposition && !reconstruction) return {};

        auto realData = [](Type t) {
            return scalarType(t) || rangeType(t) || t == Type::RealMatrix ||
                   t == Type::LogicalMatrix || t == Type::RealSeries;
        };
        auto elementData = [](Type t) {
            return t == Type::Pentarnion || t == Type::PentarnionMatrix || t == Type::PentarnionSeries ||
                t == Type::Element || t == Type::ElementMatrix || t == Type::ElementSeries;
        };
        auto vectorData = [&](Type t) { return realData(t) || elementData(t) || t == Type::Complex; };
        auto schemaField = [](const std::shared_ptr<const ValueSchema>& schema, std::string_view field)
            -> const SchemaField* {
            if (!schema) return nullptr;
            for (const auto& candidate : schema->fields)
                if (candidate.name == field) return &candidate;
            return nullptr;
        };
        auto supplied = [&](std::size_t index) {
            return index < count ? value->children[index]->type : Type::Invalid;
        };

        // Dispatch existing real calls to their established checker (including
        // legacy scalar Butterworth and thread options).
        if (butter && count >= 2 && scalarType(supplied(1))) return {};
        if (filtering && count >= 3 && realData(supplied(2))) return {};
        if (fft1 && count) {
            if (realData(supplied(0))) return {};
            if (supplied(0) == Type::Record) {
                const auto* field = schemaField(value->children[0]->schema, "real");
                if (!field || realData(field->type)) return {};
            }
        }

        bool valid = true;
        auto require = [&](bool condition, const std::string& message) {
            if (!condition) { add("E2021", message, value->span); valid = false; }
        };
        require(m_options.languageVersion == "0.2" && !hasNamedArguments(value),
            "Signal Processing commands require language 0.2 and positional arguments with documented options records.");
        auto record = std::make_shared<ValueSchema>();
        auto fields = [&](std::initializer_list<const char*> names, Type type) {
            for (const auto* field : names) record->fields.push_back({field, type, {}});
        };
        auto asArray = [&](Type input, const std::shared_ptr<const ValueSchema>& schema,
                           bool preserveShape = false) -> SchemaField {
            auto result = std::make_shared<ValueSchema>();
            if (schema) {
                result->algebra = schema->algebra;
                if (preserveShape) result->shape = schema->shape;
            }
            if (input == Type::Tensor) {
                result->tensorEntryType = schema ? schema->tensorEntryType : Type::Real;
                if (result->tensorEntryType == Type::Complex) {
                    result->tensorEntryType = Type::Real;
                    result->algebra.reset();
                }
                return {"", Type::Tensor, result};
            }
            if (input == Type::Element || input == Type::ElementMatrix || input == Type::ElementSeries) {
                if (input == Type::ElementSeries && schema && schema->seriesElementType == Type::Complex) {
                    result->algebra = algebra::universal::builtin("complex");
                }
                require(static_cast<bool>(result->algebra), "Signal arrays require a resolved immutable algebra.");
                return {"", Type::ElementMatrix, result};
            }
            if (input == Type::Pentarnion || input == Type::PentarnionMatrix || input == Type::PentarnionSeries)
                return {"", Type::PentarnionMatrix, result};
            if (input == Type::Complex) {
                result->algebra = algebra::universal::builtin("complex");
                return {"", Type::ElementMatrix, result};
            }
            return {"", Type::RealMatrix, result};
        };
        auto addField = [&](std::string field, SchemaField descriptor) {
            descriptor.name = std::move(field);
            record->fields.push_back(std::move(descriptor));
        };
        auto result = [&](SchemaField descriptor) {
            value->schema = descriptor.schema;
            return valid ? descriptor.type : Type::Invalid;
        };

        if (design) {
            const std::size_t base = elliptic ? 4 : cheby ? 3 : 2;
            require(count == base || count == base + 1, "Incorrect digital filter design argument count.");
            if (count >= base) {
                if (pole) {
                    require(scalarType(supplied(0)) && scalarType(supplied(1)), "Notch/peak require frequency and quality.");
                } else {
                    require(supplied(0) == Type::Integer && realData(supplied(base-1)),
                        "Filter design needs an integer order and real cutoff frequency or frequencies.");
                    for (std::size_t k = 1; k + 1 < base; ++k)
                        require(scalarType(supplied(k)), "Filter ripple and attenuation must be real scalars.");
                }
            }
            if (count == base + 1) require(supplied(base) == Type::Record, "Filter design options require a typed record.");
            fields({"b","a","cutoff"}, Type::RealMatrix);
            fields({"order"}, Type::Integer);
            fields({"fs"}, Type::Real);
            fields({"type","family"}, Type::String);
        } else if (frequency || impulse) {
            require(count >= 2 && count <= (frequency ? 4 : 3), "Use freqz(b,a[,count_or_frequencies[,options]]) or impz(b,a[,count]).");
            if (count >= 2) require(realData(supplied(0)) && realData(supplied(1)), "Filter response requires real coefficients.");
            if (count >= 3) require(frequency ? realData(supplied(2)) || supplied(2) == Type::Record : supplied(2) == Type::Integer,
                "Response query requires a count or frequency vector.");
            if (count == 4) require(supplied(3) == Type::Record, "Frequency response options require a record.");
            if (impulse) return valid ? Type::RealMatrix : Type::Invalid;
            fields({"frequency","real","imag","magnitude","phase"}, Type::RealMatrix);
        } else if (filtering || rate) {
            const std::size_t index = filtering ? 2 : 0;
            const std::size_t base = name == "decimate" ? 2 : 3;
            require(count == base || count == base + 1, "Incorrect filtering or sample-rate conversion argument count.");
            if (count >= base) {
                require(vectorData(supplied(index)), "Signal vectors must have real or algebra-valued samples.");
                if (filtering)
                    require(realData(supplied(0)) && realData(supplied(1)), "Filter coefficients must be real.");
                else for (std::size_t i = 1; i < base; ++i)
                    require(supplied(i) == Type::Integer, "Sample-rate factors must be integers.");
            }
            if (count == base+1) require(supplied(base) == Type::Record, "Signal options require a record.");
            if (!valid || count <= index) return Type::Invalid;
            const auto& source = value->children[index];
            auto array = asArray(source->type, source->schema, filtering);
            if (name == "filterstate") {
                addField("values", std::move(array));
                addField("final_state", asArray(source->type, source->schema));
                fields({"method"}, Type::String);
            } else {
                if (filtering && (source->type == Type::Element || source->type == Type::Pentarnion || source->type == Type::Complex))
                    return result({"", source->type, source->schema});
                return result(std::move(array));
            }
        } else if (fft1 || fftMulti) {
            const bool all = name == "fftn" || name == "ifftn";
            require(count >= 1 && count <= (all ? 2u : 3u), "Incorrect FFT argument count.");
            if (!count) return Type::Invalid;
            auto type = supplied(0);
            auto schema = value->children[0]->schema;
            if (type == Type::Record) {
                const auto* re = schemaField(schema,"real");
                const auto* im = schemaField(schema,"imag");
                require(re && im && re->type == im->type, "FFT records require matching real and imaginary arrays.");
                if (!re) return Type::Invalid;
                type = re->type;
                schema = re->schema;
            }
            require(vectorData(type) || type == Type::Tensor, "FFT input must be numeric, algebra-valued, or a split real/imaginary record.");
            if (count >= 2) require(all ? realData(supplied(1)) : supplied(1) == Type::Integer || (fft1 && supplied(1) == Type::Record),
                "FFT dimensions require positive integers or a size vector.");
            if (count == 3) require(supplied(2) == Type::Integer, "FFT axis or second dimension requires an integer.");
            auto descriptor = asArray(type, schema, count == 1);
            const bool complexSeries = type == Type::ElementSeries && schema && schema->seriesElementType == Type::Complex;
            const bool conventional = realData(type) || type == Type::Complex || complexSeries ||
                (type == Type::Tensor && (!schema || schema->tensorEntryType == Type::Real || schema->tensorEntryType == Type::Complex));
            if (type == Type::Complex || complexSeries) descriptor = asArray(Type::RealMatrix, {});
            addField("real", descriptor);
            addField("imag", descriptor);
            if (conventional) {
                addField("magnitude", descriptor);
                addField("phase", descriptor);
            }
            fields({"samples"}, Type::Integer);
            fields({"normalization"}, Type::String);
        } else if (decomposition) {
            const std::size_t base = name == "dwt" ? 1 : 2;
            require(count >= base && count <= base+2, "Use dwt(signal[,wavelet[,options]]) or wavedec(signal,levels[,wavelet[,options]]).");
            if (count) require(vectorData(supplied(0)), "Wavelets require real or algebra-valued signal vectors.");
            if (base == 2 && count >= base) require(supplied(1) == Type::Integer, "Wavelet levels must be an integer.");
            if (count > base) require(supplied(base) == Type::String || (count == base+1 && supplied(base) == Type::Record),
                "Wavelet family must be a string.");
            if (count == base+2) require(supplied(base+1) == Type::Record, "Wavelet options require a record.");
            if (!valid || !count) return Type::Invalid;
            addField("coefficients", asArray(supplied(0), value->children[0]->schema));
            fields({"lengths"}, Type::RealMatrix);
            fields({"wavelet","boundary"}, Type::String);
            fields({"levels","original_count","row_vector"}, Type::Integer);
        } else {
            require(count == 1 && supplied(0) == Type::Record, "Inverse wavelet transform requires its decomposition record.");
            if (!count) return Type::Invalid;
            const auto* coefficients = schemaField(value->children[0]->schema, "coefficients");
            require(coefficients != nullptr, "Wavelet record must contain typed coefficients.");
            if (!coefficients) return Type::Invalid;
            return result(asArray(coefficients->type, coefficients->schema));
        }
        value->schema = record;
        return valid ? Type::Record : Type::Invalid;
    }
