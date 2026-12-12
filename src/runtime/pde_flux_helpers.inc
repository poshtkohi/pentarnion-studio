    std::vector<double> fluxInitialCoordinates(const Value& initial, const language::OdeVariable& field,
                                               std::size_t rows, std::size_t columns, bool planar,
                                               SourceSpan span) {
        const auto shapeMatches = [&](std::size_t actualRows, std::size_t actualColumns) {
            if (planar) return actualRows == rows && actualColumns == columns;
            return (actualRows == 1 && actualColumns == columns) ||
                (actualColumns == 1 && actualRows == columns);
        };
        const std::string shape = planar
            ? " requires a Ny-by-Nx array of typed cell averages."
            : " requires one typed cell average per cell.";
        if (field.type == Type::Element) {
            const auto* matrix = std::get_if<UniversalMatrix>(&initial);
            if (!matrix || (*matrix)->algebra->hash() != field.schema->algebra->hash() ||
                !shapeMatches((*matrix)->rows, (*matrix)->columns))
                fail("R2112", "Initial field " + field.name + shape + " Preserve its declared algebra.", span);
            return (*matrix)->values;
        }
        const auto raw = rangeMatrix(initial, span);
        const auto* matrix = std::get_if<MatrixValue>(&raw);
        if (!matrix || (*matrix)->logical || (*matrix)->pentarnion != (field.type == Type::Pentarnion) ||
            !shapeMatches((*matrix)->rows, (*matrix)->columns))
            fail("R2112", "Initial field " + field.name + shape, span);
        return numericArray(raw, span).values;
    }

    std::optional<Value> pdeFluxCall(const Expr& expression, const std::vector<Value>& arguments) {
        if (expression.text != "pdeflux") return {};
        const auto span = expression.span;
        const bool planar = arguments.size() == 5;
        if (!planar && arguments.size() != 4)
            fail("R2112", "Use pdeflux(native_flux, faces, initial_fields, settings) or pdeflux(native_flux, x_faces, y_faces, initial_fields, settings).", span);
        const auto* function = std::get_if<FunctionValue>(&arguments[0]);
        if (!function || !function->definition || !function->builtin.empty())
            fail("R2112", "pdeflux requires a declared native flux.", span);
        const auto signature = language::pdeFluxSignature(*function->definition, planar);
        if (!signature.error.empty()) fail("R2112", signature.error, span);
        const auto xFaces = numericVector(arguments[1], span, false);
        const auto yFaces = planar ? numericVector(arguments[2], span, false) : std::vector<double>{};
        const std::size_t initialIndex = planar ? 3 : 2;
        const auto* fields = extraOptions(arguments, initialIndex + 1,
            {"times", "speed", "cfl", "order", "parameters", "max_steps", "max_work", "max_seconds"}, span);
        const auto* timeOption = extraOption(fields, "times");
        const auto* speedOption = extraOption(fields, "speed");
        if (!timeOption || !speedOption) fail("R2112", "pdeflux requires times and a characteristic-speed bound.", span);
        const auto times = numericVector(*timeOption, span, false);
        pde_flux::Settings settings;
        settings.speed = real(*speedOption, span);
        settings.order = static_cast<int>(extraInt(fields, "order", 2, 1, 2, span));
        settings.cfl = extraReal(fields, "cfl", .4, span);
        settings.maxSteps = static_cast<std::size_t>(extraInt(fields, "max_steps", 100000, 1, 1000000, span));
        settings.maxSeconds = extraReal(fields, "max_seconds", 120, span);
        const auto nativeAllowance = planar ? options_.maxNativePdeFlux2Operations : options_.maxNativeOperations;
        constexpr std::uint64_t maximumWorkSetting = 1'000'000'000'000;
        const auto defaultWork = std::min<std::uint64_t>(nativeAllowance, planar ? maximumWorkSetting : 1'000'000'000);
        settings.maxWork = static_cast<std::uint64_t>(extraInt(fields, "max_work", static_cast<I>(defaultWork),
            1, static_cast<I>(maximumWorkSetting), span));
        settings.maxValues = std::min<std::size_t>(8000000, options_.maxMatrixCoordinates);
        settings.cancellation = options_.cancellation;
        if (settings.maxWork > nativeAllowance)
            fail("R1005", "pdeflux max_work exceeds the execution native allowance.", span);
        if (settings.speed < 0 || settings.cfl <= 0 || settings.cfl > (settings.order == 1 ? 1.0 : .5))
            fail("R2112", "Use a nonnegative speed and a positive CFL at most 1 for order 1 or 0.5 for order 2.", span);
        if (settings.maxSeconds <= 0) fail("R2112", "pdeflux max_seconds must be positive.", span);
        if (times.empty() || std::adjacent_find(times.begin(), times.end(), std::greater_equal<double>()) != times.end())
            fail("R2112", "pdeflux sample times must increase strictly, starting at the time of the initial averages.", span);

        try {
            const double dx = pde_flux::uniformSpacing(xFaces);
            const double dy = planar ? pde_flux::uniformSpacing(yFaces) : 0.0;
            const std::size_t nx = xFaces.size() - 1;
            const std::size_t ny = planar ? yFaces.size() - 1 : 1;
            if (nx > settings.maxValues / signature.width / ny)
                fail("R1005", "pdeflux retained coefficients exceed the execution allowance. Request fewer output times or cells.", span);
            const std::size_t cells = nx * ny;
            if (times.size() > settings.maxValues / (cells * signature.width))
                fail("R1005", "pdeflux retained coefficients exceed the execution allowance. Request fewer output times or cells.", span);
            const std::size_t coefficientRows = times.size() * ny;
            const auto& initialFields = arguments[initialIndex];
            const auto* named = recordFields(initialFields);
            const auto* ordered = std::get_if<TupleValue>(&initialFields);
            const auto count = signature.fields.size();
            if ((named ? named->size() : ordered ? (*ordered)->values.size() : 1) != count)
                fail("R2112", "Supply one initial array per conserved field.", span);

            std::vector<double> initial(cells * signature.width);
            std::vector<std::size_t> widths;
            std::size_t offset = 0;
            for (std::size_t index = 0; index < count; ++index) {
                const auto& field = signature.fields[index];
                const auto width = language::coordinateWidth(field.type, field.schema);
                if (cells * width > options_.maxMatrixElements / times.size())
                    fail("R1005", "A pdeflux field exceeds the per-array output allowance.", span);
                if (planar && (coefficientRows > 100000 || nx * width > 100000))
                    fail("R1005", "A planar pdeflux field exceeds a matrix axis limit. Request fewer output times or cells.", span);
                const Value* entry = &initialFields;
                if (named) {
                    const auto found = named->find(field.name);
                    if (found == named->end()) fail("R2112", "Missing initial field: " + field.name, span);
                    entry = &found->second;
                } else if (ordered) entry = &(*ordered)->values[index];
                const auto coefficients = fluxInitialCoordinates(*entry, field, ny, nx, planar, span);
                for (std::size_t cell = 0; cell < cells; ++cell)
                    std::copy_n(coefficients.data() + cell * width, width, initial.data() + cell * signature.width + offset);
                widths.push_back(width);
                offset += width;
            }

            auto quota = std::make_shared<PdeNativeWorkQuota>();
            quota->maximum = settings.maxWork;
            settings.chargeWork = [quota, span](std::uint64_t count) { quota->reserve(count, span); };
            ExtraGeometryFields binding;
            if (const auto* parameters = extraOption(fields, "parameters")) binding.emplace("parameters", *parameters);
            const std::size_t prefixSize = planar ? 5 : 3;
            const std::size_t leadingWidth = prefixSize + signature.width;
            const auto leading = numericResult(std::vector<double>(leadingWidth, 0), 1, leadingWidth, 1, span);
            auto input = derivativeInput(arguments[0], leading, &binding, span).flat;
            auto native = derivativeNativeOptions(span);
            native.chargeOperations = [quota, span, charge = native.build.chargeOperations](std::size_t count) {
                if (charge) charge(count);
                quota->reserve(count, span);
            };
            const native_functions::Callback callback(*function->definition, native);
            const double gamma = context_.gamma();
            const auto evaluate = [&](std::span<const double> state, std::span<double> output) {
                std::copy(state.begin(), state.end(), input.begin() + prefixSize);
                callback.evaluateValues(gamma, input, output);
            };
            pde_flux::Result kernel;
            if (planar) {
                kernel = pde_flux::solve2(xFaces, yFaces, initial, signature.width, times, settings,
                    [&](double time, double x, double y, double nxNormal, double nyNormal,
                        std::span<const double> state, std::span<double> output) {
                        input[0] = time;
                        input[1] = x;
                        input[2] = y;
                        input[3] = nxNormal;
                        input[4] = nyNormal;
                        evaluate(state, output);
                    });
            } else {
                kernel = pde_flux::solve(xFaces, initial, signature.width, times, settings,
                    [&](double time, double face, double normal, std::span<const double> state, std::span<double> output) {
                        input[0] = time;
                        input[1] = face;
                        input[2] = normal;
                        evaluate(state, output);
                    });
            }
            const auto centers = [&](const std::vector<double>& faces) {
                std::vector<double> middle(faces.size() - 1);
                for (std::size_t cell = 0; cell < middle.size(); ++cell)
                    middle[cell] = std::midpoint(faces[cell], faces[cell + 1]);
                return numericResult(middle, 1, middle.size(), 1, span);
            };
            std::map<std::string, Value> outputFields;
            offset = 0;
            for (std::size_t index = 0; index < count; ++index) {
                const auto& field = signature.fields[index];
                const auto width = widths[index];
                std::vector<double> coefficients(times.size() * cells * width);
                for (std::size_t item = 0; item < times.size() * cells; ++item)
                    std::copy_n(kernel.values.data() + item * signature.width + offset, width, coefficients.data() + item * width);
                const auto diagnostic = [&](const std::vector<double>& values) {
                    return numericResult(std::vector<double>(values.data() + offset, values.data() + offset + width), 1, width, 1, span);
                };
                std::string id = "real_coordinates", hash, basis = "1";
                if (field.type == Type::Pentarnion) {
                    id = std::string(context_.id());
                    basis = "1,i,j,k,ell";
                    usedPentarnion_ = true;
                } else if (field.type == Type::Element) {
                    id = field.schema->algebra->id();
                    hash = field.schema->algebra->hash();
                    basis.clear();
                    for (const auto& label : field.schema->algebra->basis()) {
                        if (!basis.empty()) basis += ',';
                        basis += label;
                    }
                }
                outputFields.emplace(field.name, makeRecord({
                    {"coefficients", numericResult(coefficients, coefficientRows, nx * width, 1, span)},
                    {"initial_integral", diagnostic(kernel.initialIntegrals)},
                    {"initial_integral_absolute", diagnostic(kernel.initialAbsoluteIntegrals)},
                    {"conservation_drift", diagnostic(kernel.maximumConservationDrift)},
                    {"components", I(width)}, {"algebra_id", id}, {"algebra_hash", hash}, {"basis_labels", basis},
                    {"gamma", field.type == Type::Pentarnion ? gamma : 0.0},
                    {"value_layout", std::string(planar ? "sample_y_rows_x_coordinates" : "node_coefficients")}}, span));
                offset += width;
            }
            std::map<std::string, Value> output{{"format", std::string(planar ? "PDEFlux2-v1" : "PDEFlux-v1")}, {"status", std::string("completed")},
                {"method", std::string("rusanov_finite_volume")}, {"boundary", std::string("periodic")},
                {"integrator", std::string(settings.order == 1 ? "forward_euler" : "ssprk2")},
                {"dimension", I(planar ? 2 : 1)}, {"nodes", I(cells)}, {"order", I(settings.order)},
                {"x", centers(xFaces)},
                {"t", numericResult(times, times.size(), 1, 1, span)}, {"dx", dx},
                {"steps", I(kernel.steps)}, {"flux_evaluations", I(kernel.fluxEvaluations)}, {"native_work", I(quota->used.load())},
                {"speed", settings.speed}, {"min_dt", kernel.minStep}, {"max_dt", kernel.maxStep}, {"max_cfl", kernel.maxCfl},
                {"fields", makeRecord(std::move(outputFields), span)}};
            if (planar) {
                output.emplace("y", centers(yFaces));
                output.emplace("x_faces", numericResult(xFaces, 1, xFaces.size(), 1, span));
                output.emplace("y_faces", numericResult(yFaces, 1, yFaces.size(), 1, span));
                output.emplace("nx", I(nx));
                output.emplace("ny", I(ny));
                output.emplace("dy", dy);
            } else {
                output.emplace("faces", numericResult(xFaces, 1, xFaces.size(), 1, span));
            }
            return makeRecord(std::move(output), span);
        } catch (const pde_flux::Error& error) {
            fail(error.cancelled ? "R1006" : "R2112", error.what(), span);
        } catch (const ode::OdeError& error) {
            fail(options_.cancellation && options_.cancellation->load() ? "R1006" : error.code,
                error.what(), error.span.length ? error.span : span);
        }
    }
