    struct InterpolationSamples {
        NumericArray data;
        UniversalDefinition definition;
        bool legacyComplex = false;
        double gamma = 1;
        std::vector<std::size_t> tensorShape;
    };

    InterpolationSamples interpolationSamples(const Value& value, SourceSpan span) {
        InterpolationSamples samples;
        samples.gamma = context_.gamma();
        auto& data = samples.data;
        if (const auto* matrix = std::get_if<UniversalMatrix>(&value)) {
            samples.definition = (*matrix)->algebra;
            data.rows = (*matrix)->rows;
            data.columns = (*matrix)->columns;
            data.components = samples.definition->dimension();
            data.values = (*matrix)->values;
        } else if (const auto* entry = std::get_if<UniversalElement>(&value)) {
            samples.definition = entry->definition();
            data.rows = data.columns = 1;
            data.components = samples.definition->dimension();
            data.scalar = true;
            data.values = entry->coefficients();
        } else if (const auto* entry = std::get_if<std::complex<double>>(&value)) {
            samples.definition = algebra::universal::builtin("complex");
            samples.legacyComplex = true;
            data.rows = data.columns = 1;
            data.components = 2;
            data.scalar = true;
            data.values = {entry->real(), entry->imag()};
        } else if (const auto* series = std::get_if<UniversalSeries>(&value)) {
            samples.definition = series->algebra;
            samples.legacyComplex = series->complex;
            data.rows = series->data->times.size();
            data.columns = 1;
            data.components = samples.definition->dimension();
            const auto stride = series->data->coordinateCount();
            if (series->offset > stride || data.components > stride - series->offset ||
                (data.rows && stride > series->data->values.size() / data.rows))
                fail("R1950", "Invalid interpolation series coordinate layout.", span);
            const auto allowance = std::min<std::size_t>(8000000, options_.maxMatrixCoordinates);
            if (data.rows > allowance / data.components)
                fail("R1902", "Interpolation series exceeds its coordinate allowance.", span);
            data.values.reserve(data.rows * data.components);
            for (std::size_t i = 0; i < data.rows; ++i) {
                tick(span);
                const auto first = series->data->values.begin() + i * stride + series->offset;
                data.values.insert(data.values.end(), first, first + data.components);
            }
        } else if (const auto* tensor = std::get_if<TensorValue>(&value)) {
            const auto& input = **tensor;
            if (input.entryType != Type::Real && input.entryType != Type::Complex &&
                input.entryType != Type::Pentarnion && input.entryType != Type::Element)
                fail("R1950", "Interpolation requires binary64 tensor coordinates.", span);
            samples.tensorShape = input.shape;
            samples.gamma = input.gamma;
            samples.definition = input.algebra;
            if (input.entryType == Type::Complex) {
                samples.definition = algebra::universal::builtin("complex");
                samples.legacyComplex = true;
            }
            data.rows = input.elements();
            data.columns = 1;
            data.components = input.coefficientWidth();
            data.values = input.values;
        } else {
            data = numericArray(value, span);
        }
        return samples;
    }

    Value interpolationResult(std::vector<double> values, const InterpolationSamples& samples,
                              std::size_t rows, std::size_t columns, bool scalar, SourceSpan span) {
        const auto width = samples.data.components;
        if (samples.definition) {
            for (const auto coordinate : values) finite(coordinate, span);
            if (scalar) {
                if (samples.legacyComplex) return std::complex<double>(values[0], values[1]);
                return UniversalElement(samples.definition, std::move(values));
            }
            auto result = newUniversalMatrix(samples.definition, rows, columns, span);
            if (result->values.size() != values.size())
                fail("R1950", "Invalid interpolation result layout.", span);
            result->values = std::move(values);
            return UniversalMatrix(std::move(result));
        }
        if (width == 5 && samples.gamma != context_.gamma()) {
            const algebra::Context context(samples.gamma);
            auto entry = [&](std::size_t offset) {
                algebra::Coefficients coefficients{};
                for (std::size_t c = 0; c < width; ++c)
                    coefficients[c] = finite(values[offset + c], span);
                return P(context, coefficients);
            };
            if (scalar) return entry(0);
            auto result = newMatrix(rows, columns, true, span);
            for (std::size_t i = 0; i < rows * columns; ++i) {
                tick(span);
                result->values.push_back(entry(i * width));
            }
            return MatrixValue(std::move(result));
        }
        return numericResult(values, rows, columns, width, span, scalar);
    }

    std::optional<Value> interpolationCall(const Expr& expression, const std::vector<Value>& arguments) {
        const auto& name = expression.text;
        const bool one = name == "interp1";
        const bool two = name == "interp2";
        const bool three = name == "interp3";
        const bool general = name == "interpnd";
        const bool scattered = name == "scatteredinterp";
        if (!one && !two && !three && !general && !scattered) return {};

        const auto span = expression.span;
        const std::size_t base = two ? 5 : three ? 7 : 3;
        const std::size_t sampleIndex = two ? 2 : three ? 3 : 1;
        const bool settings = scattered && arguments.size() > base &&
            std::holds_alternative<RecordValue>(arguments.back());
        const std::size_t count = arguments.size() - static_cast<std::size_t>(settings);
        if (count < base || count > base + 2)
            fail("R1950", "Invalid interpolation argument count.", span);
        interpolation::Options options;
        options.method = scattered ? "nearest" : "linear";
        if (count > base) options.method = std::get<std::string>(arguments[base]);
        if (options.method == "periodic" || options.method == "periodic_cubic")
            options.boundary = "periodic";
        if (count > base + 1) options.boundary = std::get<std::string>(arguments[base + 1]);
        options.maxWork = static_cast<std::size_t>(std::min<std::uint64_t>(
            options_.maxNativeOperations, options.maxWork));
        options.charge = [this, span](std::size_t work) { chargeNumericWork(work, span); };
        if (settings) {
            for (const auto& [key, entry] : std::get<RecordValue>(arguments.back())->fields) {
                const double setting = finite(real(entry, span), span);
                if (key == "power") options.power = setting;
                else if (key == "smoothing") options.smoothing = setting;
                else if (key == "shape") options.shape = setting;
                else fail("R1950", "Unknown scattered interpolation option: " + key, span);
            }
        }

        const auto& sampleArgument = arguments[sampleIndex];
        // Existing arithmetic and module-level threading for the legacy linear call.
        if (one && options.method == "linear" &&
            (options.boundary == "error" || options.boundary == "extrap") &&
            !std::holds_alternative<UniversalMatrix>(sampleArgument) &&
            !std::holds_alternative<UniversalElement>(sampleArgument) &&
            !std::holds_alternative<UniversalSeries>(sampleArgument) &&
            !std::holds_alternative<std::complex<double>>(sampleArgument) &&
            !std::holds_alternative<TensorValue>(sampleArgument))
            return {};

        const auto samples = interpolationSamples(sampleArgument, span);
        const auto width = samples.data.components;
        const auto elements = std::min<std::size_t>(1000000, options_.maxMatrixElements);
        const auto coordinates = std::min<std::size_t>(8000000, options_.maxMatrixCoordinates);
        if (!width || samples.data.values.size() > coordinates)
            fail("R1902", "Interpolation samples exceed the configured coordinate allowance.", span);

        std::vector<std::vector<double>> axes;
        std::vector<std::size_t> gridShape;
        if (general) {
            const auto* tuple = std::get_if<TupleValue>(&arguments[0]);
            if (!tuple) fail("R1950", "interpnd requires a tuple of real coordinate axes.", span);
            for (const auto& axis : (*tuple)->values) axes.push_back(numericVector(axis, span, false));
        } else if (!scattered) {
            for (std::size_t i = 0; i < sampleIndex; ++i)
                axes.push_back(numericVector(arguments[i], span, false));
        }
        if (!scattered) {
            if (axes.empty() || (general && axes.size() < 2))
                fail("R1950", "Interpolation requires the specified coordinate axes.", span);
            std::size_t gridCount = 1;
            for (const auto& axis : axes) {
                if (axis.empty() || gridCount > elements / axis.size())
                    fail("R1902", "Interpolation grid exceeds its element allowance.", span);
                gridCount *= axis.size();
                gridShape.push_back(axis.size());
            }
            if (samples.data.values.size() / width != gridCount)
                fail("R1950", "Sample count must equal the product of interpolation axis lengths.", span);
            if (!samples.tensorShape.empty()) {
                if (samples.tensorShape != gridShape)
                    fail("R1950", "Tensor sample dimensions must match the interpolation axes in order.", span);
            } else if (samples.data.rows > 1 && samples.data.columns > 1 &&
                       (one || samples.data.columns != axes.front().size())) {
                fail("R1950", "Supply a flattened sample vector or a matrix with the first axis in columns.", span);
            }
        }

        std::vector<double> queries;
        std::size_t rows = 1, columns = 1;
        bool scalar = !general && !scattered;
        std::size_t dimensions = axes.size();
        NumericArray scatteredPoints;
        if (general || scattered) {
            if (scattered) {
                scatteredPoints = numericArray(arguments[0], span);
                dimensions = scatteredPoints.columns;
                if (scatteredPoints.components != 1 || !dimensions ||
                    scatteredPoints.rows != samples.data.values.size() / width ||
                    (samples.data.rows > 1 && samples.data.columns > 1) ||
                    (!samples.tensorShape.empty() && samples.tensorShape.size() != 1))
                    fail("R1950", "Scattered points must have one coordinate row per sample in a value vector.", span);
            }
            const auto query = numericArray(arguments[2], span);
            if (query.components != 1 || query.columns != dimensions)
                fail("R1950", "The query matrix must contain one row per point and one column per coordinate.", span);
            rows = query.rows;
            queries = query.values;
        } else {
            std::vector<NumericArray> paired;
            for (std::size_t i = sampleIndex + 1; i < base; ++i) {
                auto query = numericArray(arguments[i], span);
                if (query.components != 1)
                    fail("R1950", "Interpolation queries must be real.", span);
                if (!query.scalar) {
                    if (!scalar && (rows != query.rows || columns != query.columns))
                        fail("R1950", "Paired interpolation queries must have identical shapes or be scalars.", span);
                    rows = query.rows;
                    columns = query.columns;
                    scalar = false;
                }
                paired.push_back(std::move(query));
            }
            if (rows > 100000 || columns > 100000 ||
                (columns && rows > coordinates / columns / dimensions))
                fail("R1902", "Interpolation query grid exceeds its coordinate allowance.", span);
            queries.reserve(rows * columns * dimensions);
            for (std::size_t i = 0; i < rows * columns; ++i)
                for (const auto& query : paired)
                    queries.push_back(query.values[query.scalar ? 0 : i]);
        }
        if (rows > 100000 || columns > 100000 ||
            (columns && (rows > elements / columns || rows > coordinates / columns / width)))
            fail("R1902", "Interpolation output exceeds its configured allowance.", span);
        try {
            std::vector<double> result;
            if (scattered) {
                result = interpolation::interpolateScattered(scatteredPoints.values, dimensions,
                    samples.data.values, width, queries, options);
            } else if (one) {
                result = interpolation::interpolate1(axes[0], samples.data.values, width, queries, options);
            } else {
                result = interpolation::interpolateGrid(axes, samples.data.values, width, queries, options);
            }
            return interpolationResult(std::move(result), samples, rows, columns, scalar, span);
        } catch (const Failure&) {
            throw;
        } catch (const algebra::universal::Error& error) {
            fail(error.code, error.what(), span);
        } catch (const std::overflow_error& error) {
            fail("R1005", error.what(), span);
        } catch (const std::exception& error) {
            fail("R1950", error.what(), span);
        }
    }

